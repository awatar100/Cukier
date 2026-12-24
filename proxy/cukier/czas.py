"""Przeliczanie czasu lokalnego pompy na UTC.

CareLink podaje czas pomiaru wedlug zegara pompy, bez prawdziwej strefy
(koncowki "Z" i "-00:00" sa mylace). Zegar pompy ustawia czlowiek, wiec
moze sie spozniac i nie zmienia sie sam przy zmianie czasu letniego.
Dlatego przesuniecie wyznaczamy z pary: zegar pompy / czas serwera CareLink.
"""
import re
import time
from datetime import datetime, timezone

from .pomiary import KROK_S, TOLERANCJA_S

KWADRANS = 900
_WZOR = re.compile(r"(\d{4})-(\d\d)-(\d\d)[T ](\d\d):(\d\d):(\d\d)")


def lokalny_na_s(tekst):
    """'2026-12-24T22:00:00.000-00:00' -> sekundy, jakby to byl UTC. None, gdy zly format."""
    m = _WZOR.match(tekst) if isinstance(tekst, str) else None
    if not m:
        return None
    try:
        return int(datetime(*map(int, m.groups()), tzinfo=timezone.utc).timestamp())
    except ValueError:
        return None


def przesuniecie_strefy(nazwa, t):
    """Przesuniecie strefy [s] w chwili t. Pusta lub nieznana nazwa = strefa systemu."""
    if nazwa:
        try:
            from zoneinfo import ZoneInfo
            return int(datetime.fromtimestamp(t, ZoneInfo(nazwa)).utcoffset().total_seconds())
        except (KeyError, ValueError, OSError):
            pass
    return time.localtime(t).tm_gmtoff


class ZegarPompy:
    def __init__(self, strefa=""):
        self.strefa = strefa
        self.przes = None      # zegar pompy minus UTC [s]
        self._kandydat = None
        self._znane = {}       # czas lokalny -> [utc, ...] dla juz przeliczonych punktow

    def aktualizuj(self, pompa_lok, serwer_utc):
        """pompa_lok: zegar pompy w chwili wyslania danych albo None."""
        if pompa_lok is None or serwer_utc is None:
            if self.przes is None and serwer_utc is not None:
                self.przes = przesuniecie_strefy(self.strefa, serwer_utc)
            return
        surowe = pompa_lok - serwer_utc
        if self.przes is not None and abs(surowe - self.przes) <= TOLERANCJA_S:
            self._kandydat = None
            return
        if self.przes is not None and abs(surowe - self.przes) < 1200:
            # Mala roznica moze byc opoznieniem wysylki: czekaj na potwierdzenie.
            if self._kandydat is None or abs(self._kandydat - surowe) > 90:
                self._kandydat = surowe
                return
        self._kandydat = None
        rowne = round(surowe / KWADRANS) * KWADRANS
        # Zaokraglenie utrzymuje ten sam seq po restarcie proxy.
        self.przes = rowne if abs(surowe - rowne) <= 120 else round(surowe / 60) * 60

    def na_utc(self, lokalne):
        """Przelicza liste czasow lokalnych, podana od najstarszego, na UTC.

        Starsze punkty mogly powstac przed przestawieniem zegara, dlatego
        idziemy od najnowszego i kazdy starszy musi wypasc wczesniej.
        """
        wynik = [None] * len(lokalne)
        przes, nowszy = self.przes, None
        for i in range(len(lokalne) - 1, -1, -1):
            lok = lokalne[i]
            if nowszy is None:
                t = lok - przes
            else:
                znane = [u for u in self._znane.get(lok, ()) if u <= nowszy - TOLERANCJA_S]
                if znane:
                    t = max(znane)
                    przes = lok - t
                else:
                    t = lok - przes
                    if t > nowszy + 600:
                        # Zegar cofnieto miedzy tymi punktami.
                        brak = t - (nowszy - KROK_S)
                        przes += -(-(brak - TOLERANCJA_S) // KWADRANS) * KWADRANS
                        t = lok - przes
            wynik[i] = nowszy = t
        stare = (wynik[-1] if wynik else 0) - 2 * 86400
        self._znane = {k: v2 for k, v in self._znane.items() if (v2 := [u for u in v if u > stare])}
        for lok, t in zip(lokalne, wynik):
            lista = self._znane.setdefault(lok, [])
            if t not in lista:
                lista.append(t)
        return wynik
