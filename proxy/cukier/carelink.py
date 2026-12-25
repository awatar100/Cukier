"""Zrodlo danych: CareLink przez biblioteke carelink_client2 (vendor/)."""
import json
import logging
import os
import re
import sys
import tempfile

from .zrodlo import BladLogowania, BladSieci

log = logging.getLogger("cukier.carelink")
LIMIT_CZASU = (10, 30)      # polaczenie, odpowiedz [s]


def _wczytaj_biblioteke():
    vendor = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "vendor")
    if vendor not in sys.path:
        sys.path.append(vendor)
    import carelink_client2 as bib
    import requests

    class Requests:
        """Biblioteka nie podaje limitow czasu, wiec mogla by czekac bez konca."""
        exceptions = requests.exceptions

        @staticmethod
        def get(*a, **k):
            return requests.get(*a, **{"timeout": LIMIT_CZASU, **k})

        @staticmethod
        def post(*a, **k):
            odp = requests.post(*a, **{"timeout": LIMIT_CZASU, **k})
            dane = k.get("data")
            if isinstance(dane, dict) and dane.get("grant_type") == "refresh_token" and odp.status_code != 200:
                log.warning("CareLink odmowil odswiezenia logowania: HTTP %s, %s", odp.status_code, powod_odmowy(odp))
            return odp

    bib.requests = Requests
    bib.log = logging.getLogger("carelink")     # bez wpisow INFO przy kazdym pobraniu
    bib.log.setLevel(logging.WARNING)
    return bib


def powod_odmowy(odp):
    """Kod bledu OAuth, np. invalid_grant. Tylko krotki kod z malych liter, nigdy tresc odpowiedzi."""
    try:
        kod = odp.json().get("error")
    except Exception:
        return "bez kodu"
    return kod if isinstance(kod, str) and re.fullmatch(r"[a-z_]{1,40}", kod) else "bez kodu"


def zapisz_atomowo(obiekt, plik):
    """Zanik zasilania w trakcie zapisu nie moze zniszczyc tokenu."""
    fd, tmp = tempfile.mkstemp(dir=os.path.dirname(os.path.abspath(plik)), prefix=".logindata-")
    try:
        with os.fdopen(fd, "w") as f:       # mkstemp daje prawa 600
            json.dump(obiekt, f, indent=4)
            f.flush()
            os.fsync(f.fileno())
        os.replace(tmp, plik)
    except BaseException:
        if os.path.exists(tmp):
            os.unlink(tmp)
        raise


class ZrodloCareLink:
    def __init__(self, plik):
        self.plik = plik
        self.bib = _wczytaj_biblioteke()
        self._klient = None
        self._mtime = None

        class Klient(self.bib.CareLinkClient):
            def _write_token_file(self, obj, filename):
                zapisz_atomowo(obj, filename)
                log.info("Logowanie odswiezone automatycznie")

            def _get_patient(self, config, token_data):
                """Wywolywane tylko dla konta opiekuna."""
                pacjent = super()._get_patient(config, token_data)
                self.brak_pacjenta = pacjent is None
                return pacjent
        self._klasa = Klient

    def _czas_pliku(self):
        try:
            return os.stat(self.plik).st_mtime_ns
        except OSError:
            return None

    def zmieniono_logowanie(self):
        """Prawda, gdy po nieudanym logowaniu czlowiek podmienil plik."""
        return self._klient is None and self._czas_pliku() not in (None, self._mtime)

    def _odrzuc(self, powod):
        self._klient = None
        self._mtime = self._czas_pliku()
        raise BladLogowania(powod)

    def _polacz(self):
        if not os.path.isfile(self.plik):
            self._odrzuc("brak pliku logindata.json")
        k = self._klasa(tokenFile=self.plik)
        if k.init():
            if getattr(k, "brak_pacjenta", False):      # nie zapamietuj: zaproszenie moze zostac przyjete pozniej
                kod = k.getLastResponseCode()
                raise BladSieci("konto Care Partner nie ma polaczonego pacjenta" if kod == 200
                                else "lista pacjentow, HTTP %s" % (kod or "-"))
            self._klient = k
            return
        kod = k.getLastResponseCode()
        # kod None i brak bledu sieci = uszkodzony plik z tokenem
        if not k.initFailedTransient() and (kod is None or kod in self.bib.AUTH_ERROR_CODES):
            self._odrzuc("HTTP %s" % (kod or "-"))
        raise BladSieci("start, HTTP %s" % (kod or "-"))

    def pobierz(self):
        try:
            if self._klient is None:
                self._polacz()
            dane = self._klient.getRecentData()
        except (BladLogowania, BladSieci):
            raise
        except self.bib.TokenRefreshRefused as e:
            self._odrzuc("odswiezenie tokenu, HTTP %d" % e.status_code)
        except Exception as e:      # siec, zla odpowiedz; tresc moze zawierac dane, wiec tylko typ
            raise BladSieci(type(e).__name__) from None
        kod = self._klient.getLastResponseCode()
        if kod in self.bib.AUTH_ERROR_CODES:
            self._odrzuc("HTTP %s" % kod)
        if kod != 200 or not isinstance(dane, dict):
            raise BladSieci("HTTP %s" % kod)
        d = dane.get("patientData", dane)
        if not isinstance(d, dict) or not ("lastSG" in d or "sgs" in d):
            raise BladSieci("odpowiedz bez danych pompy")
        return d
