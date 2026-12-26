// Cukier: wyswietlacz glukozy (Wemos D1 mini, ESP8266, 4x MAX7219).
// To tylko podglad. Nie zastepuje alarmow pompy i nie sluzy do dawkowania insuliny.
// Made by Pawel Romanowski, https://spec-electronic.pl. Licencja BSD (plik LICENSE).
#include <DNSServer.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <LittleFS.h>
#include <Ticker.h>
#include "klient.h"
#include "logika.h"
#include "matryca.h"
#include "stale.h"
#include "strona.h"

static const char PLIK[] = "/ustawienia.txt";
static const char PLIK_NOWY[] = "/ustawienia.nowe";

Rdzen rdzen;
Matryca matryca;
Przycisk przycisk;
KlientProxy klient;
ESP8266WebServer www(80);
DNSServer dns;
Ticker zegar;

bool ap = false, bylPolaczony = false, mdns = false, plikiOk = false;
uint32_t bezWifiOd = 0, ostatniaProba = 0;
int podglad = -1;                 // jasnosc na zywo przed zapisem
uint32_t podgladOd = 0;

// ---------------------------------------------------------------- animacja, buzer, przycisk
// Wywolywane z zegara SDK, wiec dziala takze wtedy, gdy strona WWW lub pliki czekaja.
void tyk() {
  static int ton = 0;
  uint32_t t = millis();
  if (przycisk.tik(digitalRead(PIN_PRZYCISK) == LOW, t)) rdzen.alarm.wycisz(t);
  rdzen.tik(t);
  int f = rdzen.alarm.ton();
  if (f != ton) {
    ton = f;
    if (f) tone(PIN_BUZER, f, 400);   // limit 400 ms, gdyby program utknal
    else { noTone(PIN_BUZER); digitalWrite(PIN_BUZER, LOW); }
  }
  if (podglad >= 0 && t - podgladOd > 60000) podglad = -1;
  matryca.jasnosc(podglad >= 0 ? podglad : rdzen.u.jasnosc);
  Obraz o;
  rdzen.rysuj(o);
  matryca.pokaz(o, t);
}

// ---------------------------------------------------------------- ustawienia w LittleFS
void wczytajUstawienia() {
  File f = LittleFS.open(PLIK, "r");
  if (!f) return;
  static char b[512];
  size_t n = f.readBytes(b, sizeof b - 1);
  b[n] = 0;
  f.close();
  Ustawienia u;
  if (!wczytajTekst(u, b)) Serial.println(F("Plik ustawien uszkodzony, wartosci domyslne"));
  rdzen.u = u;
  memset(b, 0, sizeof b);
}

bool zapiszUstawienia(const Ustawienia& u) {
  static char b[512];
  size_t n = zapiszTekst(u, b, sizeof b);
  if (!plikiOk || !n) return false;
  File f = LittleFS.open(PLIK_NOWY, "w");
  if (!f) return false;
  bool ok = f.write((const uint8_t*)b, n) == n;
  f.close();
  memset(b, 0, sizeof b);
  return ok && LittleFS.rename(PLIK_NOWY, PLIK);
}

// ---------------------------------------------------------------- Wi-Fi
void polaczWifi() {
  ostatniaProba = millis();
  WiFi.begin(rdzen.u.ssid, rdzen.u.haslo[0] ? rdzen.u.haslo : nullptr);
}

void uruchomAp() {
  char nazwa[16];
  snprintf(nazwa, sizeof nazwa, "Cukier-%04X", (unsigned)(ESP.getChipId() & 0xFFFF));
  WiFi.setAutoReconnect(false);       // ciagle szukanie sieci zrywaloby polaczenie z AP
  WiFi.mode(rdzen.u.ssid[0] ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(nazwa, HASLO_AP);
  dns.start(53, "*", WiFi.softAPIP());
  ap = true;
  Serial.printf("AP: %s\n", nazwa);
}

void wylaczAp() {
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  ap = false;
}

void obslugaWifi(uint32_t t) {
  bool jest = WiFi.status() == WL_CONNECTED;
  if (jest) {
    bezWifiOd = t;
    if (!bylPolaczony) {
      if (ap) wylaczAp();
      if (!mdns) { mdns = MDNS.begin("cukier"); if (mdns) MDNS.addService("http", "tcp", 80); }   // Zmiana Cukier na np CUKIER1 itd  - wiele wyświetlaczy w 1 sieci LAN
      else MDNS.notifyAPChange();
      rdzen.przewinRaz(WiFi.localIP().toString().c_str());
      rdzen.pytajZaraz(t);
    }
  } else {
    if (bylPolaczony) bezWifiOd = t;
    if (!rdzen.u.ssid[0] || t - bezWifiOd > 10000) { if (!rdzen.siecZla()) rdzen.brakSieci(); }
    if (!ap && (!rdzen.u.ssid[0] || t - bezWifiOd > 180000)) uruchomAp();
    // Przy podlaczonym telefonie probuj rzadziej, zeby dalo sie wypelnic strone.
    if (ap && rdzen.u.ssid[0] && t - ostatniaProba > (WiFi.softAPgetStationNum() ? 180000u : 60000u)) polaczWifi();
  }
  bylPolaczony = jest;
}

// ---------------------------------------------------------------- proxy
void obslugaProxy(uint32_t t) {
  switch (klient.stan(t)) {
    case KlientProxy::GOTOWE: {
      Ramka r;
      if (parsujRamke(klient.odpowiedz(), r)) rdzen.odebrano(r, t);
      else rdzen.nieudane(t);
      klient.zwolnij();
      break;
    }
    case KlientProxy::BLAD:
      klient.zwolnij();
      rdzen.nieudane(t);
      break;
    case KlientProxy::WOLNY:
      if (!bylPolaczony) break;
      if (!rdzen.u.maIp()) { if (!rdzen.siecZla()) rdzen.brakSieci(); break; }
      if (rdzen.czasPytac()) { rdzen.pytanieWyslane(t); klient.start(rdzen.u.ip, PORT_PROXY, t); }
      break;
    case KlientProxy::TRWA:
      break;
  }
}

// ---------------------------------------------------------------- strona
const char* lacze() {
  if (!rdzen.u.ssid[0]) return "brak_ssid";
  if (WiFi.status() != WL_CONNECTED) return "wifi";
  if (!rdzen.u.maIp()) return "brak_ip";
  if (rdzen.siecZla()) return "proxy";
  return rdzen.ekran() == E_CZEKAM ? "czekam" : "ok";
}

void dodajTekst(String& s, const char* t) {
  for (; *t; t++) { if (*t == '"' || *t == '\\') s += '\\'; if ((uint8_t)*t >= 0x20) s += *t; }
}

void json(int kod, const String& s) {
  www.sendHeader(F("Cache-Control"), F("no-store"));
  www.send(kod, F("application/json; charset=utf-8"), s);
}

void stronaDane() {
  const Ustawienia& u = rdzen.u;
  String s;
  s.reserve(600);
  s = F("{\"ssid\":\"");
  dodajTekst(s, u.ssid);
  char b[420], ip[16] = "", pn[6] = "", pw[6] = "";
  if (u.maIp()) snprintf(ip, sizeof ip, "%u.%u.%u.%u", u.ip[0], u.ip[1], u.ip[2], u.ip[3]);
  if (u.prog_niski) snprintf(pn, sizeof pn, "%u", u.prog_niski);
  if (u.prog_wysoki) snprintf(pw, sizeof pw, "%u", u.prog_wysoki);
  snprintf(b, sizeof b,
    "\",\"jest_haslo\":%s,\"ip\":\"%s\",\"okres_min\":%u,\"jasnosc\":%u,\"wys_cyfr\":%u,\"jezyk\":%u,\"modul4\":%u,"
    "\"skala_wlasna\":%u,\"skala_od\":%u,\"skala_do\":%u,\"prog_niski\":\"%s\",\"prog_wysoki\":\"%s\","
    "\"powtarzanie\":%u,\"odstep_s\":%u,\"lacze\":\"%s\",\"status\":\"%s\",\"cisza\":%d}",
    u.haslo[0] ? "true" : "false", ip, u.okres_min, u.jasnosc, u.wys_cyfr, u.jezyk, u.modul4, u.skala_wlasna,
    u.skala_od, u.skala_do, pn, pw, u.powtarzanie, u.odstep_s, lacze(), NAZWY_STATUSU[rdzen.ramka().status],
    rdzen.alarm.minutCiszy());
  s += b;
  json(200, s);
}

// Obca strona otwarta w przegladarce nie moze zmieniac ustawien.
bool obcyFormularz() {
  if (!www.hasHeader("Origin")) return false;
  if (www.header("Origin") == "http://" + www.hostHeader()) return false;
  json(403, F("{\"ok\":false,\"pole\":\"Origin\"}"));
  return true;
}

void stronaZapisz() {
  if (obcyFormularz()) return;
  Ustawienia n = rdzen.u;
  auto blad = [](const String& pole) { json(400, "{\"ok\":false,\"pole\":\"" + pole + "\"}"); };
  static const char* const POLA[] = {"ssid", "ip", "okres_min", "jasnosc", "wys_cyfr", "jezyk", "modul4", "skala_wlasna",
                                     "skala_od", "skala_do", "prog_niski", "prog_wysoki", "powtarzanie", "odstep_s"};
  for (const char* p : POLA) {
    if (!www.hasArg(p)) continue;
    if (!ustawPole(n, p, www.arg(p).c_str())) return blad(p);
  }
  if (!skalaPoprawna(n)) return blad("skala_do");
  bool innaSiec = strcmp(n.ssid, rdzen.u.ssid) != 0;
  // Puste haslo: ta sama siec = bez zmian, nowa siec = siec otwarta.
  if (www.arg("haslo").length() || innaSiec)
    if (!ustawPole(n, "haslo", www.arg("haslo").c_str())) return blad("haslo");
  bool wifi = innaSiec || strcmp(n.haslo, rdzen.u.haslo) != 0;
  if (!zapiszUstawienia(n)) return blad("LittleFS");
  podglad = -1;
  rdzen.zmien(n, millis());
  json(200, wifi ? F("{\"ok\":true,\"wifi\":true}") : F("{\"ok\":true,\"wifi\":false}"));
  if (wifi) {
    www.client().flush();
    bylPolaczony = false;
    bezWifiOd = millis();
    if (!n.ssid[0]) { WiFi.disconnect(); return; }
    WiFi.mode(ap ? WIFI_AP_STA : WIFI_STA);
    polaczWifi();
  }
}

void uruchomStrone() {
  www.collectHeaders("Origin");
  www.on("/", HTTP_GET, []() { www.send_P(200, PSTR("text/html; charset=utf-8"), STRONA); });
  www.on("/dane", HTTP_GET, stronaDane);
  www.on("/zapisz", HTTP_POST, stronaZapisz);
  www.on("/jasnosc", HTTP_POST, []() {
    long j;
    if (obcyFormularz()) return;
    if (!liczba(www.arg("v").c_str(), 0, 15, j)) return json(400, F("{\"ok\":false}"));
    podgladOd = millis();
    podglad = j;
    json(200, F("{\"ok\":true}"));
  });
  www.on("/test", HTTP_POST, []() { if (obcyFormularz()) return; rdzen.alarm.test(millis()); json(200, F("{\"ok\":true}")); });
  www.on("/wycisz", HTTP_POST, []() { if (obcyFormularz()) return; rdzen.alarm.wycisz(millis()); json(200, F("{\"ok\":true}")); });
  www.onNotFound([]() {
    if (ap && www.client().localIP() == WiFi.softAPIP()) {     // telefon sam otworzy strone konfiguracji
      www.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
      www.send(302, F("text/plain"), "");
    } else {
      www.send(404, F("text/plain"), F("404"));
    }
  });
  www.begin();
}

// ----------------------------------------------------------------
void setup() {
  pinMode(PIN_BUZER, OUTPUT);
  digitalWrite(PIN_BUZER, LOW);
  Serial.begin(115200);
  plikiOk = LittleFS.begin();
  if (plikiOk) wczytajUstawienia();
  matryca.start();
  pinMode(PIN_PRZYCISK, INPUT_PULLUP);      // po SPI.begin(), ktore zajmuje D6 jako MISO
  rdzen.start(millis());
  zegar.attach_ms(20, tyk);

  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.hostname("cukier");
  bezWifiOd = millis();
  if (rdzen.u.ssid[0]) polaczWifi();
  uruchomStrone();
}

void loop() {
  uint32_t t = millis();
  obslugaWifi(t);
  obslugaProxy(t);
  www.handleClient();
  if (ap) dns.processNextRequest();
  if (mdns) MDNS.update();
}
