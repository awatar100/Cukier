# Cukier

[Wersja polska](README.md)

Shows glucose readings from a Medtronic pump on a large LED display and on a web page. It was made for a person with low vision. "Cukier" is Polish for "sugar".

> **View only.** It does not replace the pump alarms and must not be used for insulin dosing.

This is an unofficial project, not affiliated with Medtronic. A change on the CareLink side can break it at any time.

```
pump -> phone (MiniMed Mobile) -> CareLink cloud -> proxy (Linux) -> TCP 1999 -> Wemos D1 mini + 4x MAX7219
                                                                  -> HTTP 2000 -> browser, Node-RED
```

![Web page in simulation mode](docs/strona-symulacja.jpg)

## Contents

| Folder | What it holds |
|---|---|
| `proxy/` | Python service: gets data from CareLink and serves it on ports 1999 and 2000 |
| `wyswietlacz/` | program for the Wemos D1 mini and tests of its logic |
| `docs/` | [installation](docs/instalacja.en.md), [wiring](docs/schemat-polaczen.en.md), [protocol and API](docs/protokol.en.md), [troubleshooting](docs/rozwiazywanie-problemow.en.md) |
| `3D/` | enclosure: STL files for printing and the SpaceClaim design |

## Parts

| Part | Notes |
|---|---|
| Wemos D1 mini (ESP8266) | |
| 4 MAX7219 8x8 modules in one row | FC-16 type |
| 5 V power supply, 2 A or more | powers the matrix and the Wemos |
| 470 uF capacitor, 10 V or more | at the matrix power input |
| **Passive** buzzer, NPN transistor (e.g. BC547), 1 kΩ and 10 kΩ resistors, 1N4148 diode | an active buzzer cannot change its tone |
| Large push button | easy to find by touch |
| Optional 74HCT125 | if the picture flickers or breaks up |

You also need a Linux computer that is always on (systemd, Python 3.10 or newer).

## Installation from scratch

[docs/instalacja.en.md](docs/instalacja.en.md) describes each step in detail.

1. Install the proxy on the server. It starts in simulation mode, without a CareLink account.
2. Wire the parts as shown in the [diagram](docs/schemat-polaczen.en.md) and upload the program to the Wemos.
3. Connect a phone to the `Cukier-XXXX` network, then enter your Wi-Fi and the proxy IP address.
4. Once the simulation works, log in to CareLink and switch the proxy to real data.
5. For 24 hours, compare the values with the phone app.

## Logging in again

When the page shows "New login required", repeat [step 4 of the installation](docs/instalacja.en.md#4-carelink-account). This happens after the server has been off for a long time, or when someone logged in to the same account elsewhere. That is why the Care Partner account must be separate and used only by this system.

## Limitations

- Readings are a few minutes behind the pump.
- With no limits entered, the buzzer stays silent, even for TOO LOW. The buzzer is only an extra.
- CareLink does not officially document how it marks values outside the sensor range. Until this is checked on real data, treat BAD DATA as **an unknown level, not a safe one**. The web page shows the raw sensor state.
- During several TOO LOW readings in a row, the arrow on the matrix is horizontal. This means the trend is unknown, not that the level is steady.
- Readings are kept in RAM only. After a proxy restart the chart holds up to 24 hours and grows to 500 points.
- Health data is not protected by a password. Ports 1999 and 2000 and the display's page must be reachable **only from the local network**. Do not forward them on the router.

## Tests

```
cd proxy
python3 -m unittest discover -s testy -t .
cd ../wyswietlacz && mkdir -p build
g++ -std=c++17 -Wall -Wextra -o build/test_logika testy/test_logika.cpp && build/test_logika
```

## License and credits

- Project code: Pawel Romanowski, [spec-electronic.pl](https://spec-electronic.pl), [BSD 3-Clause license](LICENSE).
- The `proxy/vendor` directory contains the [carelink-python-client](https://github.com/ondrej1024/carelink-python-client) library by Ondrej Wisniewski, licensed under [AGPL-3.0](proxy/vendor/LICENSE.carelink-python-client).
- The proxy uses that library, so the proxy distributed together with it is covered as a whole by AGPL-3.0. The display firmware does not use it.
