"""Wspolny stan proxy: ostatni odczyt, bufor i ustalanie statusu (WYMAGANIA 3.2)."""
import logging
import threading
import time
from collections import namedtuple

from .analiza import analizuj
from .czas import ZegarPompy
from .pomiary import Bufor

log = logging.getLogger("cukier.stan")

STARE_S = 15 * 60
BRAK_SERWERA_S = 10 * 60

Widok = namedtuple("Widok", "status kod szczegoly seq wiek_s ostatni osiem")

OPISY = {
    "OK": "",
    "START": "Uruchamianie, brak jeszcze danych",
    "LOGOWANIE": "Wymagane ponowne logowanie",
    "SIEC": "Brak połączenia z CareLink",
    "TELEFON": "Telefon poza zasięgiem",
    "POMPA": "Brak łączności telefonu z pompą",
    "TELEFON_STARE": "Telefon nie wysłał danych od ponad 15 min",
    "AKTUALIZACJA": "Aktualizacja systemu",
    "CZUJNIK": "Czujnik nie podaje ważnej wartości",
    "STARY_POMIAR": "Ostatni pomiar jest starszy niż 15 min",
    "NIEZNANY": "Nieznany stan",
}


class Stan:
    def __init__(self, strefa="", zegar=time.time):
        self.zegar = zegar
        self.bufor = Bufor()
        self._lock = threading.RLock()
        self._zegar_pompy = ZegarPompy(strefa)
        self._odczyt = None
        self._kontakt = None        # ostatnia poprawna odpowiedz CareLink
        self._byl_blad = False
        self._logowanie_zle = False
        self._opis_w_logu = None
        self._status_w_logu = None

    # --- zapis (watek pobierajacy) ---
    def nowe_dane(self, patient_data):
        with self._lock:
            teraz = self.zegar()
            o = analizuj(patient_data, self._zegar_pompy, teraz)
            for p in o.punkty:
                self.bufor.dodaj(p)
            self._odczyt = o
            self._kontakt = teraz
            self._byl_blad = self._logowanie_zle = False
            opis = (o.system, o.sensor_state, o.czujnik[0])
            if opis != self._opis_w_logu:     # same nazwy stanow, bez wartosci glukozy
                log.info("systemStatusMessage=%s sensorState=%s -> %s", *opis)
                self._opis_w_logu = opis
            return o

    def blad_sieci(self):
        with self._lock:
            self._byl_blad = True
            self._logowanie_zle = False

    def blad_logowania(self):
        with self._lock:
            self._logowanie_zle = True

    # --- odczyt ---
    def _ocen(self, teraz):
        o = self._odczyt
        if self._logowanie_zle:
            return "Other", "LOGOWANIE"
        if o is None:
            # Nie ma czego podac, wiec nie czekamy 10 min z komunikatem.
            return ("NoServer", "SIEC") if self._byl_blad else ("Other", "START")
        if teraz - self._kontakt > BRAK_SERWERA_S:
            return "NoServer", "SIEC"
        if not o.telefon_ok:
            return "NotRecived", "TELEFON"
        if not o.pompa_ok:
            return "NotRecived", "POMPA"
        if o.conduit_utc is not None and teraz - o.conduit_utc > STARE_S:
            return "NotRecived", "TELEFON_STARE"
        if "UPDAT" in o.system.upper():
            return "Other", "AKTUALIZACJA"
        stan, _, z_opisu = o.czujnik
        if z_opisu:
            return stan, "OK"
        if stan == "NoGoodData":
            return "NoGoodData", "CZUJNIK"
        if stan in ("OK", "Low", "High"):
            if o.czas is None or teraz - o.czas > STARE_S:
                return "NotRecived", "STARY_POMIAR"
            ost = self.bufor.ostatni()
            if ost is not None and ost.stan == stan:
                return stan, "OK"
        return "Other", "NIEZNANY"

    def widok(self):
        with self._lock:
            teraz = self.zegar()
            status, kod = self._ocen(teraz)
            ost = self.bufor.ostatni()
            if (status, kod) != self._status_w_logu:      # bez wartosci glukozy
                log.info("Status dla klientow: %s (%s), wiek pomiaru %s s", status, kod,
                         int(teraz - ost.t) if ost else "-")
                self._status_w_logu = (status, kod)
            szczegoly = OPISY[kod]
            if kod in ("CZUJNIK", "NIEZNANY", "AKTUALIZACJA") and self._odczyt:
                szczegoly += " (%s / %s)" % (self._odczyt.sensor_state or "-", self._odczyt.system or "-")
            return Widok(status, kod, szczegoly, ost.t if ost else 0,
                         max(0, int(teraz - ost.t)) if ost else -1, ost, self.bufor.osiem())

    def pomiary(self, n, od=None):
        with self._lock:
            return self.bufor.lista(n, od)

    def surowe(self):
        """Surowe nazwy stanow dla strony WWW."""
        with self._lock:
            o = self._odczyt
            return (o.sensor_state, o.system) if o else ("", "")

    def wiek_kontaktu(self):
        with self._lock:
            return None if self._kontakt is None else max(0, int(self.zegar() - self._kontakt))
