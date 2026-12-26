"""Etap 2: bufor, czas, API, strona."""
import json
import unittest
import urllib.error
import urllib.request

from cukier.pomiary import Bufor, Pomiar
from cukier.serwer_www import SerwerWWW, dane_strony
from cukier.stan import Stan
from cukier.symulator import Symulator
from cukier.zrodlo import Pobieracz

from .pomoc import T0, Zegar, paczka, seria


class BuforT(unittest.TestCase):
    def test_pojemnosc_kolejnosc_duplikaty(self):
        b = Bufor()
        for i in reversed(range(700)):
            b.dodaj(Pomiar(T0 + i * 300, "OK", 100))
        for i in range(700):
            b.dodaj(Pomiar(T0 + i * 300, "OK", 100))
        t = [p.t for p in b.lista()]
        self.assertEqual(len(t), 500)
        self.assertEqual(t, [T0 + i * 300 for i in range(200, 700)])

    def test_osiem_z_tolerancja(self):
        b = Bufor()
        for d in (0, 310, 890, 1400):
            b.dodaj(Pomiar(T0 - d, "OK", 100 + d // 10))
        self.assertEqual([p and p.sg for p in b.osiem()], [100, 131, None, 189, None, 240, None, None])


class Restart(unittest.TestCase):
    def test_24h_po_restarcie_i_dorastanie_do_500(self):
        z = Zegar()
        s = Stan("", z)
        p = Pobieracz(Symulator("powtorka", z), s)
        p.krok()
        self.assertEqual(len(s.pomiary(500)), 288)
        for _ in range(300):
            z.t += 300
            p.krok()
        pelne = s.pomiary(500)
        self.assertEqual(len(pelne), 500)
        self.assertTrue(all(b.t - a.t == 300 for a, b in zip(pelne, pelne[1:])))
        po = Stan("", z)
        Pobieracz(Symulator("powtorka", z), po).krok()
        self.assertEqual(po.widok().seq, s.widok().seq)
        self.assertEqual([x.t for x in po.pomiary(500)], [x.t for x in pelne[-288:]])

    def test_uzupelnianie_luki(self):
        z = Zegar()
        s = Stan("", z)
        s.nowe_dane(paczka(seria(10)))
        z.t += 7200
        s.nowe_dane(paczka(seria(40, T0 + 7200)))
        self.assertEqual(len(s.pomiary(500)), 40)

    def test_niewazne_pomijane(self):
        s = Stan("", Zegar())
        s.nowe_dane(paczka([(T0 - 600, 100), (T0 - 300, 0, "WARM_UP"), (T0, 110)]))
        self.assertEqual([p.sg for p in s.pomiary(500)], [100, 110])


class Czas(unittest.TestCase):
    LATO = 1792890000       # 2026-10-25 01:00 UTC, koniec czasu letniego w Polsce
    ZIMA = 1774746000       # 2026-03-29 01:00 UTC, poczatek czasu letniego

    def _przejscie(self, chwila, przed, po):
        """Zegar pompy przestawiony w danej chwili; historia ma stary czas lokalny."""
        z = Zegar(chwila - 3570)
        s = Stan("", z)
        s.nowe_dane(paczka(seria(100, chwila - 3600), przed))
        for i in range(-11, 24):
            t = chwila + i * 300
            z.t = t + 30
            pkt = [(chwila + j * 300, 120) for j in range(-100, i + 1)]
            d = paczka(pkt, przed if i < 0 else po)
            for (tt, _), x in zip(pkt, d["sgs"]):
                x["timestamp"] = paczka([(tt, 1)], przed if tt < chwila else po)["lastSG"]["timestamp"]
            s.nowe_dane(d)
            self.assertEqual((s.widok().status, s.widok().seq), ("OK", t))
        return [p.t for p in s.pomiary(500)], s, d, z

    def test_koniec_czasu_letniego(self):
        t, _, d, z = self._przejscie(self.LATO, 7200, 3600)
        self.assertTrue(all(b - a == 300 for a, b in zip(t, t[1:])))
        po = Stan("", z)                    # takze po restarcie proxy
        po.nowe_dane(d)
        t = [p.t for p in po.pomiary(500)]
        self.assertTrue(all(b - a == 300 for a, b in zip(t, t[1:])))

    def test_poczatek_czasu_letniego(self):
        t, *_ = self._przejscie(self.ZIMA, 3600, 7200)
        self.assertTrue(all(b - a == 300 for a, b in zip(t, t[1:])))

    def test_zegar_pompy_spozniony_7_min(self):
        s = Stan("", Zegar())
        s.nowe_dane(paczka(seria(5), 3600 - 420))
        self.assertEqual((s.widok().seq, s.widok().status), (T0, "OK"))

    def test_zegar_pompy_o_cala_dobe_zly(self):
        s = Stan("", Zegar())
        s.nowe_dane(paczka(seria(5), 3600 + 86400))
        self.assertEqual((s.widok().seq, s.widok().status), (T0, "OK"))

    def test_drobne_opoznienia_nie_zmieniaja_seq(self):
        z = Zegar()
        s = Stan("", z)
        for d in (0, 20, 100, 119, 45):
            x = paczka(seria(5))
            x["lastConduitUpdateServerDateTime"] += d * 1000
            s.nowe_dane(x)
            self.assertEqual(s.widok().seq, T0)
        self.assertEqual(len(s.pomiary(500)), 5)

    def test_bez_zegara_pompy_strefa_z_konfiguracji(self):
        d = paczka(seria(5))
        del d["sMedicalDeviceTime"]
        s = Stan("Europe/Warsaw", Zegar())
        s.nowe_dane(d)
        self.assertEqual(s.widok().seq, T0)


class WWW(unittest.TestCase):
    def setUp(self):
        self.z = Zegar()
        self.s = Stan("", self.z)
        self.s.nowe_dane(paczka([(T0 - 600, 0, "SG_BELOW_40_MGDL"), (T0 - 300, 148), (T0, 150)]))
        self.w = SerwerWWW(self.s, "127.0.0.1", 0)
        self.w.start()
        self.addCleanup(self.w.stop)

    def get(self, sciezka):
        try:
            with urllib.request.urlopen("http://127.0.0.1:%d%s" % (self.w.port, sciezka), timeout=5) as r:
                return r.status, r.read().decode("utf-8")
        except urllib.error.HTTPError as e:
            return e.code, e.read().decode("utf-8")

    def test_format_api(self):
        kod, t = self.get("/api/dane.json?n=500")
        d = json.loads(t)
        self.assertEqual(kod, 200)
        self.assertEqual(list(d), ["status", "seq", "wiek_s", "szczegoly", "pomiary"])
        self.assertEqual((d["status"], d["seq"], d["wiek_s"], d["szczegoly"]), ("OK", T0, 95, ""))
        self.assertEqual(d["pomiary"][0], {"t": T0 - 600, "czas": "2026-12-24T20:50:00Z", "sg": None, "stan": "Low"})
        self.assertEqual(d["pomiary"][-1], {"t": T0, "czas": "2026-12-24T21:00:00Z", "sg": 150, "stan": "OK"})

    def test_od_i_n(self):
        ile = lambda q: [p["t"] for p in json.loads(self.get("/api/dane.json?" + q)[1])["pomiary"]]
        self.assertEqual(ile("n=500&od=%d" % (T0 - 600)), [T0 - 300, T0])
        self.assertEqual(ile("od=%d" % T0), [])
        self.assertEqual(ile("n=1"), [T0])
        self.assertEqual(ile("n=0"), [])
        self.assertEqual(len(ile("n=99999")), 3)
        for zle in ("n=x", "n=-1", "od=", "od=1e9"):
            self.assertEqual(self.get("/api/dane.json?" + zle)[0], 400)

    def test_zdrowie(self):
        self.assertEqual(self.get("/zdrowie")[0], 200)
        self.s.blad_logowania()
        kod, t = self.get("/zdrowie")
        self.assertEqual((kod, json.loads(t)["kod"]), (503, "LOGOWANIE"))
        self.assertEqual(json.loads(self.get("/api/dane.json")[1])["szczegoly"], "Wymagane ponowne logowanie")

    def test_strona(self):
        kod, t = self.get("/")
        self.assertEqual(kod, 200)
        self.assertIn("Nie zastępuje alarmów pompy i nie służy do dawkowania insuliny", t)
        self.assertNotIn("%SYMULACJA%", t)
        link = '<a href="https://spec-electronic.pl"'
        self.assertEqual(t.count(link), 1)
        self.assertNotIn("https://", t.replace(link, ""))   # nic z internetu poza linkiem autora
        self.assertEqual(self.get("/../config.toml")[0], 404)
        self.assertEqual(json.loads(self.get("/api/strona.json")[1])["roznica"], 2)

    def test_brak_trendu_poza_zakresem(self):
        s = Stan("", self.z)
        s.nowe_dane(paczka([(T0 - 300, 0, "SG_BELOW_40_MGDL"), (T0, 0, "SG_BELOW_40_MGDL")]))
        self.assertIsNone(dane_strony(s)["roznica"])


if __name__ == "__main__":
    unittest.main()
