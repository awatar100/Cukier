# Wiring

[Polski](schemat-polaczen.md)

Connect the parts with the power off.

```
 5 V supply +  ------+--------------+------------------+-----------+
                     |              |                  |           |
                  Wemos 5V     470 uF (+)          matrix VCC   buzzer (+)
 5 V supply GND -----+--------------+------------------+----- common ground
                  Wemos G      470 uF (-)          matrix GND

 Wemos D7  ---------------------- matrix DIN (input, right-hand side)
 Wemos D5  ---------------------- matrix CLK
 Wemos D2  ---------------------- matrix CS

 Wemos D1  ---[ 1 kohm ]---+----- NPN base       NPN collector --- buzzer (-)
                           |                     NPN emitter ----- GND
                       [ 10 kohm ]
                           |                     1N4148 diode across the buzzer,
                          GND                    stripe (cathode) on the +5 V side

 Wemos D6  -------[ button ]--------- GND
```

| Signal | Wemos pin | GPIO |
|---|---|---|
| DIN | D7 | 13 |
| CLK | D5 | 14 |
| CS | D2 | 4 |
| Buzzer | D1 | 5 |
| Mute button | D6 | 12 |

- **Do not power the matrix from the 3V3 pin.** The Wemos 5V pin fed from a computer's USB port is also not enough at full brightness.
- The supply, Wemos, matrix and buzzer must share one ground.
- Put the 470 uF capacitor as close to the matrix as possible. Mind its polarity.
- While programming over USB, disconnect the 5 V supply from the Wemos 5V pin.
- The button needs no resistor. Without the button everything works normally.
- The buzzer must be passive.

## Display glitches

The Wemos uses 3.3 V logic, while a MAX7219 powered from 5 V officially needs about 3.5 V. With short wires (up to 15 cm) this usually works. If the picture breaks up, put a **74HCT125** (the letters HCT matter) between the Wemos and the matrix: 5 V supply, inputs from D7, D5 and D2, outputs to DIN, CLK and CS, and the /OE inputs of the gates in use to ground.
