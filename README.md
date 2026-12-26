# Cukier

[English version](README.en.md)

Pokazuje poziom glukozy z pompy Medtronic na dużym wyświetlaczu LED i na stronie WWW. Powstał dla osoby słabowidzącej.

> **To tylko podgląd.** Nie zastępuje alarmów pompy i nie służy do dawkowania insuliny.

Projekt jest nieoficjalny i niezwiązany z firmą Medtronic. Zmiana po stronie CareLink może go w każdej chwili zepsuć.

```
pompa -> telefon (MiniMed Mobile) -> chmura CareLink -> proxy (Linux) -> TCP 1999 -> Wemos D1 mini + 4x MAX7219
                                                                      -> HTTP 2000 -> przeglądarka, Node-RED
```

![Strona WWW w trybie symulacji](docs/strona-symulacja.jpg)

## Co jest w środku

| Katalog | Zawartość |
|---|---|
| `proxy/` | usługa w Pythonie: pobiera dane z CareLink, podaje je na portach 1999 i 2000 |
| `wyswietlacz/` | program dla Wemos D1 mini i testy jego logiki |
| `docs/` | [instalacja](docs/instalacja.md), [połączenia](docs/schemat-polaczen.md), [protokół i API](docs/protokol.md), [rozwiązywanie problemów](docs/rozwiazywanie-problemow.md) |
| `3D/` | obudowa: pliki STL do druku i projekt SpaceClaim |

## Lista części

| Część | Uwagi |
|---|---|
| Wemos D1 mini (ESP8266) | |
| 4 moduły MAX7219 8x8 w jednym rzędzie | typ FC-16 |
| Zasilacz 5 V, min. 2 A | zasila matrycę i Wemosa |
| Kondensator 470 uF, min. 10 V | przy zasilaniu matrycy |
| Buzer **pasywny**, tranzystor NPN (np. BC547), rezystory 1 kΩ i 10 kΩ, dioda 1N4148 | aktywny buzer nie zmienia tonu |
| Duży przycisk zwierny | łatwy do wyczucia palcami |
| Opcjonalnie 74HCT125 | gdy obraz migocze lub się psuje |

Potrzebny jest też komputer z Linuksem, który działa cały czas (systemd, Python 3.10 lub nowszy).

## Instalacja od zera

Każdy krok opisuje szczegółowo [docs/instalacja.md](docs/instalacja.md).

1. Zainstaluj proxy na serwerze. Uruchomi się w trybie symulacji, bez konta CareLink.
2. Połącz elementy według [schematu](docs/schemat-polaczen.md) i wgraj program do Wemosa.
3. Połącz telefon z siecią `Cukier-XXXX`, wpisz Wi-Fi i adres IP proxy.
4. Gdy symulacja działa, zaloguj się do CareLink i przełącz proxy na prawdziwe dane.
5. Przez 24 godziny porównuj wartości z aplikacją w telefonie.

## Ponowne logowanie

Gdy strona pokazuje „Wymagane ponowne logowanie”, powtórz [krok 4 instalacji](docs/instalacja.md#4-konto-carelink). Zdarza się to po dłuższej przerwie w pracy serwera albo gdy ktoś zalogował się na to samo konto gdzie indziej. Dlatego konto Care Partner musi być osobne, tylko dla tego systemu.

## Ograniczenia

- Odczyt jest opóźniony o kilka minut względem pompy.
- Bez wpisanych progów buzer milczy, także przy odczycie ZA NISKO. Buzer jest tylko dodatkiem.
- CareLink nie opisuje oficjalnie, jak oznacza wartości poza zakresem czujnika. Do czasu sprawdzenia na prawdziwych danych traktuj ZŁE DANE jako **nieznany poziom, a nie bezpieczny**. Strona pokazuje surowy stan czujnika.
- Przy kilku kolejnych odczytach ZA NISKO strzałka na matrycy jest pozioma. Oznacza to brak wiedzy o trendzie, a nie stabilny poziom.
- Pomiary są tylko w pamięci RAM. Po restarcie proxy wykres ma do 24 godzin i dorasta do 500 punktów.
- Dane zdrowotne nie są chronione hasłem. Porty 1999 i 2000 oraz strona wyświetlacza mogą być dostępne **tylko w sieci lokalnej**. Nie przekierowuj ich na routerze.

## Testy

```
cd proxy
python3 -m unittest discover -s testy -t .
cd ../wyswietlacz && mkdir -p build
g++ -std=c++17 -Wall -Wextra -o build/test_logika testy/test_logika.cpp && build/test_logika
```

## Licencja i autorzy

- Kod projektu: Pawel Romanowski, [spec-electronic.pl](https://spec-electronic.pl), licencja [BSD (3 punkty)](LICENSE).
- Katalog `proxy/vendor` zawiera bibliotekę [carelink-python-client](https://github.com/ondrej1024/carelink-python-client), której autorem jest Ondrej Wisniewski. Ma ona licencję [AGPL-3.0](proxy/vendor/LICENSE.carelink-python-client).
- Proxy korzysta z tej biblioteki, więc proxy rozpowszechniane razem z nią podlega jako całość AGPL-3.0. Program wyświetlacza jej nie używa.
