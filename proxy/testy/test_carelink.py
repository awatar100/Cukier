"""Etap 5 bez konta: adapter CareLink z podstawionym serwerem."""
import base64
import json
import os
import tempfile
import time
import unittest

try:
    import requests
except ImportError:
    requests = None

from cukier.zrodlo import BladLogowania, BladSieci
from cukier.zrzut import anonimizuj

from .pomoc import T0, paczka, seria


def token(wazny_s):
    d = {"exp": time.time() + wazny_s, "token_details": {"country": "PL", "preferred_username": "u"}}
    return "a." + base64.b64encode(json.dumps(d).encode()).decode().rstrip("=") + ".c"


class Odp:
    def __init__(self, dane, kod=200):
        self.dane, self.status_code = dane, kod

    def json(self):
        return self.dane


@unittest.skipIf(requests is None, "brak biblioteki requests")
class CareLink(unittest.TestCase):
    def setUp(self):
        from cukier.carelink import ZrodloCareLink
        k = tempfile.TemporaryDirectory()
        self.addCleanup(k.cleanup)
        self.plik = os.path.join(k.name, "logindata.json")
        self.zapisz(token(7200))
        self.z = ZrodloCareLink(self.plik)
        self.kod_danych, self.kod_tokenu, self.siec = 200, 200, True
        self.pacjenci, self.kod_pacjentow = [{"username": "p"}], 200
        self.blad = "invalid_grant"
        self.limity = []
        self._get, self._post = requests.get, requests.post
        requests.get, requests.post = self.get, self.post
        self.addCleanup(lambda: (setattr(requests, "get", self._get), setattr(requests, "post", self._post)))

    def zapisz(self, t):
        with open(self.plik, "w") as f:
            json.dump({"access_token": t, "refresh_token": "stary", "scope": "s", "client_id": "c"}, f)

    def get(self, url, **k):
        self.limity.append(k.get("timeout"))
        if not self.siec:
            raise requests.exceptions.ConnectionError()
        if "discover" in url:
            return Odp({"supportedCountries": [{"PL": {"region": "EU"}}],
                        "CP": [{"region": "EU", "UseSSOConfiguration": "sso", "sso": "http://sso",
                                "baseUrlCareLink": "http://cl", "baseUrlCumulus": "http://cu"}]})
        if url == "http://sso":
            return Odp({"server": {"hostname": "h", "port": 1, "prefix": ""},
                        "system_endpoints": {"token_endpoint_path": "/token"}})
        if url.endswith("/users/me"):
            return Odp({"role": "CARE_PARTNER_OUS"}, self.kod_danych) if self.kod_danych == 200 else Odp({}, self.kod_danych)
        return Odp(self.pacjenci, self.kod_pacjentow)

    def post(self, url, **k):
        self.limity.append(k.get("timeout"))
        if not self.siec:
            raise requests.exceptions.ConnectionError()
        if url.endswith("/token"):
            return Odp({"access_token": token(7200), "refresh_token": "nowy", "error": self.blad}, self.kod_tokenu)
        return Odp({"patientData": paczka(seria(3))}, self.kod_danych)

    def test_pobranie_i_limity(self):
        self.assertEqual(self.z.pobierz()["lastSG"]["sg"], 120)
        self.assertTrue(self.limity and all(self.limity))

    def test_odswiezenie_tokenu_zapisane(self):
        self.zapisz(token(10))
        with self.assertLogs("cukier.carelink", "INFO") as dziennik:
            self.z.pobierz()
        self.assertEqual(len(dziennik.output), 1)
        self.assertIn("odswiezone automatycznie", dziennik.output[0])
        with open(self.plik) as f:
            self.assertEqual(json.load(f)["refresh_token"], "nowy")
        self.assertEqual(os.listdir(os.path.dirname(self.plik)), ["logindata.json"])
        if os.name == "posix":
            self.assertEqual(os.stat(self.plik).st_mode & 0o777, 0o600)

    def test_pacjent_polaczony_pozniej(self):
        self.pacjenci = []
        with self.assertRaisesRegex(BladSieci, "nie ma polaczonego pacjenta"):
            self.z.pobierz()
        self.pacjenci, self.kod_pacjentow = {}, 503
        with self.assertRaisesRegex(BladSieci, "lista pacjentow, HTTP 503"):
            self.z.pobierz()
        self.pacjenci, self.kod_pacjentow = [{"username": "p"}], 200
        self.assertEqual(self.z.pobierz()["lastSG"]["sg"], 120)      # bez restartu programu

    def test_odrzucone_odswiezenie(self):
        self.zapisz(token(10))
        self.kod_tokenu = 400
        with self.assertRaises(BladLogowania):
            self.z.pobierz()
        self.assertFalse(self.z.zmieniono_logowanie())
        os.utime(self.plik, ns=(1, 1))
        self.assertTrue(self.z.zmieniono_logowanie())

    def test_powod_odmowy_bez_tajnych_danych(self):
        self.kod_tokenu = 403
        for blad, oczekiwane in (("invalid_grant", "invalid_grant"), ("Token ABC123", "bez kodu"), (None, "bez kodu")):
            self.zapisz(token(10))
            self.blad = blad
            with self.assertLogs("cukier.carelink", "WARNING") as dziennik, self.assertRaises(BladLogowania):
                self.z.pobierz()
            t = " ".join(dziennik.output)
            self.assertIn("HTTP 403, " + oczekiwane, t)
            for tajne in ("ABC123", "stary", "nowy"):
                self.assertNotIn(tajne, t)

    def test_odrzucone_logowanie_na_starcie(self):
        self.kod_danych, self.kod_tokenu = 401, 400
        with self.assertRaises(BladLogowania):
            self.z.pobierz()

    def test_siec_i_awaria_serwera(self):
        self.siec = False
        with self.assertRaises(BladSieci):
            self.z.pobierz()
        self.siec = True
        self.z.pobierz()
        self.siec = False
        with self.assertRaises(BladSieci):
            self.z.pobierz()
        self.siec, self.kod_danych = True, 503
        with self.assertRaises(BladSieci):
            self.z.pobierz()

    def test_brak_i_uszkodzony_plik(self):
        with open(self.plik, "w") as f:
            f.write("{zle")
        with self.assertRaises(BladLogowania):
            self.z.pobierz()
        os.unlink(self.plik)
        with self.assertRaises(BladLogowania):
            self.z.pobierz()


class Zrzut(unittest.TestCase):
    def test_nic_osobistego(self):
        d = paczka(seria(3, sg=173) + [(T0 + 300, 0, "SG_BELOW_40_MGDL")], firstName="Imie-X", lastName="Nazwisko-X",
                   conduitSerialNumber="SN-1", medicalDeviceSerialNumber="SN-2")
        t = json.dumps(anonimizuj(d))
        for tajne in ("Imie-X", "Nazwisko-X", "SN-1", "SN-2", "173", "2026-12-24"):
            self.assertNotIn(tajne, t)
        self.assertIn("SG_BELOW_40_MGDL", t)
        self.assertIn("firstName", json.loads(t)["_nazwy_innych_pol"])


if __name__ == "__main__":
    unittest.main()
