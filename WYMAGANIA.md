# Cukier: podgląd poziomu glukozy z CareLink

Wymagania dla Claude Code, **wersja 2.1** (24.12.2026). Zastępuje wcześniejsze. Katalog lokalny: `D:\Cloud\Cukier`. Katalog na serwerze: `/srv/cukier`.

System pokazuje osobie słabowidzącej odczyty z pompy Medtronic na wyświetlaczu LED i na stronie WWW.
**To tylko podgląd.** Nie zastępuje alarmów pompy i nie służy do dawkowania insuliny. To zdanie ma być w README i na stronie WWW.

```
pompa -> telefon (MiniMed Mobile) -> chmura CareLink -> proxy Linux -> TCP 1999 -> Wemos D1 mini + 4x MAX7219
                                                                   \-> HTTP 2000 -> przeglądarka
                                                                                 \-> Node-RED -> PostgreSQL -> Grafana (konfiguruje człowiek)
```

## 0. Zasady pracy

1. Pracuj etapami z rozdziału 6. Po każdym etapie pokaż wynik testów i poczekaj na akceptację.
2. Gdy czegoś brakuje, zapytaj. Nie zmieniaj protokołu ani progów samodzielnie.
3. Etapy 1-4 muszą działać **bez konta CareLink**, na symulatorze.
4. Sekrety:
   - Z serwerem łącz się przez alias SSH `cukier-serwer` i klucz. Nie proś o hasło i nie zapisuj go w żadnym pliku.
   - Polecenia wymagające `sudo` zbierz w `proxy/install.sh`. Uruchamia go człowiek.
   - Do repozytorium nie trafiają: `logindata.json`, `.env`, hasła, adresy IP, prawdziwe odczyty, imiona. Załóż `.gitignore` przed pierwszym commitem.
   - `logindata.json` nie może leżeć w `D:\Cloud` (folder synchronizowany).
5. Na serwerze działają już PostgreSQL, Node-RED i Grafana. Nie zmieniaj ich konfiguracji. Przed instalacją sprawdź wersję systemu, wersję Pythona i czy porty 1999 i 2000 są wolne.

## 1. Decyzje zatwierdzone przez człowieka

| Nr | Ustalenie |
|----|-----------|
| D0 | Proxy trzyma pomiary tylko w RAM. Trwały zapis robi Node-RED do PostgreSQL |
| D1 | Poniżej 50: ZA NISKO. Powyżej 400: ZA WYSOKO |
| D2 | Wykres na module 4 przesuwa się w lewo, najnowszy słupek po prawej |
| D3 | Skala wykresu do wyboru: pełna 50-400 albo zakres podany przez człowieka, np. 80-200 |
| D4 | Brak domyślnych progów. Bez wpisanego progu buzer milczy. Buzer to tylko dodatek |
| D5 | Opcja powtarzania alarmu co 30-120 s |
| D6 | Domyślnie największe cyfry |
| D7 | Domyślnie odpytywanie proxy co 5 minut |
| P1 | Powtarzany alarm ucisza przycisk przy urządzeniu (pin D6) oraz przycisk na stronie, na 30 min |
| P2 | Powtarzanie jest domyślnie wyłączone. Po włączeniu domyślnie co 60 s |
| P3 | Odczyt poniżej 50 uruchamia alarm od razu, bez drugiego pomiaru, ale tylko gdy próg niski jest wpisany |

Nie ma otwartych pytań. Do sprawdzenia na prawdziwych danych zostaje punkt 3.2 (etap 5).

## 2. Protokół TCP, port 1999

Zwykłe połączenie TCP z tekstem ASCII (można testować programem telnet, ale bez negocjacji opcji telnet).

- Ramka: `!` treść `#` CR (0x0D). Serwer ignoruje LF i bajty przed `!`.
- Klient wysyła jedno polecenie, serwer odpowiada jedną ramką. Połączenie może pozostać otwarte. Bezczynne zamykane po 30 s.
- Maksymalna długość polecenia: 32 bajty. Nieznane polecenie: `!Err#`.
- Serwer odpowiada natychmiast z pamięci. **Zapytanie klienta nigdy nie wywołuje zapytania do CareLink.**
- Obsługa co najmniej 10 klientów naraz.

### 2.1 `!Rx#`: prosta odpowiedź

| Odpowiedź | Znaczenie | Tekst PL | Tekst EN |
|-----------|-----------|----------|----------|
| `!150#` | wartość 50-400 mg/dl, bez zer wiodących | 150 | 150 |
| `!Low#` | czujnik zgłasza wartość poniżej 50 | ZA NISKO | TOO LOW |
| `!High#` | czujnik zgłasza wartość powyżej 400 | ZA WYSOKO | TOO HIGH |
| `!NoServer#` | proxy nie może połączyć się z CareLink | BRAK SIECI | NO NETWORK |
| `!NotRecived#` | brak łączności telefon-pompa albo dane starsze niż 15 min | POMPA DALEKO | PUMP FAR |
| `!NoGoodData#` | jest łączność, ale nie ma ważnej wartości | ZŁE DANE | BAD DATA |
| `!Other#` | inny stan, np. aktualizacja lub wygasłe logowanie | INNE | OTHER |

Pisownia `NotRecived` jest celowa. Obie strony używają jej dokładnie w tej postaci.

### 2.2 `!Dx#`: odpowiedź dla wyświetlacza

Sama wartość nie wystarcza: Wemos musi odróżnić nowy odczyt od powtórzonego (np. dwa razy 150) i odzyskać wykres po restarcie.

```
!D;<status>;<seq>;<wiek_s>;<v1>,<v2>,...,<v8>#
!D;OK;1798146000;95;150,148,145,-,139,130,126,120#
```

- `status`: `OK`, `Low`, `High`, `NoServer`, `NotRecived`, `NoGoodData`, `Other`.
- `seq`: identyfikator ostatniego pomiaru = czas pomiaru w sekundach UTC (epoch). Dzięki temu restart proxy go nie zmienia. `0`, gdy nie było żadnego. Klient sprawdza, czy `seq` jest **inny**, a nie czy większy.
- `wiek_s`: wiek ostatniego pomiaru w sekundach. `-1`, gdy nie było żadnego.
- `v1..v8`: osiem pól co 5 minut, od najnowszego. `v1` to ostatni pomiar, `vk` to pomiar najbliższy chwili `t1 - (k-1)*5 min` z tolerancją 2,5 min. Wartości: 50-400, `L`, `H` albo `-` (brak).
- Przy statusie błędu pola `seq`, `wiek_s` i `v1..v8` nadal opisują ostatnie znane pomiary.

Wemos używa tylko `!Dx#`. `!Rx#` zostaje do testów i innych klientów.

## 3. Część 1: proxy (Linux, Python 3)

### 3.1 Pobieranie danych

- Użyj `carelink_client2.py` z https://github.com/ondrej1024/carelink-python-client jako biblioteki, w ustalonym commicie. Nie pisz logowania od nowa.
- Konto Care Partner jest osobne i używane **tylko** przez ten system.
- `carelink_carepartner_api_login.py` otwiera Firefoksa i wymaga ręcznego rozwiązania captchy. Uruchamia go człowiek na komputerze z ekranem, potem kopiuje plik przez `scp` do `/srv/cukier/dane/logindata.json` (prawa 600, właściciel: użytkownik usługi). Opisz to krok po kroku dla Windows.
- Biblioteka sama odświeża i **nadpisuje** ten plik, więc usługa musi mieć prawo zapisu. Zrób kopię zapasową przy każdej podmianie przez człowieka.
- Pytaj CareLink ok. 5 min po czasie `lastConduitUpdateServerDateTime`. Gdy nie ma nowych danych, co 60-120 s. Nigdy częściej niż raz na 60 s.
- Błąd sieci: ponawiaj co 60 s. Odrzucone logowanie: ponawiaj z rosnącym odstępem do 30 min i pokaż na stronie "Wymagane ponowne logowanie".

### 3.2 Ustalanie statusu

Sprawdzaj w tej kolejności, pierwszy pasujący warunek wygrywa:

1. Odrzucone logowanie -> `Other`
2. Brak połączenia z CareLink przez ponad 10 min -> `NoServer` (krótsza przerwa: podawaj ostatni pomiar)
3. `conduitInRange` lub `conduitMedicalDeviceInRange` = false -> `NotRecived`
4. Telefon nie wysłał danych od ponad 15 min -> `NotRecived` (strona WWW podaje dokładną przyczynę)
5. `systemStatusMessage` = `UPDATING` lub podobny -> `Other`
6. Wartość poniżej / powyżej zakresu czujnika -> `Low` / `High`
7. `sg` = 0, rozgrzewanie, brak sygnału czujnika, kalibracja, wymiana -> `NoGoodData`
8. Pomiar starszy niż 15 min -> `NotRecived`
9. Wartość 50-400 -> `OK`; 1-49 -> `Low`; ponad 400 -> `High`
10. Wszystko inne -> `Other`, z wpisem do logu

**Do sprawdzenia na prawdziwych danych:** jak CareLink oznacza wartość poniżej i powyżej zakresu (punkt 6) i czy `sg` = 0 nie bywa wysyłane przy bardzo niskim cukrze. Zapisz zanonimizowane odpowiedzi jako dane testowe. Do tego czasu nie zakładaj, że `sg` = 0 jest bezpieczne: na stronie pokaż surowy `sensorState`.

Czas pomiaru jest zapisany w czasie lokalnym pompy. W buforze i API używaj UTC i obsłuż zmianę czasu letniego oraz źle ustawiony zegar pompy.

### 3.3 Pomiary w pamięci RAM

- Bufor 500 ostatnich pomiarów w pamięci procesu (ok. 42 godziny). Bez bazy danych i bez zapisu odczytów na dysk. Na dysku są tylko `config.toml` i `logindata.json`.
- Klucz: czas pomiaru UTC, bez duplikatów, posortowane.
- Po starcie wypełnij bufor historią z ostatnich 24 h, którą zwraca CareLink (`sgs`, do ok. 288 punktów). Tak samo uzupełniaj luki po przerwie. Pozycje bez ważnej wartości pomijaj.
- Po restarcie wykres ma więc do 24 h i dorasta do 500 punktów. To zachowanie zamierzone.

### 3.4 Strona WWW, port 2000

- Duża aktualna wartość, status słowny, trend, wiek pomiaru, godzina ostatniego pomiaru.
- Wykres ostatnich 500 pomiarów, z osią czasu. Przerwy w danych to przerwy w linii.
- Odświeżanie danych co 30 s bez przeładowania strony. Stara wartość (powyżej 15 min) nie może wyglądać jak aktualna.
- Przełącznik PL/EN, domyślnie PL, zapamiętany w przeglądarce.
- Działa na telefonie i bez internetu: bez zewnętrznych bibliotek z CDN.
- `GET /zdrowie` do monitorowania.
- `GET /api/dane.json?n=500` dla Node-RED, od najstarszego pomiaru. Opcjonalnie `&od=<epoch>` zwraca tylko pomiary późniejsze niż podany czas:

```json
{"status":"OK","seq":1798146000,"wiek_s":95,"szczegoly":"",
 "pomiary":[{"t":1798145700,"czas":"2026-12-24T20:55:00Z","sg":148,"stan":"OK"},
            {"t":1798146000,"czas":"2026-12-24T21:00:00Z","sg":150,"stan":"OK"}]}
```

- `stan` to `OK`, `Low` lub `High`. Dla `Low` i `High` pole `sg` ma wartość `null`.
- Zapisem do PostgreSQL zajmuje się człowiek. W dokumentacji podaj tylko przykład: tabela z kluczem głównym na czasie pomiaru i `INSERT ... ON CONFLICT DO NOTHING`, aby Node-RED mógł bezpiecznie pobierać te same punkty wielokrotnie i sam uzupełniał przerwy do 42 h.
- Styl bursztynowego terminala plazmowego:

```css
body { background:#0d0600; color:#ff8400; font-family:'Courier New',Courier,monospace; margin:20px; text-shadow:0 0 5px #ff8400; }
hr { border:0; border-top:1px solid #ff8400; box-shadow:0 0 3px #ff8400; }
.ascii-art { font-size:8px; line-height:8px; white-space:pre; margin-bottom:20px; color:#ff5500; text-shadow:0 0 8px #ff5500; }
.system-panel { border:1px solid #ff8400; padding:15px; margin-bottom:20px; background:#1a0c00; box-shadow:inset 0 0 10px rgba(255,132,0,.2); }
.btn { padding:6px 12px; background:#331a00; color:#ff8400; border:1px solid #ff8400; cursor:pointer; font-family:inherit; font-weight:bold; text-shadow:inherit; }
.btn:hover { background:#ff8400; color:#0d0600; }
input[type="text"] { background:#1a0c00; border:1px solid #ff8400; color:#ff8400; padding:6px; font-family:inherit; text-shadow:inherit; }
```

Z pierwowzoru bierzemy tylko styl. Czat, sterowanie LED i napis ASCII z tamtej strony nie są częścią projektu. Zrób nowy napis ASCII "CUKIER".

### 3.5 Instalacja

- Usługa systemd `cukier.service`: autostart, restart po awarii, osobny użytkownik bez logowania.
- Wszystko w `/srv/cukier`: `app/`, `venv/`, `dane/`, `config.toml`. Plik jednostki systemd jest wyjątkiem.
- Porty 1999 i 2000 dostępne tylko z sieci lokalnej, bez przekierowania na routerze. Dane zdrowotne nie są chronione hasłem, więc napisz to w dokumentacji.
- Tryb `--symulacja` odtwarza scenariusze: wzrost, spadek, Low, High, każdy status błędu, powtórzona wartość, przerwa w danych.

## 4. Część 2: wyświetlacz (Wemos D1 mini, ESP8266, Arduino)

### 4.1 Elektronika

| Sygnał | Pin Wemos | GPIO |
|--------|-----------|------|
| DIN | D7 | 13 |
| CLK | D5 | 14 |
| CS | D2 | 4 |
| Buzer | D1 | 5 |
| Przycisk wyciszenia (do masy, `INPUT_PULLUP`) | D6 | 12 |

- 4 moduły MAX7219 8x8 (typ FC-16) połączone szeregowo. Typ modułu jako stała w kodzie.
- Buzer **pasywny**, sterowany tranzystorem NPN. Aktywny nie zmienia częstotliwości.
- Przycisk wyciszania jest częścią zestawu. Powinien być duży i łatwy do wyczucia palcami. Odłączony przycisk nie może zakłócać pracy układu.
- Sprzętowe SPI przejmuje D6 jako MISO, więc ustaw `pinMode(D6, INPUT_PULLUP)` **po** inicjalizacji matrycy i sprawdź działanie przycisku na płytce.
- Zasilanie matrycy 5 V z zasilacza min. 2 A, wspólna masa, kondensator ok. 470 uF. Matrycy nie zasilaj z pinu 3V3.
- Wemos ma logikę 3,3 V. W dokumentacji uwzględnij konwerter 74HCT125 na wypadek zakłóceń obrazu.

### 4.2 Sieć

- Brak zapisanej sieci -> tryb AP: sieć `Cukier-XXXX` z hasłem (stała w kodzie, do zmiany), strona konfiguracji pod `192.168.4.1`, port 80, automatyczne otwieranie strony po połączeniu.
- Zapisana sieć niedostępna przez 3 min -> uruchom AP i jednocześnie próbuj łączyć się dalej. Po połączeniu wyłącz AP.
- Po połączeniu przewiń raz adres IP na matrycy. Dodaj adres `http://cukier.local`.
- Wi-Fi lub proxy niedostępne -> Wemos **sam** pokazuje BRAK SIECI. Na stronie podaje, które z nich zawiodło.
- Sieć i strona nie mogą blokować animacji ani buzera. Bez `delay()` w pętli głównej.

### 4.3 Strona ustawień

Ta sama strona w trybie AP i w normalnej pracy. Każdy opis jednocześnie po polsku i angielsku. Zapis dopiero przyciskiem "Zapisz / Save". Serwer sprawdza zakresy po swojej stronie. Hasło Wi-Fi nigdy nie jest wyświetlane.

| Ustawienie | Zakres | Domyślnie |
|------------|--------|-----------|
| Nazwa i hasło Wi-Fi | tekst | puste |
| a) Jasność | 0-15, podgląd na żywo | 4 |
| b) Odpytywanie proxy | 1-15 min | 5 |
| c) Adres IP proxy | poprawny IPv4, port stały 1999 | puste |
| d) Wysokość cyfr | 5 / 6 / 7 punktów | 7 |
| e) Moduł 4 | wykres / strzałka | strzałka |
| Skala wykresu | pełna 50-400 / własna | pełna |
| Skala własna: od, do | 50-400, różnica min. 40 | 80, 200 |
| f) Próg niski | puste albo 50-120 | **puste** = brak alarmu niskiego |
| f) Próg wysoki | puste albo 160-380 | **puste** = brak alarmu wysokiego |
| Powtarzanie alarmu | wyłączone / włączone | wyłączone |
| Odstęp powtórzeń (suwak) | 30-120 s | 60 s |
| Buzer | przyciski "Test" i "Wycisz 30 min" | |
| g) Język matrycy | PL / EN | PL |

Przy pustych progach strona pokazuje wyraźnie: "Buzer nieaktywny / Buzzer inactive". Oba progi działają niezależnie.

Konfiguracja w LittleFS, z numerem wersji i wartościami domyślnymi, gdy plik jest uszkodzony. Odczytów glukozy nie zapisuj do flash. Po restarcie historia przychodzi z `!Dx#`.

### 4.4 Podział matrycy 32x8

Moduły 1-3 (kolumny 0-23): pasek czasu w wierszu 0, cyfry w wierszach 1-7. Moduł 4 (kolumny 24-31): wykres albo strzałka.

**Cyfry**
- Własne czcionki o wysokości 5, 6 i 7 punktów, do 7 punktów szerokości, kreska możliwie gruba. Trzy cyfry muszą zmieścić się w 24 kolumnach.
- 5 i 6 punktów: pusty wiersz między paskiem a cyframi. 7 punktów: brak miejsca na odstęp.
- `Low` i `High`: przewijany tekst ZA NISKO / ZA WYSOKO w wierszach 1-7 modułów 1-3. Pasek czasu i moduł 4 działają normalnie, bo to ważny odczyt.

**Pasek czasu**
- Pusty w chwili odebrania nowego `seq`. Zapala się równomiernie od lewej do 24 punktów w czasie P = większa z wartości: 5 min i ustawienie b).
- Po P + 90 s bez nowego `seq` cały pasek miga (500 ms / 500 ms) do czasu nowego odczytu.
- Gdy odpytanie nie przyniosło nowego `seq` albo status to błąd, ponawiaj co 30 s zamiast czekać pełny okres. Opóźniony pomiar: zapytaj najpóźniej minutę przed uznaniem go za stary.

**Stary odczyt**
- Wemos dolicza czas lokalnie do `wiek_s`. Gdy wiek przekroczy b) + 10 min, ale nie mniej niż 15 min, liczba znika i pojawia się komunikat.

**Komunikaty błędów** (`NoServer`, `NotRecived`, `NoGoodData`, `Other`)
- Przewijane na modułach 1-3 zamiast cyfr i paska. Moduł 4 jest wtedy wygaszony, bo stary trend wprowadza w błąd.
- Litera "Ł" w czcionce (ZŁE DANE).

**Moduł 4, wykres**
- 8 słupków, od lewej `v8` ... `v1`. Nowy pomiar przesuwa wykres o jedną kolumnę w lewo i pojawia się z prawej.
- Skala od MIN do MAX: pełna 50-400 albo własna. Wysokość: `v <= MIN` -> 1, `v >= MAX` -> 8, w pozostałych przypadkach `1 + (v - MIN) * 8 / (MAX - MIN + 1)` (dzielenie całkowite).
- `L` = 1, `H` = 8, `-` = pusta kolumna.
- Jeden punkt to ok. 44 mg/dl w skali pełnej i ok. 15 mg/dl w skali 80-200. Strona ustawień pokazuje tę wartość dla wybranego zakresu.
- Kontrola dla skali 80-200: 80 -> 1, 100 -> 2, 130 -> 4, 200 -> 8.

**Moduł 4, strzałka**
- Różnica `v1 - v2` (pomiary co 5 min). `L` licz jako 50, `H` jako 400. Gdy `v1` lub `v2` to `-`, moduł jest pusty.

| Różnica w mg/dl | Strzałka |
|-----------------|----------|
| 0 do 2 | pozioma w prawo |
| 3 do 9 | łagodnie w górę (ok. 30°) |
| 10 do 24 | stromo w górę (ok. 60°) |
| 25 i więcej | pionowo w górę |
| wartości ujemne | symetrycznie w dół |

Siedem gotowych bitmap 8x8, wyraźnie różnych. Przykłady kontrolne: 50->100 pionowo w górę, 100->105 łagodnie w górę, 100->100 poziomo, 100->75 pionowo w dół.

### 4.5 Buzer

- **Pusty próg = brak alarmu danego typu**, także przy `Low` i `High`. Fabrycznie buzer milczy.
- Alarm niski: `v1` i `v2` **poniżej** progu niskiego. Alarm wysoki: `v1` i `v2` **powyżej** progu wysokiego. Liczą się dwa różne pomiary, nie dwa odpytania. `L` jest poniżej, a `H` powyżej każdego progu.
- `Low` przy wpisanym progu niskim uruchamia alarm od razu (P3).
- Alarm niski: trzy tony 2800, 2200, 1600 Hz. Alarm wysoki: 1600, 2200, 2800 Hz. Każdy ton 300 ms, początki tonów co 800 ms, potem cisza.
- Warunek alarmu sprawdzaj tylko przy nowym `seq` i przy statusie `OK`, `Low` lub `High`. Pomiar starszy niż 15 min nie uruchamia alarmu.
- Powtarzanie wyłączone: jedna seria na zdarzenie. Kolejna dopiero, gdy pomiar wróci do zakresu o co najmniej 5 mg/dl i znów go przekroczy.
- Powtarzanie włączone: seria co ustawione 30-120 s, licząc od początku poprzedniej. Kończy się, gdy:
  - ostatni pomiar wrócił do zakresu,
  - dane są starsze niż 15 min lub status to błąd,
  - człowiek wyciszył alarm albo usunął próg.
- Wyciszenie: przycisk D6 lub strona, 30 min. Kończy się wcześniej przy alarmie drugiego typu. Nie jest zapisywane do flash.
- Po restarcie z trwającym przekroczeniem alarm uruchamia się od nowa.

## 5. Część 3: dokumentacja i repozytorium

```
README.md  README.en.md  LICENSE  .gitignore  config.example.toml
proxy/      kod, testy, install.sh, cukier.service
wyswietlacz/ szkic Arduino, testy logiki
docs/       protokol, schemat polaczen, instalacja, rozwiazywanie problemow (PL i EN)
```

- README PL i EN o tej samej treści: opis, schemat, lista części, instalacja od zera, ponowne logowanie, ograniczenia.
- Licencja: kod własny na **BSD** (3 punkty). `carelink-python-client` jest na **AGPL-3.0**, więc proxy razem z tą biblioteką podlega AGPL-3.0. Podaj autora i link.
- Zaznacz, że projekt jest nieoficjalny i niezwiązany z Medtronic, a zmiany po stronie CareLink mogą go zepsuć.
- Zrzuty ekranu tylko z trybu symulacji. Przed publikacją przeszukaj **całą historię git** pod kątem sekretów.

## 6. Etapy i odbiór

| Etap | Zakres | Gotowe, gdy |
|------|--------|-------------|
| 1 | Protokół, symulator, serwer 1999 | testy każdego statusu z 2.1 i ramki `!Dx#`, śmieciowe dane nie zawieszają serwera |
| 2 | Bufor RAM, strona 2000, API | 500 punktów na wykresie, brak duplikatów, odtworzenie 24 h po restarcie, `od=` działa, PL/EN, widok na telefonie |
| 3 | Wyświetlacz | kompilacja `arduino-cli` dla `esp8266:esp8266:d1_mini` bez błędów, testy logiki na PC: strzałka, słupki w obu skalach, pasek, alarmy i powtarzanie |
| 4 | Instalacja na serwerze | usługa wstaje po restarcie, działa w symulacji, istniejące usługi nienaruszone |
| 5 | Prawdziwe konto | człowiek dostarcza `logindata.json`; wartości zgodne z aplikacją przez 24 h, token odświeżony, punkt 3.2 sprawdzony |
| 6 | Dokumentacja | nowa osoba instaluje system tylko według README; brak sekretów w historii git |

Przypadki, które muszą mieć test: puste progi (buzer milczy we wszystkich scenariuszach, także `Low`), wpisany tylko jeden próg, powtarzanie i jego zakończenie, wyciszenie, dwa pomiary o tej samej wartości, brak jednego pomiaru, `Low` po wartości 60, restart Wemosa, restart proxy, zanik Wi-Fi, zanik proxy, zmiana czasu, przepełnienie `millis()`.
