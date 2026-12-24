# Rozwiązywanie problemów

[English](rozwiazywanie-problemow.en.md)

Dziennik proxy: `journalctl -u cukier -n 50`. Stan: `http://ADRES-SERWERA:2000/zdrowie`.

| Objaw | Co zrobić |
|---|---|
| Matryca: BRAK SIECI | Otwórz stronę wyświetlacza: podaje, czy zawiodło Wi-Fi, proxy, czy połączenie proxy z CareLink. |
| Wi-Fi działa, proxy nie odpowiada | Sprawdź `systemctl status cukier`, adres IP w ustawieniach i zaporę serwera (port 1999). Czy adres serwera się nie zmienił? |
| Strona odpowiada kodem 403 | Adres klienta nie należy do sieci z listy `dozwolone` w `config.toml`. |
| POMPA DALEKO | Telefon jest za daleko od pompy, nie ma internetu albo aplikacja MiniMed Mobile nie działa. Strona proxy podaje przyczynę. |
| ZŁE DANE | Czujnik się rozgrzewa, wymaga kalibracji lub wymiany. **Sprawdź pompę**: to nie znaczy, że poziom jest bezpieczny. |
| INNE | Trwa aktualizacja, uruchamianie albo wygasło logowanie. |
| Wymagane ponowne logowanie | Powtórz [krok 4 instalacji](instalacja.md#4-konto-carelink). |
| Pasek czasu miga | Od ponad 6,5 min (dłużej przy rzadszym odpytywaniu) nie ma nowego odczytu. |
| Buzer milczy | Wpisz próg. Potrzebne są dwa kolejne pomiary poza progiem (przy ZA NISKO jeden). Sprawdź, czy buzer nie jest wyciszony i czy jest pasywny. |
| Obraz odwrócony | Zmień `TYP_MODULU` w `stale.h`. |
| Obraz migocze, przypadkowe punkty | Sprawdź zasilanie 5 V, wspólną masę i kondensator; skróć przewody; użyj 74HCT125. |
| Nie działa `cukier.local` | Nie każdy telefon to obsługuje. Użyj adresu IP. |
| Zmiana Wi-Fi w domu | Po 3 min bez sieci pojawi się `Cukier-XXXX`. Wpisz nowe dane. |
| Czasy na wykresie przesunięte | Sprawdź zegar pompy i serwera (`timedatectl`). |
