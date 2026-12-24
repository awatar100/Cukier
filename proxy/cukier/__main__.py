import argparse
import json
import logging
import signal
import threading

from . import WERSJA
from .konfig import filtr, wczytaj
from .serwer_tcp import SerwerTCP
from .serwer_www import SerwerWWW
from .stan import Stan
from .symulator import SCENARIUSZE, Symulator
from .zrodlo import Pobieracz


def main():
    a = argparse.ArgumentParser(prog="cukier", description="Proxy CareLink. Tylko podglad, nie do dawkowania insuliny.")
    a.add_argument("--config", help="plik config.toml")
    a.add_argument("--symulacja", nargs="?", const="wszystkie", choices=("wszystkie",) + SCENARIUSZE,
                   help="dane z symulatora zamiast CareLink")
    a.add_argument("--historia", type=int, default=288, help="ile punktow historii podaje symulator")
    a.add_argument("--zrzut", metavar="PLIK", help="pobierz raz z CareLink, zapisz zanonimizowane dane i zakoncz")
    a.add_argument("--wersja", action="version", version=WERSJA)
    arg = a.parse_args()

    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(name)s: %(message)s")
    k = wczytaj(arg.config)
    symulacja = arg.symulacja or (k["zrodlo"]["scenariusz"] if k["zrodlo"]["tryb"] == "symulacja" else None)

    if arg.zrzut:
        from .carelink import ZrodloCareLink
        from .zrzut import anonimizuj
        dane = anonimizuj(ZrodloCareLink(k["zrodlo"]["logindata"]).pobierz())
        with open(arg.zrzut, "w", encoding="utf-8") as f:
            json.dump(dane, f, indent=1, ensure_ascii=False)
        print("Zapisano:", arg.zrzut)
        return

    if symulacja:
        zrodlo = Symulator(symulacja, historia=arg.historia)
        logging.warning("TRYB SYMULACJI (%s): dane nie sa prawdziwe", symulacja)
    else:
        from .carelink import ZrodloCareLink
        zrodlo = ZrodloCareLink(k["zrodlo"]["logindata"])

    stan = Stan(k["zrodlo"]["strefa"])
    dozwolony = filtr(k["siec"]["dozwolone"])
    tcp = SerwerTCP(stan, k["siec"]["adres"], k["siec"]["port_tcp"], dozwolony=dozwolony)
    www = SerwerWWW(stan, k["siec"]["adres"], k["siec"]["port_www"], dozwolony, bool(symulacja))
    tcp.start()
    www.start()
    pobieracz = Pobieracz(zrodlo, stan)
    pobieracz.start()

    koniec = threading.Event()
    for s in (signal.SIGINT, signal.SIGTERM):
        signal.signal(s, lambda *_: koniec.set())
    while not koniec.wait(1):
        pass
    www.stop()
    tcp.stop()


if __name__ == "__main__":
    main()
