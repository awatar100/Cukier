# Troubleshooting

[Polski](rozwiazywanie-problemow.md)

Proxy log: `journalctl -u cukier -n 50`. Status: `http://SERVER-ADDRESS:2000/zdrowie`.

| Symptom | What to do |
|---|---|
| Matrix: NO NETWORK | Open the display's page: it says whether Wi-Fi, the proxy, or the proxy's connection to CareLink failed. |
| Wi-Fi works, proxy does not answer | Check `systemctl status cukier`, the IP address in the settings and the server firewall (port 1999). Has the server's address changed? |
| The page answers with code 403 | The client address is not in the networks listed under `dozwolone` in `config.toml`. |
| PUMP FAR | The phone is too far from the pump, has no internet, or the MiniMed Mobile app is not running. The proxy page gives the reason. |
| BAD DATA | The sensor is warming up, needs calibration or replacement. **Check the pump**: this does not mean the level is safe. |
| OTHER | An update or start-up is in progress, or the login has expired. |
| New login required | Repeat [step 4 of the installation](instalacja.en.md#4-carelink-account). |
| The time bar blinks | There has been no new reading for over 6.5 min (longer with less frequent polling). |
| The buzzer is silent | Enter a limit. Two readings in a row beyond the limit are needed (one for TOO LOW). Check that the buzzer is not muted and that it is passive. |
| Mirrored picture | Change `TYP_MODULU` in `stale.h`. |
| Flicker, random dots | Check the 5 V supply, common ground and capacitor; shorten the wires; use a 74HCT125. |
| `cukier.local` does not work | Not every phone supports it. Use the IP address. |
| Home Wi-Fi has changed | After 3 min without a network `Cukier-XXXX` appears. Enter the new details. |
| Times on the chart are shifted | Check the pump clock and the server clock (`timedatectl`). |
