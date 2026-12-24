# Protocol and API

[Polski](protokol.md)

## TCP, port 1999

ASCII text. Frame: `!` content `#` CR (0x0D). The server skips LF and any bytes before `!`. A command is at most 32 bytes including `!`, `#` and CR. A bad or unknown command gives `!Err#`. A connection with no valid frame for 30 s is closed. A client request never triggers a request to CareLink.

### `!Rx#`

| Reply | Meaning |
|---|---|
| `!150#` | value 50-400 mg/dl |
| `!Low#` / `!High#` | below 50 / above 400 |
| `!NoServer#` | the proxy cannot reach CareLink |
| `!NotRecived#` | no phone-pump connection, or data older than 15 min (the spelling is intentional) |
| `!NoGoodData#` | connected, but there is no valid value |
| `!Other#` | another state, e.g. update, expired login, starting up |

### `!Dx#`

```
!D;<status>;<seq>;<age_s>;<v1>,...,<v8>#
!D;OK;1798146000;95;150,148,145,-,139,130,126,120#
```

- `status`: `OK` or a name from the table above.
- `seq`: time of the last reading, UTC seconds; `0` = none. A new reading has a **different** `seq`, not necessarily a larger one.
- `age_s`: age of the reading in seconds; `-1` = none.
- `v1..v8`: every 5 minutes, newest first: 50-400, `L`, `H` or `-`.
- During an error the fields still describe the last known readings.

## HTTP, port 2000

| Address | Content |
|---|---|
| `/` | web page |
| `/api/dane.json?n=500&od=<epoch>` | readings, oldest first; `od` returns only those later than the given time |
| `/zdrowie` | for monitoring: code 200, or 503 when CareLink is unreachable or a new login is needed |

```json
{"status":"OK","seq":1798146000,"wiek_s":95,"szczegoly":"",
 "pomiary":[{"t":1798146000,"czas":"2026-12-24T21:00:00Z","sg":150,"stan":"OK"}]}
```

`wiek_s` is the age in seconds, `szczegoly` details in Polish, `pomiary` readings, `czas` time, `stan` state: `OK`, `Low` or `High`. For `Low` and `High`, `sg` is `null`. A bad parameter gives code 400.

## How the proxy works out the reading time

CareLink gives the time by the pump's clock, without a time zone. The proxy compares the pump clock with the CareLink server time and works out the difference, so it copes with daylight saving changes and a wrongly set clock. Points closer than 2.5 min are treated as the same reading.

Limitation: if the proxy is restarted within 24 hours after the pump clock was moved **forward**, points from before the change may be shifted by an hour. The current reading is correct.
