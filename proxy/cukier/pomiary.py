"""Bufor pomiarow w RAM (bez zapisu na dysk)."""
import bisect
from collections import namedtuple

# t: czas pomiaru, epoch UTC [s]; stan: "OK" | "Low" | "High"; sg: mg/dl albo None
Pomiar = namedtuple("Pomiar", "t stan sg")

POJEMNOSC = 500
KROK_S = 300
TOLERANCJA_S = 150


class Bufor:
    def __init__(self, pojemnosc=POJEMNOSC):
        self.pojemnosc = pojemnosc
        self._p = []  # posortowane rosnaco po t

    def __len__(self):
        return len(self._p)

    def dodaj(self, pomiar):
        """Dodaje pomiar. Punkt blizej niz 2,5 min od istniejacego to ten sam pomiar."""
        i = bisect.bisect_left(self._p, pomiar.t, key=lambda p: p.t)
        for j in (i - 1, i):
            if 0 <= j < len(self._p) and abs(self._p[j].t - pomiar.t) < TOLERANCJA_S:
                return False
        if i == 0 and len(self._p) >= self.pojemnosc:
            return False
        self._p.insert(i, pomiar)
        if len(self._p) > self.pojemnosc:
            del self._p[0]
        return True

    def ostatni(self):
        return self._p[-1] if self._p else None

    def lista(self, n=POJEMNOSC, od=None):
        p = self._p if od is None else [x for x in self._p if x.t > od]
        return list(p[-n:]) if n > 0 else []

    def osiem(self):
        """v1..v8 co 5 min od najnowszego; None = brak pomiaru."""
        if not self._p:
            return [None] * 8
        t1 = self._p[-1].t
        ogon = self._p[-24:]
        wynik, uzyte = [], set()
        for k in range(8):
            cel = t1 - k * KROK_S
            naj = min(ogon, key=lambda p: abs(p.t - cel))
            if abs(naj.t - cel) <= TOLERANCJA_S and naj.t not in uzyte:
                uzyte.add(naj.t)
                wynik.append(naj)
            else:
                wynik.append(None)
        return wynik
