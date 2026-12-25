# Installation

[Polski](instalacja.md)

`cukier-serwer` stands for the SSH alias of your server. Type the Windows commands in PowerShell.

## 1. Proxy on the server

**SSH key.** It replaces the password when you log in to the server. Create it on your computer:

```powershell
ssh-keygen -t ed25519 -C cukier -f "$env:USERPROFILE\.ssh\cukier"
```

**SSH alias.** Add this to `C:\Users\YOUR-NAME\.ssh\config` (create the file if it does not exist):

```
Host cukier-serwer
    HostName SERVER-ADDRESS
    User USER
    IdentityFile ~/.ssh/cukier
```

**Adding the key to the server.** You enter the server password once:

```powershell
Get-Content "$env:USERPROFILE\.ssh\cukier.pub" | ssh cukier-serwer "mkdir -p ~/.ssh && chmod 700 ~/.ssh && cat >> ~/.ssh/authorized_keys && chmod 600 ~/.ssh/authorized_keys"
```

`ssh cukier-serwer` should now log in without asking for the server password.

**Copying.** In the project folder:

```powershell
ssh cukier-serwer "mkdir -p cukier"
scp -r proxy config.example.toml cukier-serwer:cukier/
```

**Installing.** First a check that changes nothing, then the installation:

```powershell
ssh -t cukier-serwer "sudo bash cukier/proxy/install.sh --sprawdz"
ssh -t cukier-serwer "sudo bash cukier/proxy/install.sh"
```

The script creates the user `cukier` without login, the folder `/srv/cukier` and the service `cukier.service`. It does not change PostgreSQL, Node-RED, Grafana or the firewall. The same command updates an existing installation; `config.toml` and the token are kept.

**Checking.** Open `http://SERVER-ADDRESS:2000`. The page shows SIMULATION. Restart the server and check that the page comes back by itself.

**Firewall.** If the page works on the server but not from another computer, a firewall blocks the ports. For `ufw` and a 192.168.1.x network:

```
sudo ufw allow from 192.168.1.0/24 to any port 1999,2000 proto tcp
```

**Access.** The program accepts connections only from the networks listed in `config.toml` under `dozwolone` ("allowed"). Do not forward ports 1999 and 2000 on the router: health data is not protected by a password.

## 2. Display

1. Wire the parts as shown in the [diagram](schemat-polaczen.en.md).
2. In the Arduino IDE preferences add the board manager address `https://arduino.esp8266.com/stable/package_esp8266com_index.json` and install the **esp8266** package, version 3.1.2. No extra libraries are needed.
3. Create the file `wyswietlacz/cukier/lokalne.h` with your own password for the setup network (8-63 characters):

   ```cpp
   #define HASLO_AP "put-your-own-password-here"
   ```

4. Open `wyswietlacz/cukier/cukier.ino`, choose the board **LOLIN(WEMOS) D1 R2 & mini** and upload.
5. If the picture is mirrored or rotated, change `TYP_MODULU` in `stale.h`.

## 3. Display settings

1. Connect a phone to the `Cukier-XXXX` network. The page should open by itself; if not, go to `http://192.168.4.1`.
2. Enter the Wi-Fi name and password (2.4 GHz only) and the proxy IP address. Press **Save**.
3. Once connected, the matrix scrolls the IP address once. The page works at that address and at `http://cukier.local`.
4. Give the proxy server a fixed IP address on your router.
5. The buzzer stays silent until you enter a limit. Enter the limits, press **Buzzer test** and try the mute button.

The display's page has no password either: anyone on the local network can change the settings.

## 4. CareLink account

You need a separate **Care Partner** account, used only by this system and linked to the patient's account in the CareLink Connect app. Two-factor login (MFA) is not supported.

**Link the patient** before you run the login script. The script does not ask for a patient: CareLink returns the list of followed people and the program takes the first one, so the account should follow only one person.

1. In the CareLink Connect app, log in to the Care Partner account and send a request using the patient's CareLink username. Both accounts must be registered in the same country.
2. The patient accepts the request within 24 hours in the MiniMed Mobile app (Sync to CareLink, Manage Care Partners) or on the CareLink Personal website.
3. Check that CareLink Connect shows the readings, then log out of the app. **Once you have logged in with the script, do not log in to this account anywhere else.** It ends the server session, and the error only appears after about 3 hours.

A person must log in on a computer with a screen, because there is a captcha to solve. You need Firefox, Git and Python 3.11.

1. Get the login script into a folder that is **not** synchronised to a cloud:

   ```powershell
   git clone https://github.com/ondrej1024/carelink-python-client C:\carelink-login
   ```

   ```powershell
   cd C:\carelink-login
   ```

   ```powershell
   git checkout a627bd955932c06b3619a58332830b8ffdafddc7
   ```

2. Install the dependencies:

   ```powershell
   py -3.11 -m venv venv
   ```

   ```powershell
   .\venv\Scripts\python -m pip install -r requirements.txt
   ```

3. Log in in the Firefox window. For a US account add `--us`:

   ```powershell
   .\venv\Scripts\python carelink_carepartner_api_login.py
   ```

   This creates `logindata.json`. It works like a password: do not send it to anyone. If the script says that the file already exists, delete the old one and repeat.

4. Copy the file to the server and install it. The script sets permissions to 600, sets the owner and backs up the previous file in `dane/kopie`:

   ```powershell
   scp logindata.json cukier-serwer:logindata.json
   ```

   ```powershell
   ssh -t cukier-serwer "sudo bash cukier/proxy/install.sh --logindata logindata.json && rm logindata.json"
   ```

5. Delete the file from your computer. A copy used elsewhere would end the server's session:

   ```powershell
   Remove-Item logindata.json
   ```

6. First time only: in `/srv/cukier/config.toml` change `tryb = "symulacja"` to `tryb = "carelink"` and run `sudo systemctl restart cukier`.

## 5. Checking with real data

1. For 24 hours, compare the values with the app. The token refreshes itself; the modification date of `/srv/cukier/dane/logindata.json` should move forward.
2. Check how CareLink marks readings outside the range. The log records state names without glucose values: `journalctl -u cukier | grep sensorState`.
3. Most important: whether a very low glucose gives a state name with `BELOW`, or only `sg` = 0. In the second case the system shows BAD DATA instead of TOO LOW, and `proxy/cukier/analiza.py` must be corrected.
4. `sudo bash cukier/proxy/install.sh --zrzut zrzut.json` saves an anonymised response for tests. Ordinary values are replaced with 120, dates are shifted and personal fields are removed. Still, look through the file before sharing it.

## 6. Saving to PostgreSQL with Node-RED

A person sets this up. Example table:

```sql
CREATE TABLE glukoza (
    czas timestamptz PRIMARY KEY,
    sg   smallint,
    stan text NOT NULL
);
```

Every 5 minutes Node-RED gets `http://SERVER-ADDRESS:2000/api/dane.json?n=500` and for each item in `pomiary` runs:

```sql
INSERT INTO glukoza (czas, sg, stan) VALUES ($1, $2, $3) ON CONFLICT DO NOTHING;
```

Parameters: `czas`, `sg`, `stan`. The same points can safely be fetched many times. Gaps of up to about 42 hours fill themselves in, provided the proxy was running; after a restart the proxy holds 24 hours of data.

## Uninstalling

```
sudo systemctl disable --now cukier
sudo rm /etc/systemd/system/cukier.service && sudo systemctl daemon-reload
sudo rm -r /srv/cukier
sudo userdel cukier
```
