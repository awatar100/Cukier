# Zlecenie: infografika projektu „Cukier” (PL i EN)

Ten plik jest kompletnym zleceniem dla modelu AI, który tworzy grafikę. Przekaż go w całości.

## 1. Zadanie

Przygotuj **dwie osobne infografiki** o identycznym układzie: jedną po polsku, drugą po angielsku. Nie mieszaj języków na jednej grafice.

- **Odbiorca:** osoba bez wiedzy technicznej, np. rodzina osoby z cukrzycą.
- **Cel:** w 30 sekund ma zrozumieć, co robi system, którędy płyną dane, co jest **niezbędne**, a co **opcjonalne**.
- **Format:** pion, proporcje A3, najlepiej SVG albo PDF. Jeśli to niemożliwe, PNG o szerokości co najmniej 3000 px.
- **Teksty:** użyj dokładnie tekstów z rozdziału 4 (PL) i 5 (EN). Zachowaj polskie znaki. Nie dodawaj własnych faktów, liczb ani funkcji.

## 2. O co chodzi w projekcie (kontekst, nie umieszczaj na grafice)

Osoba słabowidząca nosi pompę insulinową Medtronic z czujnikiem glukozy. Pompa przesyła odczyty do telefonu, a telefon do chmury CareLink. Mały domowy serwer z Linuksem pobiera je stamtąd i podaje w sieci domowej. Duży wyświetlacz LED pokazuje poziom cukru dużymi cyframi, strzałkę trendu albo mały wykres. Te same dane widać na stronie WWW w telefonie lub komputerze w domu.

Projekt jest nieoficjalny i niezwiązany z firmą Medtronic. **Służy tylko do podglądu.**

### Droga danych

```mermaid
flowchart TD
  A[Pompa z czujnikiem] --> B[Telefon z aplikacją]
  B -->|internet| C[Chmura CareLink]
  C -->|internet| D[Serwer Linux w domu]
  D -->|domowe Wi-Fi| E[Wyświetlacz LED]
  D -->|sieć domowa| F[Strona WWW]
  D -.->|opcja| G[Node-RED]
  G -.-> H[Baza PostgreSQL]
  H -.-> I[Wykresy Grafana]
  E -.->|opcja| J[Buzer]
  K[Przycisk wyciszenia] -.->|opcja| E
```

Linia ciągła = działanie podstawowe. Linia przerywana = opcja.

### Co jest niezbędne, a co nie

| Element | Rola | Status |
|---|---|---|
| Pompa Medtronic z czujnikiem glukozy | mierzy cukier | niezbędne |
| Telefon z aplikacją MiniMed Mobile | wysyła odczyty do internetu | niezbędne |
| Osobne konto CareLink „Care Partner” | daje serwerowi prawo do podglądu | niezbędne |
| Internet i domowa sieć Wi-Fi | przesyła dane | niezbędne |
| Komputer z Linuksem, włączony cały czas | pobiera i udostępnia odczyty | niezbędne |
| Wyświetlacz LED: Wemos D1 mini, 4 moduły MAX7219, zasilacz 5 V | pokazuje duże cyfry | sposób podglądu nr 1 |
| Strona WWW | wbudowana w serwer, nie wymaga dodatkowych części | sposób podglądu nr 2 |
| Buzer | dodatkowy dźwięk po przekroczeniu ustawionego progu | opcja |
| Duży przycisk | wycisza buzer na 30 minut | opcja, ma sens tylko z buzerem |
| Kolejne wyświetlacze | podgląd w innych pokojach | opcja |
| Node-RED, PostgreSQL, Grafana | długa historia i dodatkowe wykresy | opcja |

Potrzebny jest co najmniej jeden sposób podglądu. Strona działa bez wyświetlacza, a wyświetlacz bez otwartej strony, ale **oba potrzebują serwera**.

## 3. Układ i styl

Układ od góry do dołu:

1. **Tytuł i podtytuł**, a obok duży rysunek wyświetlacza: cyfry `120` i strzałka w prawo.
2. **Droga danych:** pięć ponumerowanych kroków z ikonami, połączonych wyraźnymi strzałkami. Krok 5 pokazuje obok siebie wyświetlacz i stronę WWW.
3. **Dwie kolumny:** po lewej „Niezbędne”, po prawej „Opcjonalne”. To najważniejsza część grafiki. Między sekcją kroków a kolumnami umieść wąski pas „Wybierz sposób podglądu”.
4. **Co zobaczysz na ekranie:** cztery małe przykłady wyświetlacza.
5. **Ostrzeżenie:** pas na całą szerokość, dobrze widoczny.

Zasady:

- Ciemne, ciepłe tło `#0d0600`, panele `#1a0c00`, główny kolor bursztynowy `#ff8400`, zwykły tekst jasny `#ffe6cc`.
- **Niezbędne:** pełna ramka i znak ✓. **Opcjonalne:** ramka przerywana i znak +. Różnica musi być czytelna także na wydruku czarno-białym, nie tylko dzięki kolorowi.
- Duży, prosty krój bezszeryfowy, wysoki kontrast, dużo wolnego miejsca. Najmniejszy tekst musi być czytelny na wydruku A3 z odległości 1 metra.
- Proste, płaskie ikony w jednym stylu. Jedna ikona na element.
- Wyświetlacz narysuj jako jeden poziomy pasek z czterech kwadratowych modułów 8x8 punktów: trzy moduły na cyfry, czwarty na strzałkę lub wykres. Świecące punkty mogą być bursztynowe lub czerwone.

Nie umieszczaj: logo i znaków firmowych, zdjęć prawdziwych osób, imion, adresów IP, haseł, numerów portów, nazw pinów ani kodu. Nie sugeruj, że to wyrób medyczny, że system steruje pompą lub że zastępuje alarmy. Nie oznaczaj żadnej wartości cukru jako dobrej lub bezpiecznej.

## 4. Teksty na grafikę: POLSKI

**Tytuł:** CUKIER

**Podtytuł:** Poziom glukozy z pompy na dużym, czytelnym ekranie w domu

**Sekcja: Jak to działa**

1. **Pompa z czujnikiem** – mierzy poziom glukozy
2. **Telefon** – aplikacja wysyła odczyt do internetu
3. **Chmura CareLink** – przechowuje odczyty
4. **Domowy serwer** – pobiera odczyty i podaje je w domu
5. **Ekran** – pokazuje wynik na wyświetlaczu LED i stronie WWW

Dopisek: Odczyt jest opóźniony o kilka minut.

**Pas: Wybierz sposób podglądu (jeden lub oba)**

- **Wyświetlacz LED** – duże cyfry widoczne z daleka
- **Strona WWW** – w telefonie lub komputerze w domu, z wykresem

**Kolumna: ✓ Niezbędne**

- **Pompa Medtronic z czujnikiem**
- **Telefon z aplikacją MiniMed Mobile**
- **Osobne konto opiekuna CareLink**
- **Internet i domowe Wi-Fi**
- **Komputer z Linuksem** – włączony cały czas

**Kolumna: + Opcjonalne**

- **Buzer** – dodatkowy dźwięk, gdy cukier przekroczy ustawiony próg
- **Duży przycisk** – wycisza buzer na 30 minut
- **Więcej wyświetlaczy** – np. w sypialni i w kuchni
- **Node-RED i baza danych** – zapisują długą historię
- **Grafana** – dodatkowe wykresy z historii

**Sekcja: Co zobaczysz na ekranie**

| Rysunek na wyświetlaczu | Podpis |
|---|---|
| `120` i strzałka → | Aktualny odczyt i kierunek zmian |
| `120` i mały wykres słupkowy | Zamiast strzałki może być wykres |
| `ZA NISKO` | Odczyt poniżej 50 mg/dl |
| `BRAK SIECI` | Brak połączenia, nie ma aktualnych danych |

**Ostrzeżenie:** To tylko podgląd. Nie zastępuje alarmów pompy i nie służy do dawkowania insuliny.

**Stopka:** Projekt nieoficjalny, niezwiązany z firmą Medtronic. Otwarty kod, licencja BSD (biblioteka CareLink: AGPL-3.0).

## 5. Teksty na grafikę: ENGLISH

Na wersji angielskiej nazwa projektu pozostaje bez tłumaczenia.

**Title:** CUKIER

**Subtitle:** Glucose readings from the pump on a large, easy-to-read screen at home

**Section: How it works**

1. **Pump with sensor** – measures the glucose level
2. **Phone** – the app sends the reading to the internet
3. **CareLink cloud** – stores the readings
4. **Home server** – fetches the readings and shares them at home
5. **Screen** – shows the result on the LED display and the web page

Note: Readings are delayed by a few minutes.

**Band: Choose how to view it (one or both)**

- **LED display** – large digits you can see from a distance
- **Web page** – on a phone or computer at home, with a chart

**Column: ✓ Required**

- **Medtronic pump with a sensor**
- **Phone with the MiniMed Mobile app**
- **Separate CareLink care partner account**
- **Internet and home Wi-Fi**
- **Linux computer** – switched on all the time

**Column: + Optional**

- **Buzzer** – an extra sound when glucose crosses a limit you set
- **Large button** – mutes the buzzer for 30 minutes
- **More displays** – for example in the bedroom and the kitchen
- **Node-RED and a database** – keep a long history
- **Grafana** – extra charts from the history

**Section: What you will see on the screen**

| Drawing on the display | Caption |
|---|---|
| `120` and an arrow → | Current reading and direction of change |
| `120` and a small bar chart | A chart can replace the arrow |
| `TOO LOW` | Reading below 50 mg/dl |
| `NO NETWORK` | No connection, no current data |

**Warning:** View only. It does not replace the pump alarms and must not be used for insulin dosing.

**Footer:** Unofficial project, not affiliated with Medtronic. Open source, BSD licence (CareLink library: AGPL-3.0).

## 6. Sprawdź przed oddaniem

- [ ] Są dwie grafiki, PL i EN, o tym samym układzie.
- [ ] Serwer Linux jest wśród elementów niezbędnych.
- [ ] Buzer, przycisk, Node-RED, baza danych i Grafana są wśród opcjonalnych.
- [ ] Różnicę między niezbędnym a opcjonalnym widać bez koloru.
- [ ] Strzałki prowadzą od pompy do ekranu, nigdy z powrotem do pompy.
- [ ] Ostrzeżenie jest duże i nieskrócone.
- [ ] Teksty zgadzają się co do litery, a polskie znaki są poprawne.
- [ ] Nie ma logo, adresów, haseł ani danych osobowych.
