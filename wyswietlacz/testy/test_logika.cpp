// Testy logiki na PC: g++ -std=c++17 -Wall -Wextra -o build/test_logika test_logika.cpp
// Z argumentem "obraz" rysuje przykladowe ekrany.
#include "../cukier/logika.h"
#include <algorithm>
#include <string>
#include <vector>

static int bledy = 0, ile = 0;
#define SPR(x) do { ile++; if (!(x)) { bledy++; printf("BLAD %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

// Zegar testu ma krok 20 ms.
static bool rowne(uint32_t a, uint32_t b) { return a + 20 >= b && a <= b + 20; }

struct Stanowisko {
  Rdzen r;
  uint32_t t;
  uint32_t seq = 1798146000;
  std::vector<int> tony;                 // kolejne czestotliwosci
  std::vector<uint32_t> poczatki;        // czasy poczatku tonow
  int f = 0;
  explicit Stanowisko(uint32_t t0 = 1000) : t(t0) { r.start(t); }
  void idz(uint32_t ms) {
    for (uint32_t k = t + ms; t != k;) {
      uint32_t d = k - t < 20 ? k - t : 20;
      t += d;
      r.tik(t);
      int n = r.alarm.ton();
      if (n && n != f) { tony.push_back(n); poczatki.push_back(t); }
      f = n;
    }
  }
  void podaj(const std::string& v, const char* st = "OK", int wiek = 10, bool nowy = true) {
    if (nowy) seq += 300;
    std::string pelne = v;
    for (int n = 1 + (int)std::count(v.begin(), v.end(), ','); n < 8; n++) pelne += ",-";
    char b[128];
    snprintf(b, sizeof b, "!D;%s;%lu;%d;%s#", st, (unsigned long)seq, wiek, pelne.c_str());
    Ramka x;
    bool ok = parsujRamke(b, x);
    SPR(ok);
    r.odebrano(x, t);
  }
  uint32_t serie() const { return r.alarm.serie; }
};

static void ramki() {
  Ramka r;
  SPR(parsujRamke("!D;OK;1798146000;95;150,148,145,-,139,130,126,120#", r));
  SPR(r.status == S_OK && r.seq == 1798146000u && r.wiek == 95 && r.v[0] == 150 && r.v[3] == BRAK && r.v[7] == 120);
  SPR(parsujRamke("!D;Low;1;5;L,H,60,-,-,-,-,-#", r) && r.v[0] == NISKO && r.v[1] == WYSOKO);
  SPR(parsujRamke("!D;NotRecived;0;-1;-,-,-,-,-,-,-,-#", r) && r.wiek == -1);
  for (const char* z : {"", "!Err#", "!D;", "!D;OK;1;5;150#", "!D;Xx;1;5;-,-,-,-,-,-,-,-#", "!D;OK;1;5;150,1,-,-,-,-,-,-#",
                        "!D;OK;0;5;150,-,-,-,-,-,-,-#", "!D;OK;1;5;-,-,-,-,-,-,-,-#", "!D;OK;1;5;150,-,-,-,-,-,-,-,-#",
                        "!D;OK;;5;150,-,-,-,-,-,-,-#", "!D;OK;1;5;150,-,-,-,-,-,-,-"})
    SPR(!parsujRamke(z, r));
}

static void wykresIStrzalka() {
  SPR(wysokoscSlupka(80, 80, 200) == 1 && wysokoscSlupka(100, 80, 200) == 2);
  SPR(wysokoscSlupka(130, 80, 200) == 4 && wysokoscSlupka(200, 80, 200) == 8);
  SPR(wysokoscSlupka(50, 50, 400) == 1 && wysokoscSlupka(400, 50, 400) == 8 && wysokoscSlupka(399, 50, 400) == 8);
  SPR(wysokoscSlupka(225, 50, 400) == 4);
  SPR(wysokoscSlupka(NISKO, 50, 400) == 1 && wysokoscSlupka(WYSOKO, 80, 200) == 8 && wysokoscSlupka(BRAK, 50, 400) == 0);
  for (int a = 50; a <= 360; a++) for (int v = 50; v <= 400; v++) { int h = wysokoscSlupka(v, a, a + 40); if (h < 1 || h > 8) SPR(false); }
  SPR(strzalka(100, 50) == 3 && strzalka(105, 100) == 1 && strzalka(100, 100) == 0 && strzalka(75, 100) == -3);
  SPR(strzalka(102, 100) == 0 && strzalka(103, 100) == 1 && strzalka(109, 100) == 1 && strzalka(110, 100) == 2);
  SPR(strzalka(124, 100) == 2 && strzalka(125, 100) == 3 && strzalka(98, 100) == 0 && strzalka(97, 100) == -1 && strzalka(90, 100) == -2);
  SPR(strzalka(NISKO, 60) == -2 && strzalka(WYSOKO, 390) == 2);
  SPR(strzalka(100, BRAK) == BEZ_STRZALKI && strzalka(BRAK, 100) == BEZ_STRZALKI);
  // Wykres: v8 po lewej, v1 po prawej.
  Stanowisko s;
  s.r.u.modul4 = M4_WYKRES;
  s.podaj("400,50,-,-,-,-,-,H");
  Obraz o;
  s.r.rysuj(o);
  SPR((o[0] & 0xFF) == 0x81 && (o[7] & 0xFF) == 0x83);
  // Brak jednego pomiaru: strzalka znika.
  s.r.u.modul4 = M4_STRZALKA;
  s.podaj("120,-,110");
  s.r.rysuj(o);
  for (int y = 0; y < 8; y++) SPR((o[y] & 0xFF) == 0);
}

static int zapalone(const Obraz o) { int n = 0; for (int x = 0; x < 24; x++) n += (o[0] >> (31 - x)) & 1; return n; }

static void pasek() {
  Stanowisko s;
  Obraz o;
  s.podaj("150,150");
  s.r.rysuj(o); SPR(zapalone(o) == 0);
  s.idz(12500); s.r.rysuj(o); SPR(zapalone(o) == 1);
  s.idz(137500); s.r.rysuj(o); SPR(zapalone(o) == 12);
  s.podaj("150,150", "OK", 160, false);                 // powtorzony odczyt nie zeruje paska
  s.r.rysuj(o); SPR(zapalone(o) == 12);
  s.idz(150000); s.r.rysuj(o); SPR(zapalone(o) == 24 && !s.r.pasekMiga());
  s.idz(89900); SPR(!s.r.pasekMiga());
  s.idz(200); SPR(s.r.pasekMiga());
  int zmian = 0, pop = -1;
  for (int i = 0; i < 40; i++) { s.idz(100); s.r.rysuj(o); int n = zapalone(o); SPR(n == 0 || n == 24); if (n != pop) zmian++; pop = n; }
  SPR(zmian >= 8 && zmian <= 9);
  s.podaj("150,150");                                   // ta sama wartosc, nowy seq
  s.r.rysuj(o); SPR(zapalone(o) == 0 && !s.r.pasekMiga());
  s.r.u.okres_min = 10;
  s.idz(300000); s.r.rysuj(o); SPR(zapalone(o) == 12);
}

static void odpytywanie() {
  Stanowisko s;
  SPR(s.r.czasPytac());
  s.podaj("150,150");
  s.idz(299000); SPR(!s.r.czasPytac());
  s.idz(1100); SPR(s.r.czasPytac());
  s.podaj("150,150", "OK", 310, false);                 // nic nowego: za 30 s
  s.idz(29000); SPR(!s.r.czasPytac());
  s.idz(1100); SPR(s.r.czasPytac());
  // Nowy pomiar razem z bledem: komunikat nie moze wisiec caly okres.
  for (const char* st : {"NotRecived", "NoGoodData", "Other", "NoServer"}) {
    s.podaj("150,150", st, 100);
    s.idz(29000); SPR(!s.r.czasPytac());
    s.idz(1100); SPR(s.r.czasPytac());
  }
  // Opozniony pomiar: pytaj, zanim liczba zniknie (granica 900 s).
  s.podaj("150,150", "OK", 700);
  s.idz(139000); SPR(!s.r.czasPytac());
  s.idz(1100); SPR(s.r.czasPytac() && s.r.ekran() == E_LICZBA);
  s.podaj("150,150", "OK", 890);
  s.idz(29000); SPR(!s.r.czasPytac());
  s.idz(1100); SPR(s.r.czasPytac());
  s.podaj("150,150", "OK", 420);                        // zwykle opoznienie: pelny okres
  s.idz(299000); SPR(!s.r.czasPytac());
  s.idz(1100); SPR(s.r.czasPytac());
}

// Pomiar co 5 min, widoczny na proxy dopiero w wieku 414 s (zmierzone na serwerze).
static void opoznionePomiary() {
  for (int okres = 1; okres <= 15; okres++) {
    Rdzen r;
    r.u.okres_min = okres;
    r.start(0);
    int bledne = 0;
    for (uint32_t s = 0; s < 7200; s++) {
      r.tik(s * 1000);
      if (r.czasPytac()) {
        Ramka f;
        f.status = S_OK; f.wiek = 414 + s % 300; f.seq = 1000000 + s - f.wiek;
        for (auto& v : f.v) v = 120;
        r.odebrano(f, s * 1000);
      }
      bledne += r.ekran() != E_LICZBA;
    }
    SPR(bledne == 0);
  }
  // Prawdziwa przerwa nadal konczy sie komunikatem, przy 1 min po 15 min.
  Stanowisko s;
  s.r.u.okres_min = 1;
  s.podaj("150,150", "OK", 100);
  s.idz(799000); SPR(s.r.ekran() == E_LICZBA);
  s.idz(2000); SPR(s.r.ekran() == E_KOMUNIKAT);
}

static void staryIBledy() {
  Stanowisko s;
  Obraz o;
  s.podaj("150,150", "OK", 100);
  s.idz(799000); SPR(s.r.ekran() == E_LICZBA);          // 899 s
  s.idz(2000); SPR(s.r.ekran() == E_KOMUNIKAT && std::string(s.r.napis()) == "POMPA DALEKO");
  s.idz(1000); s.r.rysuj(o);
  for (int y = 0; y < 8; y++) SPR((o[y] & 0xFF) == 0);
  SPR(zapalone(o) == 0);
  const char* st[] = {"NoServer", "NotRecived", "NoGoodData", "Other"};
  const char* pl[] = {"BRAK SIECI", "POMPA DALEKO", "Z\xC5\x81""E DANE", "INNE"};
  const char* en[] = {"NO NETWORK", "PUMP FAR", "BAD DATA", "OTHER"};
  for (int i = 0; i < 4; i++) {
    s.podaj("150,140", st[i], 100, false);
    s.r.u.jezyk = PL; SPR(s.r.ekran() == E_KOMUNIKAT && std::string(s.r.napis()) == pl[i]);
    s.r.u.jezyk = EN; SPR(std::string(s.r.napis()) == en[i]);
  }
  s.podaj("L,60", "Low"); SPR(s.r.ekran() == E_NISKO && std::string(s.r.napis()) == "TOO LOW");
  s.podaj("H,390", "High"); SPR(s.r.ekran() == E_WYSOKO && std::string(s.r.napis()) == "TOO HIGH");
  s.r.rysuj(o);
  int m4 = 0; for (int y = 0; y < 8; y++) m4 |= o[y] & 0xFF;
  SPR(m4);                                              // modul 4 dziala przy High
  // Zanik proxy i Wi-Fi.
  s.podaj("150,150");
  s.r.nieudane(s.t); SPR(s.r.ekran() == E_LICZBA);
  s.idz(5100); SPR(s.r.czasPytac());
  s.r.nieudane(s.t); SPR(s.r.ekran() == E_KOMUNIKAT && std::string(s.r.napis()) == "NO NETWORK");
  s.podaj("150,150", "OK", 20, false); SPR(s.r.ekran() == E_LICZBA);
  s.r.brakSieci(); SPR(s.r.siecZla());
  // Kazda litera komunikatow istnieje w czcionce.
  for (auto t : {"ZA NISKO", "ZA WYSOKO", "BRAK SIECI", "POMPA DALEKO", "Z\xC5\x81""E DANE", "INNE", "TOO LOW", "TOO HIGH",
                 "NO NETWORK", "PUMP FAR", "BAD DATA", "OTHER", "..."})
    for (const char* p = t; *p;) { if (*p == ' ') { p++; continue; } SPR(litera(p) != nullptr); }
  // Adres IP przewija sie raz.
  s.podaj("150,150");
  s.r.przewinRaz("192.168.100.200");
  s.idz(1000); s.r.rysuj(o); SPR(!(o[0] & ~0xFFu));
  for (int i = 0; i < 300; i++) { s.idz(60); s.r.rysuj(o); }
  s.podaj("150,150"); s.idz(13000); s.r.rysuj(o); SPR(zapalone(o) == 1);
}

static void cyfryMieszczaSie() {
  for (int w = 5; w <= 7; w++) for (int v = 50; v <= 400; v++) {
    Obraz o = {0};
    cyfry(o, v, w);
    for (int y = 0; y < 8; y++) { SPR(!(o[y] & 0xFF)); if (y < 8 - w) SPR(o[y] == 0); }
    if (w < 7) SPR(o[1] == 0);
  }
}

static void alarmy() {
  { // Puste progi: cisza zawsze, takze przy Low i z powtarzaniem.
    Stanowisko s; s.r.u.powtarzanie = true;
    s.podaj("L,60", "Low"); s.idz(200000); s.podaj("L,L", "Low"); s.idz(200000);
    s.podaj("H,H", "High"); s.idz(200000); s.podaj("55,52"); s.podaj("390,395"); s.idz(200000);
    SPR(s.tony.empty() && s.serie() == 0);
  }
  { // Dwa rozne pomiary; powtorzone odpytanie sie nie liczy. Tony i odstepy.
    Stanowisko s; s.r.u.prog_niski = 70;
    s.podaj("65,80"); s.idz(5000); SPR(s.tony.empty());
    s.podaj("65,80", "OK", 40, false); s.idz(5000); SPR(s.tony.empty());
    s.podaj("65,65"); s.idz(5000);
    SPR((s.tony == std::vector<int>{2800, 2200, 1600}));
    SPR(s.poczatki.size() == 3 && rowne(s.poczatki[1] - s.poczatki[0], 800) && rowne(s.poczatki[2] - s.poczatki[1], 800));
    s.podaj("60,65"); s.idz(300000); SPR(s.serie() == 1);          // jedna seria na zdarzenie
    s.podaj("74,60"); s.podaj("65,74"); s.podaj("64,65"); s.idz(5000); SPR(s.serie() == 1);   // powrot tylko o 4
    s.podaj("75,64"); s.podaj("65,75"); s.podaj("64,65"); s.idz(5000); SPR(s.serie() == 2);
  }
  { // Rowno na progu to nie przekroczenie.
    Stanowisko s; s.r.u.prog_niski = 70; s.r.u.prog_wysoki = 200;
    s.podaj("70,70"); s.podaj("200,200"); s.idz(5000); SPR(s.serie() == 0);
  }
  { // Tylko prog wysoki: Low milczy, High wymaga dwoch pomiarow.
    Stanowisko s; s.r.u.prog_wysoki = 200;
    s.podaj("L,L", "Low"); s.idz(5000); SPR(s.serie() == 0);
    s.podaj("H,190", "High"); s.idz(5000); SPR(s.serie() == 0);
    s.podaj("H,H", "High"); s.idz(5000); SPR((s.tony == std::vector<int>{1600, 2200, 2800}));
  }
  { // Tylko prog niski: High milczy; Low po 60 od razu (P3).
    Stanowisko s; s.r.u.prog_niski = 55;
    s.podaj("H,H", "High"); s.podaj("60,61"); s.idz(5000); SPR(s.serie() == 0);
    s.podaj("L,60", "Low"); s.idz(5000); SPR(s.serie() == 1);
  }
  { // Brak jednego pomiaru: potrzebny jest nastepny.
    Stanowisko s; s.r.u.prog_niski = 70;
    s.podaj("65,-,66"); s.idz(5000); SPR(s.serie() == 0);
    s.podaj("64,65,-,66"); s.idz(5000); SPR(s.serie() == 1);
  }
  { // Powtarzanie co 30 s i koniec po powrocie do zakresu.
    Stanowisko s; s.r.u.prog_niski = 70; s.r.u.powtarzanie = true; s.r.u.odstep_s = 30;
    s.podaj("65,66"); s.idz(100); SPR(s.serie() == 1);
    s.idz(30000); SPR(s.serie() == 2);
    s.idz(30000); SPR(s.serie() == 3);
    SPR(s.poczatki.size() > 3 && rowne(s.poczatki[3] - s.poczatki[0], 30000));
    s.podaj("66,65"); s.idz(29000); SPR(s.serie() == 3); s.idz(2000); SPR(s.serie() == 4);   // nowy odczyt nie zaburza rytmu
    s.podaj("70,66"); s.idz(120000); SPR(s.serie() == 4 && !s.r.alarm.trwa(A_NISKI));
    s.podaj("65,70"); s.podaj("64,65"); s.idz(100); SPR(s.serie() == 5);
    s.podaj("64,65", "NoServer", 100, false); s.idz(120000); SPR(s.serie() == 5);     // blad konczy
    s.podaj("63,64"); s.idz(100); SPR(s.serie() == 6);
    Ustawienia n = s.r.u; n.prog_niski = 0; s.r.zmien(n, s.t); s.idz(120000); SPR(s.serie() == 6);   // usuniety prog
  }
  { // Dane starsze niz 15 min koncza powtarzanie; stary odczyt nie uruchamia alarmu.
    Stanowisko s; s.r.u.prog_niski = 70; s.r.u.powtarzanie = true; s.r.u.okres_min = 15; s.r.u.odstep_s = 60;
    s.podaj("65,66", "OK", 0); s.idz(1000000); uint32_t n = s.serie(); SPR(n == 16);
    s.idz(600000); SPR(s.serie() == n);
    s.podaj("60,61", "OK", 901); s.idz(5000); SPR(s.serie() == n);
  }
  { // Wyciszenie 30 min, potem powtarzanie wraca.
    Stanowisko s; s.r.u.prog_niski = 70; s.r.u.prog_wysoki = 200; s.r.u.powtarzanie = true;
    s.podaj("65,66"); s.idz(400); s.r.alarm.wycisz(s.t); s.idz(20); SPR(s.r.alarm.ton() == 0);
    for (int i = 0; i < 5; i++) { s.idz(300000); s.podaj("64,65"); }
    s.idz(299000); SPR(s.serie() == 1 && s.r.alarm.wyciszony() && s.r.alarm.minutCiszy() == 1);
    s.idz(2000); SPR(s.serie() == 2 && !s.r.alarm.wyciszony());
    // Alarm drugiego typu przerywa wyciszenie.
    s.r.alarm.wycisz(s.t); s.podaj("210,64"); s.podaj("220,210"); s.idz(100);
    SPR(!s.r.alarm.wyciszony() && s.serie() == 3);
  }
  { // Wyciszenie bez trwajacego alarmu; alarm z tego czasu zabrzmi po nim, jesli nadal trwa.
    Stanowisko s; s.r.u.prog_niski = 70;
    s.r.alarm.wycisz(s.t); s.podaj("65,66"); s.idz(100000); SPR(s.serie() == 0);
    for (int i = 0; i < 6; i++) { s.idz(290000); s.podaj("64,65"); }
    SPR(s.serie() <= 1); s.idz(300000); SPR(s.serie() == 1);
  }
  { // Wyciszony alarm, ktory juz zabrzmial, nie wraca bez powtarzania.
    Stanowisko s; s.r.u.prog_niski = 70;
    s.podaj("65,66"); s.idz(5000); s.r.alarm.wycisz(s.t);
    for (int i = 0; i < 8; i++) { s.idz(290000); s.podaj("64,65"); }
    SPR(s.serie() == 1);
  }
  { // Restart Wemosa z trwajacym przekroczeniem.
    Stanowisko a; a.r.u.prog_niski = 70; a.podaj("65,66"); a.idz(100); SPR(a.serie() == 1);
    Stanowisko b; b.seq = a.seq - 300; b.r.u = a.r.u; b.podaj("65,66", "OK", 200); b.idz(100); SPR(b.serie() == 1);
    // Restart proxy: ten sam seq nie uruchamia drugi raz; mniejszy seq to tez nowy pomiar.
    a.podaj("65,66", "OK", 100, false); a.idz(5000); SPR(a.serie() == 1);
    Obraz o; a.idz(60000); a.seq -= 900; a.podaj("80,81"); a.r.rysuj(o); SPR(zapalone(o) == 0);
  }
  { // Test buzera: niski, potem wysoki; dziala bez progow.
    Stanowisko s; s.r.alarm.test(s.t); s.idz(8000);
    SPR((s.tony == std::vector<int>{2800, 2200, 1600, 1600, 2200, 2800}) && s.serie() == 0);
  }
}

static void przepelnienie() {
  Stanowisko s(0xFFFFFFFFu - 100000);
  s.r.u.prog_niski = 70; s.r.u.powtarzanie = true;
  s.podaj("65,66", "OK", 0);
  s.idz(150000);                                        // millis() przeszlo przez zero
  SPR(s.t < 100000 && s.r.wiekS() == 150 && s.r.punktyPaska() == 12 && s.serie() == 3);
  s.idz(151000); SPR(s.r.czasPytac());
  // 60 dni bez odpowiedzi: stara liczba nie moze wrocic.
  uint32_t t = s.t;
  for (int i = 0; i < 60 * 24; i++) { t += 3600000; s.r.tik(t); if (s.r.ekran() != E_KOMUNIKAT) SPR(false); }
  Przycisk p;
  uint32_t c = 0xFFFFFFF0u;
  SPR(!p.tik(true, c)); SPR(!p.tik(true, c + 20)); SPR(p.tik(true, c + 45)); SPR(!p.tik(true, c + 90));
  SPR(!p.tik(false, c + 100)); SPR(!p.tik(true, c + 110)); SPR(!p.tik(true, c + 200));   // drgania stykow
}

static void ustawienia() {
  Ustawienia u, w;
  SPR(u.jasnosc == 4 && u.okres_min == 5 && u.wys_cyfr == 7 && u.modul4 == M4_STRZALKA && !u.prog_niski && !u.prog_wysoki && !u.powtarzanie && u.odstep_s == 60);
  struct { const char *n, *w; bool ok; } P[] = {
    {"jasnosc", "0", 1}, {"jasnosc", "15", 1}, {"jasnosc", "16", 0}, {"jasnosc", "-1", 0}, {"jasnosc", "", 0}, {"okres_min", "0", 0},
    {"okres_min", "15", 1}, {"ip", "192.168.1.10", 1}, {"ip", "", 1}, {"ip", "192.168.1", 0}, {"ip", "192.168.1.256", 0}, {"ip", "1.2.3.4x", 0},
    {"ip", "0.0.0.0", 0}, {"wys_cyfr", "4", 0}, {"wys_cyfr", "8", 0}, {"prog_niski", "", 1}, {"prog_niski", "49", 0}, {"prog_niski", "50", 1},
    {"prog_niski", "120", 1}, {"prog_niski", "121", 0}, {"prog_wysoki", "159", 0}, {"prog_wysoki", "160", 1}, {"prog_wysoki", "381", 0},
    {"odstep_s", "29", 0}, {"odstep_s", "121", 0}, {"skala_od", "49", 0}, {"skala_do", "401", 0}, {"haslo", "krotkie", 0}, {"haslo", "", 1},
    {"ssid", "a\nb", 0}, {"nieznane", "1", 0}, {"jasnosc", "7 ", 0}, {"jasnosc", "99999999999", 0}};
  for (auto& p : P) { bool ok = ustawPole(u, p.n, p.w); if (ok != p.ok) printf("%s=%s\n", p.n, p.w); SPR(ok == p.ok); }
  u = Ustawienia();
  ustawPole(u, "ssid", "Dom = \"test\" \xC5\x81"); ustawPole(u, "haslo", "ha=slo;123"); ustawPole(u, "ip", "10.0.0.7");
  ustawPole(u, "prog_niski", "70"); ustawPole(u, "skala_wlasna", "1"); ustawPole(u, "odstep_s", "120");
  char b[512], k[512];
  size_t n = zapiszTekst(u, b, sizeof b);
  SPR(n > 0);
  memcpy(k, b, sizeof b);
  SPR(wczytajTekst(w, k) && !strcmp(w.ssid, u.ssid) && !strcmp(w.haslo, u.haslo) && w.ip[3] == 7 && w.prog_niski == 70 && w.prog_wysoki == 0 && w.odstep_s == 120);
  for (size_t i = 0; i < n - 1; i += 3) { memcpy(k, b, sizeof b); k[i] ^= 1; bool ok = wczytajTekst(w, k); SPR(!ok && !w.ssid[0] && w.jasnosc == 4); }
  for (size_t i = 0; i < n - 1; i += 5) { memcpy(k, b, sizeof b); k[i] = 0; if (i < n - 9) SPR(!wczytajTekst(w, k)); }
  Ustawienia max; memset(max.ssid, 'x', 32); memset(max.haslo, 'y', 64); ustawPole(max, "ip", "192.168.100.200");
  SPR(zapiszTekst(max, b, sizeof b) > 0);
  u.skala_od = 100; u.skala_do = 139; SPR(!skalaPoprawna(u)); u.skala_do = 140; SPR(skalaPoprawna(u));
}

static void pokaz(const char* opis, Rdzen& r) {
  Obraz o; r.rysuj(o);
  printf("%s\n", opis);
  for (int y = 0; y < 8; y++) { for (int x = 0; x < 32; x++) { if (x == 24) printf(" | "); printf("%s", (o[y] >> (31 - x)) & 1 ? "#" : "."); } printf("\n"); }
  printf("\n");
}

int main(int argc, char**) {
  if (argc > 1) {
    const char* w[] = {"150,150", "105,100", "238,226", "400,360", "97,100", "64,75", "79,120"};
    for (auto v : w) { Stanowisko s; s.podaj(v); s.idz(120000); pokaz(v, s.r); }
    for (int h = 5; h <= 6; h++) for (auto v : {"123,123", "456,456", "789,789", "250,250", "367,367", "389,389", "140,140"}) { Stanowisko s; Obraz o = {0}; (void)s; cyfry(o, atoi(v), h); printf("%d/%s\n", h, v); for (int y = 1; y < 8; y++) { for (int x = 0; x < 24; x++) printf("%s", (o[y] >> (31 - x)) & 1 ? "#" : "."); printf("\n"); } }
    { Stanowisko s; s.r.u.modul4 = M4_WYKRES; s.r.u.skala_wlasna = true; s.podaj("150,148,145,-,139,130,110,90"); s.idz(200000); pokaz("wykres 80-200", s.r); }
    { Stanowisko s; s.podaj("150,150", "NoGoodData"); Obraz o; s.r.rysuj(o); s.idz(1700); pokaz("ZLE DANE", s.r); }
    { Stanowisko s; s.podaj("L,60", "Low"); Obraz o; s.r.rysuj(o); s.idz(1700); pokaz("ZA NISKO", s.r); }
    return 0;
  }
  ramki(); wykresIStrzalka(); pasek(); odpytywanie(); opoznionePomiary(); staryIBledy(); cyfryMieszczaSie(); alarmy(); przepelnienie(); ustawienia();
  printf("Sprawdzen: %d, bledow: %d\n", ile, bledy);
  return bledy != 0;
}
