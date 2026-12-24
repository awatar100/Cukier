"""Petla pobierania danych. Zapytania klientow nigdy jej nie wywoluja."""
import logging
import threading

log = logging.getLogger("cukier.zrodlo")

MIN_S = 60          # nigdy czesciej
PONOW_S = 90        # nie ma jeszcze nowych danych
CYKL_S = 300
ZAPAS_S = 10
MAKS_LOGOWANIE_S = 1800


class BladSieci(Exception):
    pass


class BladLogowania(Exception):
    pass


def za_ile(teraz, conduit_utc):
    """Za ile sekund pytac po udanym pobraniu."""
    if conduit_utc is None:
        return PONOW_S
    ile = conduit_utc + CYKL_S + ZAPAS_S - teraz
    if ile <= 0:
        return PONOW_S
    return min(max(ile, MIN_S), CYKL_S + ZAPAS_S)


class Pobieracz:
    def __init__(self, zrodlo, stan):
        self.zrodlo, self.stan = zrodlo, stan
        self._odstep_log = MIN_S
        self._koniec = threading.Event()
        self._watek = threading.Thread(target=self._petla, name="pobieracz", daemon=True)

    def krok(self):
        """Jedno pobranie. Zwraca liczbe sekund do nastepnego."""
        try:
            dane = self.zrodlo.pobierz()
        except BladLogowania as e:
            self.stan.blad_logowania()
            ile, self._odstep_log = self._odstep_log, min(self._odstep_log * 2, MAKS_LOGOWANIE_S)
            log.error("Logowanie odrzucone (%s); wymagane ponowne logowanie; proba za %d s", e, ile)
            return ile
        except BladSieci as e:
            self.stan.blad_sieci()
            log.warning("Brak polaczenia z CareLink (%s); proba za %d s", e, MIN_S)
            return MIN_S
        self._odstep_log = MIN_S
        try:
            odczyt = self.stan.nowe_dane(dane)
        except Exception as e:      # bez tresci wyjatku: moze zawierac dane zdrowotne
            log.error("Niezrozumiala odpowiedz CareLink (%s)", type(e).__name__)
            self.stan.blad_sieci()
            return PONOW_S
        return za_ile(self.stan.zegar(), odczyt.conduit_utc)

    def _petla(self):
        while not self._koniec.is_set():
            try:
                ile = self.krok()
            except Exception as e:
                log.error("Nieoczekiwany blad pobierania (%s)", type(e).__name__)
                self.stan.blad_sieci()
                ile = MIN_S
            self._czekaj(ile)

    def _czekaj(self, ile):
        """Czeka; podmiana logindata.json przez czlowieka skraca oczekiwanie do 60 s."""
        zmiana = getattr(self.zrodlo, "zmieniono_logowanie", None)
        minelo = 0
        while minelo < ile and not self._koniec.wait(min(5, ile - minelo)):
            minelo += 5
            if minelo >= MIN_S and zmiana and zmiana():
                self._odstep_log = MIN_S
                return

    def start(self):
        self._watek.start()

    def stop(self):
        self._koniec.set()
        self._watek.join(5)
