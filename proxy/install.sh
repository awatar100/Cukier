#!/usr/bin/env bash
# Instalacja lub aktualizacja proxy Cukier. Uruchamia czlowiek:
#   sudo ./install.sh                       instalacja albo aktualizacja
#   sudo ./install.sh --sprawdz             tylko sprawdzenie serwera, bez zmian
#   sudo ./install.sh --logindata PLIK      podmiana tokenu CareLink (z kopia zapasowa)
#   sudo ./install.sh --zrzut PLIK          jednorazowe, zanonimizowane dane testowe z CareLink
# Nie zmienia PostgreSQL, Node-RED, Grafany ani zapory.
set -euo pipefail

CEL=/srv/cukier
USLUGA=cukier.service
JEDNOSTKA=/etc/systemd/system/$USLUGA
ZRODLO=$(cd "$(dirname "$0")" && pwd)

blad() { echo "BLAD: $*" >&2; exit 1; }
[ "$(id -u)" -eq 0 ] || blad "uruchom przez sudo"

zdrowie() {   # czeka do 20 s na odpowiedz uslugi
  python3 - "$1" <<'PY'
import sys, time, urllib.error, urllib.request
for _ in range(20):
    try:
        print(urllib.request.urlopen("http://127.0.0.1:%s/zdrowie" % sys.argv[1], timeout=3).read().decode()); sys.exit(0)
    except urllib.error.HTTPError as e:      # 503: usluga dziala, ale nie ma lacznosci z CareLink
        print(e.read().decode()); sys.exit(0)
    except OSError:
        time.sleep(1)
sys.exit(1)
PY
}

sprawdz() {
  command -v systemctl >/dev/null || blad "potrzebny jest systemd"
  command -v python3 >/dev/null || blad "brak python3"
  # shellcheck disable=SC1091
  ( . /etc/os-release; echo "System: ${PRETTY_NAME:-nieznany}" )
  echo "Python: $(python3 -c 'import platform; print(platform.python_version())')"
  python3 -c 'import sys; sys.exit(sys.version_info < (3, 10))' || blad "potrzebny Python 3.10 lub nowszy"
  python3 -c 'import venv, ensurepip' 2>/dev/null || blad "brak modulu venv; zainstaluj pakiet python3-venv"
  if ! systemctl is-active --quiet "$USLUGA"; then
    for port in 1999 2000; do
      if python3 - "$port" <<'PY'
import socket, sys
s = socket.socket()
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
try:
    s.bind(("0.0.0.0", int(sys.argv[1])))
except OSError:
    sys.exit(1)
PY
      then echo "Port $port: wolny"; else blad "port $port jest zajety przez inny program"; fi
    done
  fi
  if [ -e "$CEL" ] && [ ! -d "$CEL/app/cukier" ] && [ -n "$(ls -A "$CEL")" ]; then
    blad "$CEL istnieje i zawiera inne pliki; sprawdz je najpierw"
  fi
}

podmien_token() {
  [ -f "$1" ] || blad "nie ma pliku $1"
  [ -d "$CEL/dane" ] || blad "najpierw zainstaluj usluge"
  python3 -c 'import json, sys
d = json.load(open(sys.argv[1]))
sys.exit(any(k not in d for k in ("access_token", "refresh_token", "scope", "client_id")))' "$1" 2>/dev/null \
    || blad "to nie jest poprawny logindata.json"
  systemctl stop "$USLUGA"      # inaczej usluga moglaby nadpisac nowy token
  if [ -f "$CEL/dane/logindata.json" ]; then
    install -d -o cukier -g cukier -m 700 "$CEL/dane/kopie"
    cp -p "$CEL/dane/logindata.json" "$CEL/dane/kopie/logindata-$(date +%Y%m%d-%H%M%S).json"
  fi
  install -o cukier -g cukier -m 600 "$1" "$CEL/dane/logindata.json"
  systemctl start "$USLUGA"
  echo "Token podmieniony. Usun teraz plik zrodlowy: $1"
  grep -Eq '^ *tryb *= *"carelink"' "$CEL/config.toml" || echo "UWAGA: w $CEL/config.toml ustaw tryb = \"carelink\" i zrob: systemctl restart cukier"
}

zrzut() {
  systemctl stop "$USLUGA"      # tylko jeden program naraz moze odswiezac token
  trap 'systemctl start "$USLUGA"' EXIT
  ( cd "$CEL/app" && runuser -u cukier -- "$CEL/venv/bin/python" -m cukier --config "$CEL/config.toml" --zrzut "$CEL/dane/zrzut.json" )
  install -m 600 "$CEL/dane/zrzut.json" "$1"
  rm -f "$CEL/dane/zrzut.json"
  echo "Obejrzyj plik przed udostepnieniem: $1"
}

instaluj() {
  sprawdz
  [ -f "$ZRODLO/cukier/__main__.py" ] || blad "uruchom skrypt z katalogu proxy"
  getent passwd cukier >/dev/null || useradd --system --user-group --home-dir "$CEL" --no-create-home --shell /usr/sbin/nologin cukier
  install -d -o root -g root -m 755 "$CEL"
  install -d -o cukier -g cukier -m 700 "$CEL/dane"

  rm -rf "$CEL/app.nowa"
  install -d -m 755 "$CEL/app.nowa"
  cp -r "$ZRODLO/cukier" "$ZRODLO/vendor" "$ZRODLO/requirements.txt" "$CEL/app.nowa/"
  find "$CEL/app.nowa" -name __pycache__ -type d -prune -exec rm -rf {} +
  chown -R root:root "$CEL/app.nowa"
  chmod -R u=rwX,go=rX "$CEL/app.nowa"

  [ -x "$CEL/venv/bin/python" ] || python3 -m venv "$CEL/venv"
  "$CEL/venv/bin/python" -m pip install --quiet --disable-pip-version-check -r "$ZRODLO/requirements.txt"

  if [ ! -f "$CEL/config.toml" ]; then
    przyklad=$ZRODLO/../config.example.toml
    [ -f "$przyklad" ] || przyklad=$ZRODLO/config.example.toml
    [ -f "$przyklad" ] || blad "brak config.example.toml"
    install -o root -g cukier -m 640 "$przyklad" "$CEL/config.toml"
    echo "Utworzono $CEL/config.toml (tryb symulacji)"
  fi
  # Sprawdzenie nowej wersji przed zatrzymaniem starej.
  ( cd "$CEL/app.nowa" && "$CEL/venv/bin/python" -B -c 'import sys; from cukier.konfig import wczytaj, filtr; filtr(wczytaj(sys.argv[1])["siec"]["dozwolone"])' "$CEL/config.toml" ) \
    || blad "bledny $CEL/config.toml; dzialajaca wersja nie zostala zmieniona"

  rm -rf "$CEL/app.stara"
  if [ -d "$CEL/app" ]; then mv "$CEL/app" "$CEL/app.stara"; fi
  mv "$CEL/app.nowa" "$CEL/app"
  install -o root -g root -m 644 "$ZRODLO/cukier.service" "$JEDNOSTKA"
  systemctl daemon-reload
  systemctl enable "$USLUGA"
  systemctl restart "$USLUGA"

  port=$(cd "$CEL/app" && "$CEL/venv/bin/python" -B -c 'import sys; from cukier.konfig import wczytaj; print(wczytaj(sys.argv[1])["siec"]["port_www"])' "$CEL/config.toml")
  zdrowie "$port" || blad "usluga nie odpowiada; zobacz: journalctl -u cukier -n 50"
  echo "Gotowe: http://ADRES-SERWERA:$port"
}

case "${1:-}" in
  "") instaluj ;;
  --sprawdz) sprawdz ;;
  --logindata) podmien_token "${2:?podaj plik}" ;;
  --zrzut) zrzut "${2:?podaj plik}" ;;
  *) blad "nieznana opcja: $1" ;;
esac
