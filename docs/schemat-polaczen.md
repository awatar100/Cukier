# Schemat połączeń

[English](schemat-polaczen.en.md)

Łącz przy odłączonym zasilaniu.

```
 Zasilacz 5 V +  ----+--------------+------------------+-----------+
                     |              |                  |           |
                  Wemos 5V     470 uF (+)         matryca VCC   buzer (+)
 Zasilacz GND  ------+--------------+------------------+----- wspolna masa
                  Wemos G      470 uF (-)         matryca GND

 Wemos D7  ---------------------- DIN  matrycy (wejscie, prawa strona)
 Wemos D5  ---------------------- CLK  matrycy
 Wemos D2  ---------------------- CS   matrycy

 Wemos D1  ---[ 1 kohm ]---+----- baza NPN       kolektor NPN --- buzer (-)
                           |                     emiter NPN ----- GND
                       [ 10 kohm ]
                           |                     dioda 1N4148 rownolegle do buzera,
                          GND                    pasek (katoda) po stronie +5 V

 Wemos D6  -------[ przycisk ]------- GND
```

| Sygnał | Pin Wemos | GPIO |
|---|---|---|
| DIN | D7 | 13 |
| CLK | D5 | 14 |
| CS | D2 | 4 |
| Buzer | D1 | 5 |
| Przycisk wyciszenia | D6 | 12 |

- **Matrycy nie zasilaj z pinu 3V3.** Pin 5V Wemosa podłączony do komputera przez USB też nie wystarczy przy pełnej jasności.
- Masa zasilacza, Wemosa, matrycy i buzera musi być wspólna.
- Kondensator 470 uF umieść jak najbliżej matrycy. Zwróć uwagę na biegunowość.
- Podczas programowania przez USB odłącz zasilacz 5 V od pinu 5V Wemosa.
- Przycisk nie potrzebuje rezystora. Bez przycisku układ działa normalnie.
- Buzer musi być pasywny.

## Zakłócenia obrazu

Wemos ma logikę 3,3 V, a MAX7219 zasilany z 5 V oficjalnie wymaga ok. 3,5 V. Zwykle działa to przy krótkich przewodach (do 15 cm). Jeśli obraz się psuje, włącz między Wemosa a matrycę układ **74HCT125** (litery HCT są ważne): zasilanie 5 V, wejścia z D7, D5 i D2, wyjścia do DIN, CLK i CS, a wejścia /OE używanych bramek do masy.
