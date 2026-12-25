# Instalacja

[English](instalacja.en.md)

`cukier-serwer` oznacza tu alias SSH Twojego serwera. Polecenia dla Windows wpisuj w PowerShell.

## 1. Proxy na serwerze

**Klucz SSH.** Zastępuje hasło przy logowaniu na serwer. Utwórz go na swoim komputerze:

```powershell
ssh-keygen -t ed25519 -C cukier -f "$env:USERPROFILE\.ssh\cukier"
```

**Alias SSH.** Dopisz do pliku `C:\Users\TWOJA-NAZWA\.ssh\config` (utwórz go, jeśli nie istnieje):

```
Host cukier-serwer
    HostName ADRES-SERWERA
    User UZYTKOWNIK
    IdentityFile ~/.ssh/cukier
```

**Dodanie klucza na serwerze.** Jednorazowo podasz hasło do serwera:

```powershell
Get-Content "$env:USERPROFILE\.ssh\cukier.pub" | ssh cukier-serwer "mkdir -p ~/.ssh && chmod 700 ~/.ssh && cat >> ~/.ssh/authorized_keys && chmod 600 ~/.ssh/authorized_keys"
```

Polecenie `ssh cukier-serwer` powinno teraz logować bez pytania o hasło do serwera.

**Kopiowanie.** W katalogu projektu:

```powershell
ssh cukier-serwer "mkdir -p cukier"
scp -r proxy config.example.toml cukier-serwer:cukier/
```

**Instalacja.** Najpierw sprawdzenie, które niczego nie zmienia, potem instalacja:

```powershell
ssh -t cukier-serwer "sudo bash cukier/proxy/install.sh --sprawdz"
ssh -t cukier-serwer "sudo bash cukier/proxy/install.sh"
```

Skrypt zakłada użytkownika `cukier` bez logowania, katalog `/srv/cukier` i usługę `cukier.service`. Nie zmienia PostgreSQL, Node-RED, Grafany ani zapory. To samo polecenie służy do aktualizacji; `config.toml` i token zostają.

**Sprawdzenie.** Otwórz `http://ADRES-SERWERA:2000`. Strona pokaże napis SYMULACJA. Uruchom serwer ponownie i sprawdź, czy strona wraca sama.

**Zapora.** Jeśli strona działa na serwerze, a z innego komputera nie, porty blokuje zapora. Dla `ufw` i sieci 192.168.1.x:

```
sudo ufw allow from 192.168.1.0/24 to any port 1999,2000 proto tcp
```

**Dostęp.** Program przyjmuje połączenia tylko z sieci wpisanych w `config.toml` jako `dozwolone`. Nie przekierowuj portów 1999 i 2000 na routerze: dane zdrowotne nie są chronione hasłem.

## 2. Wyświetlacz

1. Połącz elementy według [schematu](schemat-polaczen.md).
2. W Arduino IDE dodaj w Preferencjach adres menedżera płytek `https://arduino.esp8266.com/stable/package_esp8266com_index.json` i zainstaluj pakiet **esp8266** w wersji 3.1.2. Dodatkowe biblioteki nie są potrzebne.
3. Utwórz plik `wyswietlacz/cukier/lokalne.h` z własnym hasłem sieci konfiguracyjnej (8-63 znaki):

   ```cpp
   #define HASLO_AP "wpisz-tu-wlasne-haslo"
   ```

4. Otwórz `wyswietlacz/cukier/cukier.ino`, wybierz płytkę **LOLIN(WEMOS) D1 R2 & mini** i wgraj program.
5. Jeśli obraz jest odwrócony lub obrócony, zmień `TYP_MODULU` w `stale.h`.

## 3. Ustawienia wyświetlacza

1. Połącz telefon z siecią `Cukier-XXXX`. Strona powinna otworzyć się sama; jeśli nie, wejdź na `http://192.168.4.1`.
2. Wpisz nazwę i hasło Wi-Fi (tylko 2,4 GHz) oraz adres IP proxy. Naciśnij **Zapisz**.
3. Po połączeniu matryca raz przewinie adres IP. Strona działa pod tym adresem i pod `http://cukier.local`.
4. Ustaw na routerze stały adres IP dla serwera proxy.
5. Buzer milczy, dopóki nie wpiszesz progu. Wpisz progi, naciśnij **Test buzera** i sprawdź przycisk wyciszenia.

Strona wyświetlacza też nie ma hasła: każdy w sieci lokalnej może zmienić ustawienia.

## 4. Konto CareLink

Potrzebujesz osobnego konta **Care Partner**, używanego tylko przez ten system i połączonego z kontem pacjenta w aplikacji CareLink Connect. Logowanie dwuskładnikowe (MFA) nie jest obsługiwane.

**Połączenie z pacjentem** zrób przed logowaniem skryptem. Skrypt nie pyta o pacjenta: listę obserwowanych osób podaje CareLink, a program bierze pierwszą. Konto ma więc obserwować tylko jedną osobę.

1. W aplikacji CareLink Connect zaloguj się na konto Care Partner i wyślij prośbę, podając nazwę użytkownika CareLink pacjenta. Oba konta muszą być z tego samego kraju.
2. Pacjent akceptuje prośbę w ciągu 24 godzin w aplikacji MiniMed Mobile (Synchronizacja z CareLink, zarządzanie opiekunami) albo na stronie CareLink Personal.
3. Sprawdź, czy w CareLink Connect widać odczyty, i wyloguj się z aplikacji. **Od chwili zalogowania skryptem nie loguj się na to konto nigdzie indziej.** Unieważnia to sesję serwera, a błąd pojawia się dopiero po ok. 3 godzinach.

Logowanie wykonuje człowiek na komputerze z ekranem, bo trzeba rozwiązać captchę. Potrzebne są: Firefox, Git i Python 3.11.

1. Pobierz skrypt logowania do folderu, który **nie** jest synchronizowany z chmurą:

   ```powershell
   git clone https://github.com/ondrej1024/carelink-python-client C:\carelink-login
   ```

   ```powershell
   cd C:\carelink-login
   ```

   ```powershell
   git checkout a627bd955932c06b3619a58332830b8ffdafddc7
   ```

2. Zainstaluj zależności:

   ```powershell
   py -3.11 -m venv venv
   ```

   ```powershell
   .\venv\Scripts\python -m pip install -r requirements.txt
   ```

3. Zaloguj się w oknie Firefoksa. Dla konta z USA dodaj `--us`:

   ```powershell
   .\venv\Scripts\python carelink_carepartner_api_login.py
   ```

   Powstanie plik `logindata.json`. Działa jak hasło: nie wysyłaj go nikomu. Jeśli skrypt pisze, że plik już istnieje, usuń stary i powtórz.

4. Skopiuj plik na serwer i zainstaluj go. Skrypt ustawi prawa 600, właściciela i zrobi kopię poprzedniego pliku w `dane/kopie`:

   ```powershell
   scp logindata.json cukier-serwer:logindata.json
   ```

   ```powershell
   ssh -t cukier-serwer "sudo bash cukier/proxy/install.sh --logindata logindata.json && rm logindata.json"
   ```

5. Usuń plik z komputera. Kopia używana gdzie indziej unieważniłaby sesję serwera:

   ```powershell
   Remove-Item logindata.json
   ```

6. Tylko za pierwszym razem: w `/srv/cukier/config.toml` zmień `tryb = "symulacja"` na `tryb = "carelink"` i uruchom `sudo systemctl restart cukier`.

## 5. Sprawdzenie na prawdziwych danych

1. Przez 24 godziny porównuj wartości z aplikacją. Token odświeża się sam; data zmiany pliku `/srv/cukier/dane/logindata.json` powinna się przesuwać.
2. Sprawdź, jak CareLink oznacza odczyty poza zakresem. Dziennik zapisuje nazwy stanów, bez wartości glukozy: `journalctl -u cukier | grep sensorState`.
3. Szczególnie ważne: czy przy bardzo niskim cukrze pojawia się `BELOW` w nazwie stanu, czy samo `sg` = 0. W drugim przypadku system pokaże ZŁE DANE zamiast ZA NISKO i trzeba poprawić `proxy/cukier/analiza.py`.
4. Zanonimizowaną odpowiedź do testów zapisze `sudo bash cukier/proxy/install.sh --zrzut zrzut.json`. Zwykłe wartości są zastąpione liczbą 120, daty przesunięte, a pola osobowe usunięte. Mimo to obejrzyj plik przed udostępnieniem.

## 6. Zapis do PostgreSQL przez Node-RED

Konfiguruje to człowiek. Przykładowa tabela:

```sql
CREATE TABLE glukoza (
    czas timestamptz PRIMARY KEY,
    sg   smallint,
    stan text NOT NULL
);
```

Node-RED pobiera co 5 minut `http://ADRES-SERWERA:2000/api/dane.json?n=500` i dla każdego elementu `pomiary` wykonuje:

```sql
INSERT INTO glukoza (czas, sg, stan) VALUES ($1, $2, $3) ON CONFLICT DO NOTHING;
```

Parametry: `czas`, `sg`, `stan`. Te same punkty można bezpiecznie pobierać wiele razy. Przerwy do ok. 42 godzin uzupełnią się same, o ile proxy w tym czasie działało; po restarcie proxy ma dane z 24 godzin.

## Odinstalowanie

```
sudo systemctl disable --now cukier
sudo rm /etc/systemd/system/cukier.service && sudo systemctl daemon-reload
sudo rm -r /srv/cukier
sudo userdel cukier
```
