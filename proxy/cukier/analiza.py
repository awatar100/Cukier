"""Zamiana odpowiedzi CareLink (patientData) na obiekt Odczyt."""
import logging
from collections import namedtuple

from .czas import lokalny_na_s
from .pomiary import Pomiar

log = logging.getLogger("cukier.analiza")

# Stany czujnika bez waznej wartosci (WYMAGANIA 3.2, punkt 7).
ZLE_STANY = {
    "WARM_UP", "CALIBRATION_REQUIRED", "CALIBRATING", "WAIT_TO_CALIBRATE", "CHANGE_SENSOR",
    "SEARCHING_FOR_SENSOR_SIGNAL", "NO_SENSOR_SIGNAL", "SENSOR_OFF", "SENSOR_DISCONNECTED",
    "NO_DATA_FROM_PUMP", "UNKNOWN",
}

# czujnik: (stan, wartosc, z_opisu); z_opisu = Low/High wynika z sensorState, a nie z liczby
Odczyt = namedtuple("Odczyt", "conduit_utc telefon_ok pompa_ok system sensor_state czujnik czas punkty")


def klasyfikuj(sg, sensor_state):
    """-> (stan, sg albo None, czy_z_opisu_czujnika)"""
    s = str(sensor_state or "").upper()
    if "BELOW" in s:
        return "Low", None, True
    if "ABOVE" in s:
        return "High", None, True
    if s in ZLE_STANY or sg is None or sg == 0:
        return "NoGoodData", None, False
    if isinstance(sg, bool) or not isinstance(sg, (int, float)) or not 0 < sg < 10000:
        return "Other", None, False
    sg = int(round(sg))
    if sg < 50:
        return "Low", None, False
    if sg > 400:
        return "High", None, False
    return "OK", sg, False


def _sekundy(x):
    """Epoch w ms (CareLink) -> s."""
    if isinstance(x, bool) or not isinstance(x, (int, float)) or x <= 0:
        return None
    return int(x / 1000) if x > 1e11 else int(x)


def _czas_pompy(d):
    for pole in ("sMedicalDeviceTime", "medicalDeviceTimeAsString", "medicalDeviceTime"):
        t = lokalny_na_s(d.get(pole))
        if t is not None:
            return t
    return None


def _czas_sg(x):
    for pole in ("timestamp", "datetime", "dateTime"):
        t = lokalny_na_s(x.get(pole))
        if t is not None:
            return t
    return None


def analizuj(d, zegar, teraz):
    conduit = _sekundy(d.get("lastConduitUpdateServerDateTime")) or _sekundy(d.get("lastConduitUpdateServerTime"))
    telefon_ok = d.get("conduitInRange") is not False
    pompa_ok = d.get("conduitMedicalDeviceInRange") is not False
    zegar.aktualizuj(_czas_pompy(d) if telefon_ok and pompa_ok else None, conduit or int(teraz))

    ost = d.get("lastSG") if isinstance(d.get("lastSG"), dict) else {}
    sgs = [x for x in (d.get("sgs") or []) if isinstance(x, dict)]
    kraniec = [t for t in (_czas_sg(x) for x in sgs) if t is not None]
    if kraniec and kraniec[0] - kraniec[-1] > 2 * 3600:
        sgs.reverse()       # oczekujemy kolejnosci od najstarszego
    if not ost and sgs:
        ost = sgs[-1]
    sensor_state = ost.get("sensorState") or d.get("sensorState")
    czujnik = klasyfikuj(ost.get("sg"), sensor_state)

    surowe = [(_czas_sg(x), klasyfikuj(x.get("sg"), x.get("sensorState"))) for x in sgs]
    t_ost = _czas_sg(ost)
    if not any(t == t_ost for t, _ in surowe):
        surowe.append((t_ost, czujnik))
    surowe = [x for x in surowe if x[0] is not None]

    punkty, czas = [], None
    utc = zegar.na_utc([t for t, _ in surowe]) if surowe else []
    for (lok, (stan, sg, _)), t in zip(surowe, utc):
        if lok == t_ost:
            czas = t
        if stan not in ("OK", "Low", "High"):
            continue
        if t > teraz + 120:
            log.warning("Pominieto pomiar z przyszlosci (%d s); sprawdz zegar pompy", t - teraz)
            continue
        punkty.append(Pomiar(t, stan, sg))
    if t_ost is None and czujnik[0] in ("Low", "High"):
        # Skrajna wartosc bez czasu nie moze zginac: przyjmij czas wyslania.
        czas = (conduit or int(teraz)) // 60 * 60
        punkty.append(Pomiar(czas, czujnik[0], None))
    return Odczyt(conduit, telefon_ok, pompa_ok, str(d.get("systemStatusMessage") or ""),
                  str(sensor_state or ""), czujnik, czas, punkty)
