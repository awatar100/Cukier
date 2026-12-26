// Logika wyswietlacza bez zaleznosci od Arduino, testowana na PC (testy/test_logika.cpp).
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "czcionki.h"

// ---------------------------------------------------------------- czas
// Licznik, ktory nie cofa sie po przepelnieniu millis() (co 49,7 dnia).
struct Stoper {
  uint32_t ost = 0, ms = 0, s = 0;
  void start(uint32_t teraz, uint32_t odSekund = 0) { ost = teraz; ms = 0; s = odSekund; }
  void tik(uint32_t teraz) {
    uint32_t d = teraz - ost;
    ost = teraz;
    ms += d % 1000;
    uint32_t dod = d / 1000 + ms / 1000;
    ms %= 1000;
    s = (s > 1000000000u - dod) ? 1000000000u : s + dod;
  }
};

// ---------------------------------------------------------------- ustawienia
enum { WERSJA_USTAWIEN = 1 };
enum { M4_WYKRES = 0, M4_STRZALKA = 1 };
enum { PL = 0, EN = 1 };

struct Ustawienia {
  char ssid[33] = "";
  char haslo[65] = "";
  uint8_t jasnosc = 4;
  uint8_t okres_min = 5;
  uint8_t ip[4] = {0, 0, 0, 0};
  uint8_t wys_cyfr = 7;
  uint8_t modul4 = M4_STRZALKA;
  bool skala_wlasna = false;
  uint16_t skala_od = 80, skala_do = 200;
  uint16_t prog_niski = 0, prog_wysoki = 0;   // 0 = brak progu, brak alarmu
  bool powtarzanie = false;
  uint8_t odstep_s = 60;
  uint8_t jezyk = PL;

  bool maIp() const { return ip[0] != 0; }
  int skalaMin() const { return skala_wlasna ? skala_od : 50; }
  int skalaMax() const { return skala_wlasna ? skala_do : 400; }
};

static inline bool liczba(const char* t, long od, long ddo, long& w) {
  if (!*t || strlen(t) > 5) return false;
  for (const char* p = t; *p; p++) if (*p < '0' || *p > '9') return false;
  w = atol(t);
  return w >= od && w <= ddo;
}

static inline bool parsujIp(const char* t, uint8_t ip[4]) {
  uint8_t w[4];
  for (int i = 0; i < 4; i++) {
    int n = 0, x = 0;
    while (*t >= '0' && *t <= '9' && n < 3) { x = x * 10 + (*t++ - '0'); n++; }
    if (!n || x > 255 || *t != (i < 3 ? '.' : '\0')) return false;
    t++;
    w[i] = (uint8_t)x;
  }
  if (w[0] == 0 || w[0] == 127 || w[0] >= 224) return false;
  memcpy(ip, w, 4);
  return true;
}

// Ustawia jedno pole z tekstu i sprawdza zakres. Zwraca false przy zlej nazwie lub wartosci.
static inline bool ustawPole(Ustawienia& u, const char* nazwa, const char* w) {
  auto jest = [&](const char* n) { return strcmp(nazwa, n) == 0; };
  long x = 0;
  if (jest("ssid") || jest("haslo")) {
    size_t n = strlen(w);
    for (const char* p = w; *p; p++) if ((uint8_t)*p < 0x20) return false;
    if (jest("ssid")) { if (n > 32) return false; strcpy(u.ssid, w); return true; }
    if (n > 64 || (n > 0 && n < 8)) return false;
    strcpy(u.haslo, w);
    return true;
  }
  if (jest("ip")) { if (!*w) { memset(u.ip, 0, 4); return true; } return parsujIp(w, u.ip); }
  if (jest("jasnosc")) { if (!liczba(w, 0, 15, x)) return false; u.jasnosc = x; return true; }
  if (jest("okres_min")) { if (!liczba(w, 1, 15, x)) return false; u.okres_min = x; return true; }
  if (jest("wys_cyfr")) { if (!liczba(w, 5, 7, x)) return false; u.wys_cyfr = x; return true; }
  if (jest("modul4")) { if (!liczba(w, 0, 1, x)) return false; u.modul4 = x; return true; }
  if (jest("skala_wlasna")) { if (!liczba(w, 0, 1, x)) return false; u.skala_wlasna = x; return true; }
  if (jest("skala_od")) { if (!liczba(w, 50, 400, x)) return false; u.skala_od = x; return true; }
  if (jest("skala_do")) { if (!liczba(w, 50, 400, x)) return false; u.skala_do = x; return true; }
  if (jest("prog_niski")) { if (!*w) { u.prog_niski = 0; return true; } if (!liczba(w, 50, 120, x)) return false; u.prog_niski = x; return true; }
  if (jest("prog_wysoki")) { if (!*w) { u.prog_wysoki = 0; return true; } if (!liczba(w, 160, 380, x)) return false; u.prog_wysoki = x; return true; }
  if (jest("powtarzanie")) { if (!liczba(w, 0, 1, x)) return false; u.powtarzanie = x; return true; }
  if (jest("odstep_s")) { if (!liczba(w, 30, 120, x)) return false; u.odstep_s = x; return true; }
  if (jest("jezyk")) { if (!liczba(w, 0, 1, x)) return false; u.jezyk = x; return true; }
  return false;
}

static inline bool skalaPoprawna(const Ustawienia& u) { return u.skala_do >= u.skala_od + 40; }

static inline uint32_t suma(const char* t, size_t n) {   // FNV-1a
  uint32_t h = 2166136261u;
  while (n--) h = (h ^ (uint8_t)*t++) * 16777619u;
  return h;
}

// Plik: wiersze nazwa=wartosc, na koncu suma kontrolna. Zwraca dlugosc albo 0.
static inline size_t zapiszTekst(const Ustawienia& u, char* b, size_t rozmiar) {
  char ip[16] = "", pn[6] = "", pw[6] = "";
  if (u.maIp()) snprintf(ip, sizeof ip, "%u.%u.%u.%u", u.ip[0], u.ip[1], u.ip[2], u.ip[3]);
  if (u.prog_niski) snprintf(pn, sizeof pn, "%u", u.prog_niski);
  if (u.prog_wysoki) snprintf(pw, sizeof pw, "%u", u.prog_wysoki);
  int n = snprintf(b, rozmiar,
    "wersja=%d\nssid=%s\nhaslo=%s\njasnosc=%u\nokres_min=%u\nip=%s\nwys_cyfr=%u\nmodul4=%u\nskala_wlasna=%u\n"
    "skala_od=%u\nskala_do=%u\nprog_niski=%s\nprog_wysoki=%s\npowtarzanie=%u\nodstep_s=%u\njezyk=%u\n",
    WERSJA_USTAWIEN, u.ssid, u.haslo, u.jasnosc, u.okres_min, ip, u.wys_cyfr, u.modul4, u.skala_wlasna,
    u.skala_od, u.skala_do, pn, pw, u.powtarzanie, u.odstep_s, u.jezyk);
  if (n < 0 || (size_t)n + 20 > rozmiar) return 0;
  n += snprintf(b + n, rozmiar - n, "suma=%08lx\n", (unsigned long)suma(b, n));
  return n;
}

// Zmienia bufor. Zly plik -> false i wartosci domyslne.
static inline bool wczytajTekst(Ustawienia& u, char* b) {
  u = Ustawienia();
  char* s = strstr(b, "\nsuma=");
  if (!s) return false;
  s++;
  if (strtoul(s + 5, nullptr, 16) != suma(b, s - b)) return false;
  *s = 0;
  Ustawienia n;
  bool wersja = false;
  for (char* w = b; *w;) {
    char* k = strchr(w, '\n');
    if (!k) return false;
    *k = 0;
    char* r = strchr(w, '=');
    if (!r) return false;
    *r = 0;
    if (!strcmp(w, "wersja")) wersja = atoi(r + 1) == WERSJA_USTAWIEN;
    else if (!ustawPole(n, w, r + 1)) return false;
    w = k + 1;
  }
  if (!wersja || !skalaPoprawna(n)) return false;
  u = n;
  return true;
}

// ---------------------------------------------------------------- protokol !Dx#
enum Status : uint8_t { S_OK, S_LOW, S_HIGH, S_NOSERVER, S_NOTRECIVED, S_NOGOODDATA, S_OTHER };
static const char* const NAZWY_STATUSU[] = {"OK", "Low", "High", "NoServer", "NotRecived", "NoGoodData", "Other"};
static inline bool jestOdczyt(Status s) { return s <= S_HIGH; }

// L jest ponizej, a H powyzej kazdego progu.
enum { BRAK = 0, NISKO = 1, WYSOKO = 1000 };

struct Ramka {
  Status status = S_OTHER;
  uint32_t seq = 0;
  int32_t wiek = -1;
  int16_t v[8] = {0, 0, 0, 0, 0, 0, 0, 0};   // v[0] = v1 = najnowszy
};

// t: od '!' do '#' wlacznie, bez CR.
static inline bool parsujRamke(const char* t, Ramka& r) {
  Ramka n;
  if (strncmp(t, "!D;", 3)) return false;
  t += 3;
  int st = -1;
  for (int i = 0; i < 7; i++) {
    size_t d = strlen(NAZWY_STATUSU[i]);
    if (!strncmp(t, NAZWY_STATUSU[i], d) && t[d] == ';') { st = i; t += d + 1; break; }
  }
  if (st < 0) return false;
  n.status = (Status)st;
  char* k;
  if (*t < '0' || *t > '9') return false;
  n.seq = strtoul(t, &k, 10);
  if (*k != ';') return false;
  t = k + 1;
  if (*t != '-' && (*t < '0' || *t > '9')) return false;
  n.wiek = strtol(t, &k, 10);
  if (*k != ';' || n.wiek < -1) return false;
  t = k + 1;
  for (int i = 0; i < 8; i++) {
    if (*t == '-') { n.v[i] = BRAK; t++; }
    else if (*t == 'L') { n.v[i] = NISKO; t++; }
    else if (*t == 'H') { n.v[i] = WYSOKO; t++; }
    else {
      if (*t < '0' || *t > '9') return false;
      long x = strtol(t, &k, 10);
      if (x < 50 || x > 400) return false;
      n.v[i] = x;
      t = k;
    }
    if (*t++ != (i < 7 ? ',' : '#')) return false;
  }
  if (jestOdczyt(n.status) && (!n.seq || n.wiek < 0 || n.v[0] == BRAK)) return false;
  r = n;
  return true;
}

// ---------------------------------------------------------------- wykres i strzalka
static inline int wysokoscSlupka(int v, int mn, int mx) {
  if (v == BRAK) return 0;
  if (v <= mn) return 1;
  if (v >= mx) return 8;
  return 1 + (v - mn) * 8 / (mx - mn + 1);
}

enum { BEZ_STRZALKI = -99 };
// -3..3: 0 poziomo, 1 lagodnie, 2 stromo, 3 pionowo; znak minus = w dol.
static inline int strzalka(int v1, int v2) {
  if (v1 == BRAK || v2 == BRAK) return BEZ_STRZALKI;
  auto mg = [](int v) { return v == NISKO ? 50 : v == WYSOKO ? 400 : v; };
  int r = mg(v1) - mg(v2), a = abs(r), k = a < 3 ? 0 : a < 10 ? 1 : a < 25 ? 2 : 3;
  return r < 0 ? -k : k;
}

// ---------------------------------------------------------------- alarmy
enum { A_NISKI = 0, A_WYSOKI = 1, A_BRAK = -1, A_TEST = 2 };
enum { WYCISZENIE_S = 30 * 60, STARE_S = 15 * 60 };

class Alarm {
 public:
  void nowyPomiar(const Ramka& r, const Ustawienia& u, uint32_t teraz) {
    if (!jestOdczyt(r.status) || r.wiek > STARE_S) { przerwij(); return; }
    const int v1 = r.v[0], v2 = r.v[1];
    if (u.prog_niski) {
      bool pod = v1 < u.prog_niski;
      ocen(A_NISKI, pod, r.status == S_LOW || v1 == NISKO || (pod && v2 != BRAK && v2 < u.prog_niski),
           v1 >= u.prog_niski + 5, u, teraz);
    }
    if (u.prog_wysoki) {
      bool nad = v1 > u.prog_wysoki;
      ocen(A_WYSOKI, nad, nad && v2 != BRAK && v2 > u.prog_wysoki, v1 <= u.prog_wysoki - 5, u, teraz);
    }
  }

  // Blad albo stare dane koncza powtarzanie.
  void przerwij() {
    for (auto& t : t_) {
      t.trwa = false;
      if (t.czeka) { t.czeka = false; t.zatrzask = false; }   // ta seria jeszcze nie zabrzmiala
    }
  }

  void zmianaUstawien(const Ustawienia& stare, const Ustawienia& u) {
    if (stare.prog_niski != u.prog_niski) zeruj(A_NISKI);
    if (stare.prog_wysoki != u.prog_wysoki) zeruj(A_WYSOKI);
    if (!u.powtarzanie) for (auto& t : t_) t.trwa = false;
  }

  void wycisz(uint32_t teraz) {
    typCiszy_ = A_BRAK;
    for (int i = 0; i < 2; i++) if (t_[i].zatrzask || t_[i].trwa) typCiszy_ = i;
    cisza_ = true;
    odCiszy_.start(teraz);
    gra_ = A_BRAK;
  }
  void test(uint32_t teraz) { graj(A_TEST, teraz); }

  void tik(uint32_t teraz, const Ustawienia& u) {
    odSerii_.tik(teraz);
    odCiszy_.tik(teraz);
    if (cisza_ && odCiszy_.s >= WYCISZENIE_S) cisza_ = false;
    if (cisza_) return;
    for (int i = 0; i < 2; i++)
      if (t_[i].czeka || (t_[i].trwa && u.powtarzanie && odSerii_.s >= u.odstep_s)) { t_[i].czeka = false; graj(i, teraz); }
  }

  // Czestotliwosc w tej chwili, 0 = cisza.
  int ton() {
    if (gra_ == A_BRAK) return 0;
    static const int F[2][3] = {{2800, 2200, 1600}, {1600, 2200, 2800}};
    uint32_t ms = odSerii_.s * 1000 + odSerii_.ms;
    int typ = gra_;
    if (gra_ == A_TEST) { typ = ms < 3000 ? A_NISKI : A_WYSOKI; if (ms >= 3000) ms -= 3000; else if (ms >= 2400) return 0; }
    if (ms >= 2400) { gra_ = A_BRAK; return 0; }
    return ms % 800 < 300 ? F[typ][ms / 800] : 0;
  }

  bool wyciszony() const { return cisza_; }
  int minutCiszy() const { return cisza_ ? (WYCISZENIE_S - (int)odCiszy_.s + 59) / 60 : 0; }
  bool trwa(int typ) const { return t_[typ].trwa; }
  uint32_t serie = 0;    // licznik rozpoczetych serii alarmu (diagnostyka i testy)

 private:
  struct Typ { bool zatrzask = false, trwa = false, czeka = false; } t_[2];
  Stoper odSerii_, odCiszy_;
  bool cisza_ = false;
  int typCiszy_ = A_BRAK, gra_ = A_BRAK;

  void zeruj(int typ) { t_[typ] = Typ(); if (gra_ == typ) gra_ = A_BRAK; }

  void graj(int typ, uint32_t teraz) {
    gra_ = typ;
    odSerii_.start(teraz);
    if (typ != A_TEST) serie++;
  }

  void ocen(int typ, bool przekroczony, bool alarm, bool wrocil5, const Ustawienia& u, uint32_t teraz) {
    Typ& t = t_[typ];
    if (!przekroczony) { t.trwa = false; if (t.czeka) { t.czeka = false; t.zatrzask = false; } }
    if (wrocil5) t.zatrzask = false;
    if (!alarm || (u.powtarzanie ? t.trwa : t.zatrzask)) return;
    t.zatrzask = true;
    t.trwa = u.powtarzanie;
    if (cisza_) {
      if (typCiszy_ == A_BRAK) typCiszy_ = typ;
      if (typCiszy_ != typ) cisza_ = false;      // alarm drugiego typu konczy wyciszenie
    }
    if (cisza_) t.czeka = true;                  // zabrzmi po wyciszeniu, jesli nadal trwa
    else graj(typ, teraz);
  }
};

// Przycisk do masy z podciaganiem: odlaczony = nigdy nie wcisniety.
class Przycisk {
 public:
  bool tik(bool wcisniety, uint32_t teraz) {     // prawda raz na nacisniecie
    if (wcisniety != surowy_) { surowy_ = wcisniety; od_ = teraz; }
    if (surowy_ == stan_ || teraz - od_ < 40) return false;
    stan_ = surowy_;
    return stan_;
  }
 private:
  bool surowy_ = false, stan_ = false;
  uint32_t od_ = 0;
};

// ---------------------------------------------------------------- obraz 32x8
// Wiersz = 32 bity, najstarszy bit = kolumna 0.
typedef uint32_t Obraz[8];

static inline void punkt(Obraz o, int x, int y) {
  if (x >= 0 && x < 32 && y >= 0 && y < 8) o[y] |= 0x80000000u >> x;
}

static inline const Litera* litera(const char*& t) {
  char z = *t++;
  if ((uint8_t)z == 0xC5 && (uint8_t)*t == 0x81) { t++; z = '@'; }   // UTF-8: L z kreska
  for (const auto& l : LITERY) if (l.znak == z) return &l;
  return nullptr;
}

// Rysuje tekst w wierszach 1-7 kolumn 0-23, zaczynajac od x. Zwraca szerokosc.
static inline int tekst(Obraz o, const char* t, int x) {
  int x0 = x;
  while (*t) {
    if (*t >= '0' && *t <= '9') {
      const uint8_t* w = CYFRY7[*t++ - '0'];
      for (int y = 0; y < 7; y++) for (int i = 0; i < 7; i++) if (x + i < 24 && (w[y] & (0x80 >> i))) punkt(o, x + i, y + 1);
      x += 8;
      continue;
    }
    const Litera* l = litera(t);
    if (!l) { x += 5; continue; }
    for (int y = 0; y < 7; y++) for (int i = 0; i < l->szer; i++) if (x + i < 24 && (l->w[y] & (0x80 >> i))) punkt(o, x + i, y + 1);
    x += l->szer + 1;
  }
  return x - x0;
}

static inline void cyfry(Obraz o, int v, int wys) {
  char b[8];
  int n = snprintf(b, sizeof b, "%d", v), x = (24 - (8 * n - 1)) / 2;
  for (int i = 0; i < n; i++, x += 8)
    for (int y = 0; y < wys; y++) {
      uint8_t w = wys == 7 ? CYFRY7[b[i] - '0'][y] : wys == 6 ? CYFRY6[b[i] - '0'][y] : CYFRY5[b[i] - '0'][y];
      for (int k = 0; k < 7; k++) if (w & (0x80 >> k)) punkt(o, x + k, 8 - wys + y);
    }
}

// ---------------------------------------------------------------- calosc
enum Ekran { E_CZEKAM, E_LICZBA, E_NISKO, E_WYSOKO, E_KOMUNIKAT };
enum { KROK_TEKSTU_MS = 60, PONOW_S = 30, SZYBKO_S = 5, MRUGANIE_MS = 500 };

class Rdzen {
 public:
  Ustawienia u;
  Alarm alarm;

  void start(uint32_t teraz) { odPytania_.start(teraz); czekaj_ = 0; }

  void odebrano(const Ramka& r, uint32_t teraz) {
    bledy_ = 0;
    siecZla_ = false;
    bool nowy = r.seq != 0 && (!maSeq_ || r.seq != r_.seq);
    r_ = r;
    maRamke_ = true;
    wiek_.start(teraz, r.wiek < 0 ? 0 : r.wiek);
    if (nowy) {
      maSeq_ = true;
      odSeq_.start(teraz);
      alarm.nowyPomiar(r, u, teraz);
    } else if (!jestOdczyt(r.status)) {
      alarm.przerwij();
    }
    planuj(nowy && jestOdczyt(r.status) ? doPytania() : uint32_t(PONOW_S), teraz);
  }

  // Proxy nie odpowiada: jedna szybka ponowna proba, potem BRAK SIECI.
  void nieudane(uint32_t teraz) {
    if (++bledy_ >= 2) { bledy_ = 2; brakSieci(); }
    planuj(bledy_ < 2 ? SZYBKO_S : PONOW_S, teraz);
  }
  void brakSieci() { siecZla_ = true; alarm.przerwij(); }
  void pytajZaraz(uint32_t teraz) { planuj(0, teraz); }
  void pytanieWyslane(uint32_t teraz) { planuj(3600, teraz); }
  bool czasPytac() const { return odPytania_.s >= czekaj_; }

  void zmien(const Ustawienia& n, uint32_t teraz) {
    bool pytaj = memcmp(n.ip, u.ip, 4) || n.okres_min != u.okres_min;
    alarm.zmianaUstawien(u, n);
    u = n;
    if (pytaj) pytajZaraz(teraz);
  }

  void przewinRaz(const char* t) { strncpy(raz_, t, sizeof raz_ - 1); pozycja_ = 0; ostatni_ = nullptr; }

  void tik(uint32_t teraz) {
    wiek_.tik(teraz); odSeq_.tik(teraz); odPytania_.tik(teraz);
    if (maSeq_ && wiek_.s > STARE_S) alarm.przerwij();
    alarm.tik(teraz, u);
    if (teraz - krok_ >= KROK_TEKSTU_MS) { krok_ = teraz; pozycja_++; }
    mrug_ = teraz / MRUGANIE_MS % 2 == 0;
  }

  Ekran ekran() const {
    if (siecZla_) return E_KOMUNIKAT;
    if (!maRamke_) return E_CZEKAM;
    if (!jestOdczyt(r_.status) || stary()) return E_KOMUNIKAT;
    return r_.status == S_OK ? E_LICZBA : r_.status == S_LOW ? E_NISKO : E_WYSOKO;
  }

  const char* napis() const {
    static const char* const N[2][6] = {
      {"ZA NISKO", "ZA WYSOKO", "BRAK SIECI", "POMPA DALEKO", "Z\xC5\x81""E DANE", "INNE"},
      {"TOO LOW", "TOO HIGH", "NO NETWORK", "PUMP FAR", "BAD DATA", "OTHER"}};
    if (siecZla_) return N[u.jezyk][2];
    if (jestOdczyt(r_.status) && stary()) return N[u.jezyk][3];
    return r_.status == S_OK ? "" : N[u.jezyk][r_.status - 1];
  }

  int punktyPaska() const {
    uint32_t P = pelny(), s = odSeq_.s;
    return s >= P ? 24 : (int)((s * 1000 + odSeq_.ms) * 24ull / (P * 1000));
  }
  bool pasekMiga() const { return odSeq_.s >= pelny() + 90; }

  void rysuj(Obraz o) {
    memset(o, 0, sizeof(Obraz));
    if (raz_[0]) {
      if (przewijaj(o, raz_)) raz_[0] = 0;
      return;
    }
    Ekran e = ekran();
    if (e == E_CZEKAM) { tekst(o, "---", 5); return; }
    if (e == E_LICZBA) { cyfry(o, r_.v[0], u.wys_cyfr); ostatni_ = nullptr; }
    else przewijaj(o, napis());
    if (e == E_KOMUNIKAT) return;                 // bez paska i bez starego trendu
    int n = pasekMiga() ? (mrug_ ? 24 : 0) : punktyPaska();
    for (int x = 0; x < n; x++) punkt(o, x, 0);
    modul4(o);
  }

  uint32_t wiekS() const { return wiek_.s; }
  bool maOdczyt() const { return maSeq_; }
  bool siecZla() const { return siecZla_; }
  const Ramka& ramka() const { return r_; }

 private:
  Ramka r_;
  bool maRamke_ = false, maSeq_ = false, siecZla_ = false, mrug_ = false;
  int bledy_ = 0;
  Stoper wiek_, odSeq_, odPytania_;
  uint32_t czekaj_ = 0, krok_ = 0;
  int pozycja_ = 0;
  const char* ostatni_ = nullptr;
  char raz_[24] = "";

  void planuj(uint32_t s, uint32_t teraz) { odPytania_.start(teraz); czekaj_ = s; }
  uint32_t pelny() const { return (u.okres_min > 5 ? u.okres_min : 5) * 60u; }
  // Co najmniej 15 min, jak w proxy: pomiary docieraja z opoznieniem ok. 7 min.
  uint32_t granica() const { return pelny() + 600u; }
  bool stary() const { return wiek_.s > granica(); }
  // Pomiar bywa opozniony juz przy odbiorze: zapytaj minute przed uznaniem go za stary.
  uint32_t doPytania() const {
    uint32_t okres = u.okres_min * 60u, g = granica();
    uint32_t zostalo = g > wiek_.s + 60 ? g - wiek_.s - 60 : 0;
    if (zostalo < PONOW_S) zostalo = PONOW_S;
    return zostalo < okres ? zostalo : okres;
  }

  bool przewijaj(Obraz o, const char* t) {        // prawda = tekst przeszedl caly
    if (t != ostatni_) { ostatni_ = t; pozycja_ = 0; }
    int szer = tekst(o, t, 24 - pozycja_);
    if (pozycja_ < szer + 24) return false;
    pozycja_ = 0;
    return true;
  }

  void modul4(Obraz o) const {
    if (u.modul4 == M4_WYKRES) {
      for (int k = 0; k < 8; k++)
        for (int h = wysokoscSlupka(r_.v[k], u.skalaMin(), u.skalaMax()); h > 0; h--) punkt(o, 31 - k, 8 - h);
      return;
    }
    int s = strzalka(r_.v[0], r_.v[1]);
    if (s == BEZ_STRZALKI) return;
    for (int y = 0; y < 8; y++) o[s < 0 ? 7 - y : y] |= STRZALKI[abs(s)][y];
  }
};
