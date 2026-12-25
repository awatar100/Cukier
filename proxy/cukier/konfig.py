"""Wczytanie config.toml."""
import ipaddress

try:
    import tomllib
except ImportError:             # Python < 3.11
    import tomli as tomllib

DOMYSLNE = {
    "zrodlo": {"tryb": "carelink", "scenariusz": "wszystkie", "logindata": "/srv/cukier/dane/logindata.json",
               "strefa": "Europe/Warsaw"},
    "siec": {"adres": "0.0.0.0", "port_tcp": 1999, "port_www": 2000,
             "dozwolone": ["127.0.0.0/8", "10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16"]},
}


def wczytaj(plik=None):
    k = {s: dict(v) for s, v in DOMYSLNE.items()}
    if plik:
        with open(plik, "rb") as f:
            for sekcja, pola in tomllib.load(f).items():
                if sekcja not in k or not isinstance(pola, dict):
                    raise ValueError("Nieznana sekcja w konfiguracji: %s" % sekcja)
                for nazwa, wartosc in pola.items():
                    if nazwa not in k[sekcja] or type(wartosc) is not type(DOMYSLNE[sekcja][nazwa]):
                        raise ValueError("Zle ustawienie: [%s] %s" % (sekcja, nazwa))
                    k[sekcja][nazwa] = wartosc
    if k["zrodlo"]["tryb"] not in ("carelink", "symulacja"):
        raise ValueError("[zrodlo] tryb: 'carelink' albo 'symulacja'")
    return k


def filtr(sieci):
    # strict=False: "192.168.1.0/16" znaczy to samo co "192.168.0.0/16"
    sieci = [ipaddress.ip_network(s, strict=False) for s in sieci]

    def dozwolony(ip):
        try:
            a = ipaddress.ip_address(ip.split("%")[0])
        except ValueError:
            return False
        a = getattr(a, "ipv4_mapped", None) or a
        return any(a in s for s in sieci if s.version == a.version)
    return dozwolony
