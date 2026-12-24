import socket
from datetime import datetime, timezone

T0 = 1798146000     # 2026-12-24 21:00:00 UTC


class Zegar:
    def __init__(self, t=T0 + 95):
        self.t = t

    def __call__(self):
        return self.t


def lok(t, strefa_s=3600):
    return datetime.fromtimestamp(t + strefa_s, timezone.utc).strftime("%Y-%m-%dT%H:%M:%S.000-00:00")


def paczka(punkty, strefa_s=3600, teraz=None, **zmiany):
    """punkty: [(t, sg)] albo [(t, sg, sensorState)], od najstarszego."""
    sgs = [{"sg": p[1], "timestamp": lok(p[0], strefa_s),
            "sensorState": p[2] if len(p) > 2 else "NO_ERROR_MESSAGE"} for p in punkty]
    teraz = teraz or punkty[-1][0] + 30
    d = {"lastConduitUpdateServerDateTime": teraz * 1000, "sMedicalDeviceTime": lok(teraz, strefa_s),
         "conduitInRange": True, "conduitMedicalDeviceInRange": True,
         "systemStatusMessage": "NO_ERROR_MESSAGE", "lastSG": dict(sgs[-1]), "sgs": sgs}
    d.update(zmiany)
    return d


def seria(n, koniec=T0, sg=120):
    return [(koniec - 300 * i, sg) for i in range(n - 1, -1, -1)]


def zapytaj(port, dane, ile=1, limit=5):
    with socket.create_connection(("127.0.0.1", port), limit) as s:
        s.sendall(dane)
        return czytaj(s, ile)


def czytaj(s, ile=1):
    b = b""
    while b.count(b"\r") < ile:
        x = s.recv(4096)
        if not x:
            break
        b += x
    return b
