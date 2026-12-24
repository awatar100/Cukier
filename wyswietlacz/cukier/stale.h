// Stale do zmiany przed wgraniem programu.
#pragma once

// Haslo sieci konfiguracyjnej "Cukier-XXXX" (8-63 znaki). ZMIEN przed wgraniem.
// Mozesz tez utworzyc plik lokalne.h z wlasnym #define; plik nie trafia do repozytorium.
#if __has_include("lokalne.h")
#include "lokalne.h"
#endif
#ifndef HASLO_AP
#define HASLO_AP "zmien-to-haslo"
#endif

// Typ modulu MAX7219. Gdy obraz jest odwrocony lub obrocony, sprobuj innego.
#define MODUL_FC16 0        // najczestszy: 4 moduly na jednej plytce
#define MODUL_GENERIC 1
#define MODUL_PAROLA 2
#define MODUL_ICSTATION 3
#ifndef TYP_MODULU
#define TYP_MODULU MODUL_FC16
#endif

// Piny: DIN = D7 i CLK = D5 wynikaja ze sprzetowego SPI.
#define PIN_CS D2
#define PIN_BUZER D1
#define PIN_PRZYCISK D6

#define PORT_PROXY 1999
