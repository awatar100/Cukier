"""Strona WWW i API, port 2000."""
import json
import logging
import os
import threading
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit

from . import WERSJA
from .pomiary import POJEMNOSC

log = logging.getLogger("cukier.www")
_STRONA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "strona.html")


def _pomiar(p):
    return {"t": p.t, "czas": datetime.fromtimestamp(p.t, timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
            "sg": p.sg, "stan": p.stan}


def _liczba(zapytanie, nazwa, domyslna):
    if nazwa not in zapytanie:
        return domyslna
    tekst = zapytanie[nazwa][-1]
    if not (tekst.isascii() and tekst.isdigit() and len(tekst) <= 12):
        raise ValueError("Zla wartosc parametru " + nazwa)
    return int(tekst)


def dane_api(stan, n=POJEMNOSC, od=None):
    w = stan.widok()
    return {"status": w.status, "seq": w.seq, "wiek_s": w.wiek_s, "szczegoly": w.szczegoly,
            "pomiary": [_pomiar(p) for p in stan.pomiary(min(n, POJEMNOSC), od)]}


def dane_strony(stan):
    """Jak API, plus pola potrzebne tylko stronie."""
    w = stan.widok()
    sensor, system = stan.surowe()
    v = [{"Low": 50, "High": 400}.get(p.stan, p.sg) if p else None for p in w.osiem[:2]]
    # Dwa odczyty poza zakresem (Low, Low) nie mowia nic o trendzie.
    znany = None not in v and not (w.osiem[0].stan == w.osiem[1].stan != "OK")
    return {"status": w.status, "kod": w.kod, "seq": w.seq, "wiek_s": w.wiek_s,
            "roznica": v[0] - v[1] if znany else None,
            "sensorState": sensor, "systemStatusMessage": system,
            "pomiary": [[p.t, p.sg, p.stan] for p in stan.pomiary(POJEMNOSC)]}


def _obsluga(stan, dozwolony, symulacja):
    with open(_STRONA, encoding="utf-8") as f:
        strona = f.read().replace("%SYMULACJA%", "1" if symulacja else "").encode("utf-8")

    class Obsluga(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"
        server_version = "Cukier"
        sys_version = ""
        timeout = 30

        def log_message(self, *a):
            pass

        def _wyslij(self, kod, typ, tresc):
            self.send_response(kod)
            self.send_header("Content-Type", typ)
            self.send_header("Content-Length", str(len(tresc)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Content-Type-Options", "nosniff")
            self.send_header("X-Frame-Options", "DENY")
            self.send_header("Content-Security-Policy",
                             "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
                             "connect-src 'self'; img-src data:")
            self.end_headers()
            if self.command != "HEAD":
                self.wfile.write(tresc)

        def _json(self, obiekt, kod=200):
            self._wyslij(kod, "application/json; charset=utf-8",
                         json.dumps(obiekt, ensure_ascii=False, separators=(",", ":")).encode("utf-8"))

        def do_GET(self):
            if not dozwolony(self.client_address[0]):
                self.close_connection = True
                return self._json({"blad": "Dostep tylko z sieci lokalnej"}, 403)
            u = urlsplit(self.path)
            if u.path == "/":
                return self._wyslij(200, "text/html; charset=utf-8", strona)
            if u.path == "/api/dane.json":
                try:
                    q = parse_qs(u.query, keep_blank_values=True)
                    return self._json(dane_api(stan, _liczba(q, "n", POJEMNOSC), _liczba(q, "od", None)))
                except ValueError as e:
                    return self._json({"blad": str(e)}, 400)
            if u.path == "/api/strona.json":
                return self._json(dane_strony(stan))
            if u.path == "/zdrowie":
                w = stan.widok()
                # 503 tylko, gdy proxy nie moze pobierac danych; stan czujnika to nie awaria uslugi.
                zle = w.status == "NoServer" or w.kod == "LOGOWANIE"
                return self._json({"dziala": not zle, "wersja": WERSJA, "status": w.status, "kod": w.kod,
                                   "wiek_s": w.wiek_s, "kontakt_carelink_s": stan.wiek_kontaktu(),
                                   "pomiarow": len(stan.pomiary(POJEMNOSC))}, 503 if zle else 200)
            return self._json({"blad": "Nie ma takiej strony"}, 404)

        do_HEAD = do_GET

    return Obsluga


class _Serwer(ThreadingHTTPServer):
    daemon_threads = True

    def handle_error(self, request, client_address):
        pass        # zerwane polaczenia przegladarek


class SerwerWWW:
    def __init__(self, stan, adres="0.0.0.0", port=2000, dozwolony=None, symulacja=False):
        self._s = _Serwer((adres, port), _obsluga(stan, dozwolony or (lambda ip: True), symulacja))
        self.port = self._s.server_address[1]

    def start(self):
        threading.Thread(target=self._s.serve_forever, name="www", daemon=True).start()
        log.info("WWW: port %d", self.port)

    def stop(self):
        self._s.shutdown()
        self._s.server_close()
