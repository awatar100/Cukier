"""Protokol TCP 1999: ramka '!' tresc '#' CR, najwyzej 32 bajty w poleceniu."""
MAKS_POLECENIE = 32
BLAD = b"!Err#\r"
CR, LF = 0x0D, 0x0A


class Dekoder:
    """Sklada polecenia z bajtow. Pomija LF i wszystko przed '!'.

    podaj() zwraca liste: tresc polecenia (bytes) albo None dla zlej ramki.
    """

    def __init__(self):
        self._b = None         # None = czekamy na '!'
        self._za_dluga = False

    def podaj(self, dane):
        wynik = []
        for c in dane:
            if c == LF:
                continue
            if self._b is None:
                if c == ord("!"):
                    self._b = bytearray(b"!")
                    self._za_dluga = False
                continue
            if c == CR:
                dobra = not self._za_dluga and len(self._b) >= 2 and self._b[-1] == ord("#")
                wynik.append(bytes(self._b[1:-1]) if dobra else None)
                self._b = None
            elif len(self._b) >= MAKS_POLECENIE - 1:   # -1: miejsce na CR
                self._za_dluga = True
            else:
                self._b.append(c)
        return wynik


def _pole(p):
    if p is None:
        return "-"
    return {"Low": "L", "High": "H"}.get(p.stan) or str(p.sg)


def ramka(tresc):
    return b"!" + tresc.encode("ascii") + b"#\r"


def odpowiedz(polecenie, stan):
    if polecenie == b"Rx":
        w = stan.widok()
        return ramka(str(w.ostatni.sg) if w.status == "OK" else w.status)
    if polecenie == b"Dx":
        w = stan.widok()
        return ramka("D;%s;%d;%d;%s" % (w.status, w.seq, w.wiek_s, ",".join(_pole(p) for p in w.osiem)))
    return BLAD
