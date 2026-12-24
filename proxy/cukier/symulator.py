"""Symulator: tworzy odpowiedzi w formacie CareLink, wiec testuje cala sciezke danych.

Wartosci zaleza tylko od czasu, dlatego restart odtwarza te sama historie.
"""
import math
from datetime import datetime, timezone

from .zrodlo import BladLogowania, BladSieci

KROK = 300
NA_SCENARIUSZ = 6      # w trybie "wszystkie": 6 pomiarow = 30 min

SCENARIUSZE = ("wzrost", "spadek", "Low", "High", "powtorka", "przerwa",
               "NoServer", "NotRecived", "NoGoodData", "Other", "logowanie")


def _fala(t):
    """Spokojny przebieg dobowy 90-200 mg/dl."""
    h = t / 3600
    return int(round(140 + 35 * math.sin(h * 2 * math.pi / 5.3) + 18 * math.sin(h * 2 * math.pi / 1.7)))


class Symulator:
    def __init__(self, scenariusz="wszystkie", zegar=None, historia=288, strefa_s=3600):
        if scenariusz != "wszystkie" and scenariusz not in SCENARIUSZE:
            raise ValueError("Nieznany scenariusz: %s" % scenariusz)
        import time
        self.scenariusz, self.historia, self.strefa_s = scenariusz, historia, strefa_s
        self.zegar = zegar or time.time
        self.start = int(self.zegar()) // KROK

    def aktualny(self, nr):
        if self.scenariusz != "wszystkie":
            return self.scenariusz
        return SCENARIUSZE[(nr // NA_SCENARIUSZ) % len(SCENARIUSZE)]

    def _wartosc(self, nr):
        """-> (sg, sensorState) albo None (brak pozycji)."""
        ok = "NO_ERROR_MESSAGE"
        if self.scenariusz != "wszystkie" and nr <= self.start - 8:
            return _fala(nr * KROK), ok
        s = self.aktualny(nr)
        k = nr % NA_SCENARIUSZ if self.scenariusz == "wszystkie" else nr - self.start + 7
        if s == "wzrost":
            return min(395, 100 + 14 * k), ok
        if s == "spadek":
            return max(52, 190 - 14 * k), ok
        if s == "Low":
            return (60, ok) if k < 1 else (0, "SG_BELOW_40_MGDL")
        if s == "High":
            return (390, ok) if k < 1 else (0, "SG_ABOVE_400_MGDL")
        if s == "powtorka":
            return 150, ok
        if s == "przerwa":
            return None if k in (2, 3, 5) else (_fala(nr * KROK), ok)
        if s == "NoGoodData":
            return 0, "WARM_UP"
        return _fala(nr * KROK), ok

    def _tekst(self, t):
        return datetime.fromtimestamp(t + self.strefa_s, timezone.utc).strftime("%Y-%m-%dT%H:%M:%S.000-00:00")

    def pobierz(self):
        teraz = int(self.zegar())
        nr = teraz // KROK
        s = self.aktualny(nr)
        if s == "NoServer":
            raise BladSieci("symulacja")
        if s == "logowanie":
            raise BladLogowania("symulacja")
        sgs = []
        for i in range(nr - self.historia + 1, nr + 1):
            w = self._wartosc(i)
            if w is not None:
                sgs.append({"kind": "SG", "sg": w[0], "sensorState": w[1], "timestamp": self._tekst(i * KROK)})
        ost = dict(sgs[-1])
        return {
            "lastConduitUpdateServerDateTime": max(nr * KROK, teraz - 240) * 1000,
            "sMedicalDeviceTime": self._tekst(max(nr * KROK, teraz - 240)),
            "conduitInRange": True,
            "conduitMedicalDeviceInRange": s != "NotRecived",
            "systemStatusMessage": "UPDATING" if s == "Other" else ost["sensorState"],
            "sensorState": ost["sensorState"],
            "lastSG": ost,
            "sgs": sgs,
        }
