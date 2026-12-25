"""Etap 1: protokol, statusy, symulator, serwer 1999."""
import os
import random
import socket
import time
import unittest

from cukier.protokol import Dekoder, odpowiedz
from cukier.serwer_tcp import SerwerTCP
from cukier.stan import Stan
from cukier.symulator import SCENARIUSZE, Symulator
from cukier.zrodlo import BladLogowania, BladSieci, Pobieracz, za_ile
from cukier.konfig import filtr, wczytaj

from .pomoc import T0, Zegar, czytaj, paczka, seria, zapytaj


class Statusy(unittest.TestCase):
    def setUp(self):
        self.z = Zegar()
        self.s = Stan("Europe/Warsaw", self.z)

    def rx(self):
        return odpowiedz(b"Rx", self.s)

    def test_przyklad_z_wymagan(self):
        w = [120, 126, 130, 139, None, 145, 148, 150]
        self.s.nowe_dane(paczka([(T0 - 300 * (7 - i), v) for i, v in enumerate(w) if v]))
        self.assertEqual(self.rx(), b"!150#\r")
        self.assertEqual(odpowiedz(b"Dx", self.s), b"!D;OK;1798146000;95;150,148,145,-,139,130,126,120#\r")

    def test_low_high(self):
        for stan, wzor in (("SG_BELOW_40_MGDL", b"!Low#\r"), ("SG_ABOVE_400_MGDL", b"!High#\r")):
            s = Stan("", self.z)
            s.nowe_dane(paczka(seria(3, T0 - 300) + [(T0, 0, stan)]))
            self.assertEqual(odpowiedz(b"Rx", s), wzor)
            litera = b"L" if b"Low" in wzor else b"H"
            self.assertIn(b";95;" + litera + b",120,120,120,-", odpowiedz(b"Dx", s))

    def test_granice(self):
        for sg, wzor in ((49, b"!Low#\r"), (50, b"!50#\r"), (400, b"!400#\r"), (401, b"!High#\r"), (1, b"!Low#\r")):
            s = Stan("", self.z)
            s.nowe_dane(paczka([(T0, sg)]))
            self.assertEqual(odpowiedz(b"Rx", s), wzor, sg)

    def test_bez_danych(self):
        self.assertEqual(self.rx(), b"!Other#\r")
        self.assertEqual(odpowiedz(b"Dx", self.s), b"!D;Other;0;-1;-,-,-,-,-,-,-,-#\r")
        self.s.blad_sieci()
        self.assertEqual(self.rx(), b"!NoServer#\r")

    def test_noserver_dopiero_po_10_min(self):
        self.s.nowe_dane(paczka(seria(3)))
        self.s.blad_sieci()
        self.z.t += 590
        self.assertEqual(self.rx(), b"!120#\r")
        self.z.t += 20
        self.assertEqual(self.rx(), b"!NoServer#\r")
        self.assertIn(b"!D;NoServer;1798146000;705;120,120,120,-", odpowiedz(b"Dx", self.s))

    def test_notrecived(self):
        for z in ({"conduitInRange": False}, {"conduitMedicalDeviceInRange": False}):
            self.s.nowe_dane(paczka(seria(3), **z))
            self.assertEqual(self.rx(), b"!NotRecived#\r")
        self.s.nowe_dane(paczka(seria(3), teraz=T0 - 900))      # telefon milczy > 15 min
        self.assertEqual((self.rx(), self.s.widok().kod), (b"!NotRecived#\r", "TELEFON_STARE"))
        s = Stan("", self.z)                                    # telefon ok, pomiar stary
        s.nowe_dane(paczka(seria(3, T0 - 900), teraz=T0))
        self.assertEqual((s.widok().status, s.widok().kod), ("NotRecived", "STARY_POMIAR"))

    def test_nogooddata(self):
        for stan in ("WARM_UP", "CALIBRATION_REQUIRED", "CHANGE_SENSOR", "SEARCHING_FOR_SENSOR_SIGNAL", "NO_ERROR_MESSAGE"):
            self.s.nowe_dane(paczka(seria(3, T0 - 300) + [(T0, 0, stan)]))
            self.assertEqual(self.rx(), b"!NoGoodData#\r")
        self.assertIn(b"!D;NoGoodData;1798145700;395;120", odpowiedz(b"Dx", self.s))

    def test_other_i_kolejnosc(self):
        self.s.nowe_dane(paczka([(T0, 0, "WARM_UP")], systemStatusMessage="UPDATING"))
        self.assertEqual(self.rx(), b"!Other#\r")
        self.s.nowe_dane(paczka([(T0, 0, "WARM_UP")], systemStatusMessage="UPDATING", conduitInRange=False))
        self.assertEqual(self.rx(), b"!NotRecived#\r")
        self.s.blad_logowania()
        self.assertEqual((self.rx(), self.s.widok().kod), (b"!Other#\r", "LOGOWANIE"))

    def test_low_bez_czasu_nie_ginie(self):
        self.s.nowe_dane(paczka(seria(3, T0 - 300), teraz=T0 + 60, lastSG={"sg": 0, "sensorState": "SG_BELOW_40_MGDL"}))
        self.assertEqual(self.s.widok().status, "Low")
        self.assertEqual(self.s.widok().osiem[0].stan, "Low")

    def test_dziwne_odpowiedzi(self):
        for d in ({}, {"lastSG": None, "sgs": None}, {"sgs": [None, 1, {}]}, {"lastSG": {"sg": "x"}},
                  {"lastSG": {"sg": 120, "timestamp": "2026-99-99T00:00:00"}}, {"lastSG": {"sg": True}}):
            s = Stan("", self.z)
            s.nowe_dane(d)
            self.assertIn(s.widok().status, ("Other", "NoGoodData", "NotRecived"), d)


class DekoderT(unittest.TestCase):
    def test_ramki(self):
        p = lambda b: Dekoder().podaj(b)
        self.assertEqual(p(b"!Rx#\r"), [b"Rx"])
        self.assertEqual(p(b"smiec\r\n#!Rx#\r\n!Dx#\r"), [b"Rx", b"Dx"])
        self.assertEqual(p(b"!Rx\r"), [None])
        self.assertEqual(p(b"!\r"), [None])
        self.assertEqual(p(b"!Rx#"), [])
        self.assertEqual(p(b"!" + b"a" * 29 + b"#\r"), [b"a" * 29])        # rowno 32 bajty
        self.assertEqual(p(b"!" + b"a" * 30 + b"#\r!Rx#\r"), [None, b"Rx"])  # 33 bajty
        d = Dekoder()
        self.assertEqual([x for b in b"!Dx#\r" for x in d.podaj(bytes([b]))], [b"Dx"])


class Serwer(unittest.TestCase):
    def setUp(self):
        self.s = Stan("", Zegar())
        self.s.nowe_dane(paczka(seria(8, sg=150)))
        self.tcp = SerwerTCP(self.s, "127.0.0.1", 0, bezczynnosc_s=1)
        self.tcp.start()
        self.addCleanup(self.tcp.stop)

    def test_polecenia(self):
        self.assertEqual(zapytaj(self.tcp.port, b"!Rx#\r"), b"!150#\r")
        self.assertEqual(zapytaj(self.tcp.port, b"!Xx#\r"), b"!Err#\r")
        self.assertEqual(zapytaj(self.tcp.port, b"!Rx#\r\n!Rx#\r\n", 2), b"!150#\r!150#\r")

    def test_smieci_nie_zawieszaja(self):
        los = random.Random(1)
        for _ in range(30):
            with socket.create_connection(("127.0.0.1", self.tcp.port), 5) as g:
                g.sendall(bytes(los.randrange(256) for _ in range(3000)))
        with socket.create_connection(("127.0.0.1", self.tcp.port), 5) as g:
            g.sendall(os.urandom(5000).replace(b"!", b"?") + b"!Rx#\r")
            self.assertEqual(czytaj(g), b"!150#\r")

    def test_wielu_klientow_naraz(self):
        g = [socket.create_connection(("127.0.0.1", self.tcp.port), 5) for _ in range(25)]
        try:
            for x in g:
                x.sendall(b"!Dx#\r")
            for x in g:
                self.assertTrue(czytaj(x).startswith(b"!D;OK;"))
        finally:
            for x in g:
                x.close()

    def test_bezczynne_zamykane(self):
        with socket.create_connection(("127.0.0.1", self.tcp.port), 5) as g:
            t = time.time()
            self.assertEqual(g.recv(10), b"")
            self.assertLess(abs(time.time() - t - 1), .8)

    def test_obcy_adres(self):
        t = SerwerTCP(self.s, "127.0.0.1", 0, dozwolony=filtr(["10.0.0.0/8"]))
        t.start()
        self.addCleanup(t.stop)
        with self.assertRaises((ConnectionError, AssertionError)):
            self.assertEqual(zapytaj(t.port, b"!Rx#\r"), b"!150#\r")


class SymulatorT(unittest.TestCase):
    OCZEKIWANE = {"wzrost": "OK", "spadek": "OK", "Low": "Low", "High": "High", "powtorka": "OK",
                  "przerwa": None, "NoServer": "NoServer", "NotRecived": "NotRecived",
                  "NoGoodData": "NoGoodData", "Other": "Other", "logowanie": "Other"}

    def test_kazdy_scenariusz(self):
        self.assertEqual(set(self.OCZEKIWANE), set(SCENARIUSZE))
        for nazwa, status in self.OCZEKIWANE.items():
            z = Zegar()
            s = Stan("", z)
            Pobieracz(Symulator(nazwa, z), s).krok()
            if status:
                self.assertEqual(s.widok().status, status, nazwa)

    def test_powtorzona_wartosc_ma_nowy_seq(self):
        z = Zegar()
        s, sym = Stan("", z), None
        p = Pobieracz(Symulator("powtorka", z), s)
        p.krok()
        a = s.widok()
        z.t += 300
        p.krok()
        b = s.widok()
        self.assertEqual((a.ostatni.sg, b.ostatni.sg), (150, 150))
        self.assertEqual(b.seq - a.seq, 300)

    def test_wszystkie_przez_dwa_dni(self):
        z = Zegar()
        s = Stan("", z)
        p = Pobieracz(Symulator(zegar=z), s)
        widziane = set()
        for _ in range(48 * 12):
            p.krok()
            widziane.add(s.widok().status)
            z.t += 300
        self.assertEqual(widziane, {"OK", "Low", "High", "NoServer", "NotRecived", "NoGoodData", "Other"})


class Odpytywanie(unittest.TestCase):
    def test_nigdy_czesciej_niz_60_s(self):
        for d in range(-5000, 5000, 7):
            self.assertTrue(60 <= za_ile(T0, T0 + d) <= 310)
        self.assertEqual(za_ile(T0, T0 - 60), 250)
        self.assertEqual(za_ile(T0, T0 - 400), 90)

    def test_odstepy_po_bledach(self):
        class Zle:
            blad = BladLogowania("x")

            def pobierz(self):
                raise self.blad
        z = Zle()
        p = Pobieracz(z, Stan("", Zegar()))
        self.assertEqual([p.krok() for _ in range(7)], [60, 120, 240, 480, 960, 1800, 1800])
        z.blad = BladSieci("x")
        self.assertEqual([p.krok(), p.krok()], [60, 60])


class Konfiguracja(unittest.TestCase):
    def test_przyklad_poprawny(self):
        k = wczytaj(os.path.join(os.path.dirname(__file__), "..", "..", "config.example.toml"))
        self.assertEqual((k["siec"]["port_tcp"], k["zrodlo"]["tryb"]), (1999, "symulacja"))

    def test_filtr(self):
        f = filtr(["192.168.0.0/16"])
        self.assertTrue(f("192.168.1.5") and f("::ffff:192.168.1.5"))
        self.assertFalse(f("8.8.8.8") or f("zle"))
        self.assertTrue(filtr(["192.168.1.0/16"])("192.168.1.10"))


if __name__ == "__main__":
    unittest.main()
