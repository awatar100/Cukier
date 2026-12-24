# Protokół i API

[English](protokol.en.md)

## TCP, port 1999

Tekst ASCII. Ramka: `!` treść `#` CR (0x0D). Serwer pomija LF i bajty przed `!`. Polecenie ma najwyżej 32 bajty razem z `!`, `#` i CR. Złe lub nieznane polecenie: `!Err#`. Połączenie bez poprawnej ramki przez 30 s jest zamykane. Zapytanie klienta nigdy nie wywołuje zapytania do CareLink.

### `!Rx#`

| Odpowiedź | Znaczenie |
|---|---|
| `!150#` | wartość 50-400 mg/dl |
| `!Low#` / `!High#` | poniżej 50 / powyżej 400 |
| `!NoServer#` | brak połączenia proxy z CareLink |
| `!NotRecived#` | brak łączności telefon-pompa albo dane starsze niż 15 min (pisownia celowa) |
| `!NoGoodData#` | jest łączność, nie ma ważnej wartości |
| `!Other#` | inny stan, np. aktualizacja, wygasłe logowanie, uruchamianie |

### `!Dx#`

```
!D;<status>;<seq>;<wiek_s>;<v1>,...,<v8>#
!D;OK;1798146000;95;150,148,145,-,139,130,126,120#
```

- `status`: `OK` lub nazwa z tabeli powyżej.
- `seq`: czas ostatniego pomiaru, sekundy UTC; `0` = brak. Nowy odczyt to **inny** `seq`, niekoniecznie większy.
- `wiek_s`: wiek pomiaru w sekundach; `-1` = brak.
- `v1..v8`: co 5 minut od najnowszego: 50-400, `L`, `H` albo `-`.
- Przy błędzie pola nadal opisują ostatnie znane pomiary.

## HTTP, port 2000

| Adres | Zawartość |
|---|---|
| `/` | strona WWW |
| `/api/dane.json?n=500&od=<epoch>` | pomiary od najstarszego; `od` zwraca tylko późniejsze niż podany czas |
| `/zdrowie` | do monitorowania: kod 200 albo 503, gdy brak łączności z CareLink lub trzeba się zalogować |

```json
{"status":"OK","seq":1798146000,"wiek_s":95,"szczegoly":"",
 "pomiary":[{"t":1798146000,"czas":"2026-12-24T21:00:00Z","sg":150,"stan":"OK"}]}
```

`stan` to `OK`, `Low` lub `High`. Dla `Low` i `High` pole `sg` ma wartość `null`. Zły parametr daje kod 400.

## Jak proxy ustala czas pomiaru

CareLink podaje czas według zegara pompy, bez strefy. Proxy porównuje zegar pompy z czasem serwera CareLink i sam wylicza różnicę, więc radzi sobie ze zmianą czasu letniego i źle ustawionym zegarem. Punkty bliższe niż 2,5 min są traktowane jako ten sam pomiar.

Ograniczenie: gdy proxy zostanie uruchomione ponownie w ciągu 24 godzin po przestawieniu zegara pompy **do przodu**, punkty sprzed zmiany mogą być przesunięte o godzinę. Bieżący odczyt jest poprawny.
