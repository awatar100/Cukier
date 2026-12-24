"""Anonimizacja odpowiedzi CareLink do danych testowych (etap 5, punkt 3.2)."""
import re

_ZOSTAW = {
    "conduitInRange", "conduitMedicalDeviceInRange", "conduitSensorInRange", "systemStatusMessage",
    "sensorState", "lastSGTrend", "bgUnits", "calibStatus", "medicalDeviceFamily",
}
_CZAS_MS = {"lastConduitUpdateServerDateTime", "lastConduitUpdateServerTime", "currentServerTime"}
_CZAS_TXT = {"sMedicalDeviceTime", "medicalDeviceTimeAsString", "medicalDeviceTime"}
BAZA = 1767225600       # 2026-01-01 00:00 UTC


def anonimizuj(d):
    """Zostawia tylko znane pola techniczne; przesuwa daty; zmienia zwykle wartosci glukozy.

    Wartosci skrajne (ponizej 60, powyzej 390) i wszystkie nazwy stanow zostaja,
    bo wlasnie ich znaczenie trzeba sprawdzic.
    """
    from .czas import lokalny_na_s
    from datetime import datetime, timezone

    ms = next((d[p] for p in _CZAS_MS if isinstance(d.get(p), (int, float)) and d[p] > 0), BAZA * 1000)
    ruch = BAZA - int(ms / 1000)

    def tekst(x):
        t = lokalny_na_s(x)
        if t is None:
            return None
        koncowka = re.sub(r"^.{19}", "", x)
        return datetime.fromtimestamp(t + ruch, timezone.utc).strftime("%Y-%m-%dT%H:%M:%S") + koncowka

    def sg(x):
        w = {"sensorState": x.get("sensorState"), "sg": x.get("sg")}
        if isinstance(w["sg"], (int, float)) and 60 <= w["sg"] <= 390:
            w["sg"] = 120
        for p in ("timestamp", "datetime", "dateTime"):
            if p in x:
                w[p] = tekst(x[p])
        return w

    wynik = {k: v for k, v in d.items() if k in _ZOSTAW}
    wynik.update({k: int(d[k] + ruch * 1000) for k in _CZAS_MS if isinstance(d.get(k), (int, float)) and d[k] > 0})
    wynik.update({k: tekst(d[k]) for k in _CZAS_TXT if isinstance(d.get(k), str)})
    if isinstance(d.get("lastSG"), dict):
        wynik["lastSG"] = sg(d["lastSG"])
    wynik["sgs"] = [sg(x) for x in d.get("sgs") or [] if isinstance(x, dict)]
    wynik["_nazwy_innych_pol"] = sorted(k for k in d if k not in wynik)
    return wynik
