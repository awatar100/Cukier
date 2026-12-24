// Cztery moduly MAX7219 8x8 na sprzetowym SPI. Wejscie danych (DIN) jest po prawej stronie.
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include "logika.h"
#include "stale.h"

class Matryca {
 public:
  void start() {
    pinMode(PIN_CS, OUTPUT);
    digitalWrite(PIN_CS, HIGH);
    SPI.begin();
    SPI.setFrequency(1000000);      // wolno: dluzsze przewody i logika 3,3 V
    ustaw();
    memset(stary_, 0, sizeof stary_);
    for (int y = 0; y < 8; y++) wyslijWiersz(y);
    wszystkie(0x0C, 1);
  }

  void jasnosc(uint8_t j) { if (j != jasnosc_) { jasnosc_ = j; wszystkie(0x0A, j); } }

  void pokaz(const Obraz o, uint32_t teraz) {
    bool odswiez = teraz - ostatnio_ > 5000;      // zaklocenie zasilania moze skasowac rejestry
    if (odswiez) { ostatnio_ = teraz; ustaw(); }
    if (!odswiez && !memcmp(o, stary_, sizeof stary_)) return;
    memcpy(stary_, o, sizeof stary_);
    for (int y = 0; y < 8; y++) wyslijWiersz(y);
    if (odswiez) wszystkie(0x0C, 1);
  }

 private:
  Obraz stary_;
  uint8_t jasnosc_ = 4;
  uint32_t ostatnio_ = 0;

  void ustaw() {
    wszystkie(0x0F, 0);             // bez trybu testowego
    wszystkie(0x09, 0);             // bez dekodera BCD
    wszystkie(0x0B, 7);             // 8 wierszy
    wszystkie(0x0A, jasnosc_);
  }

  void wszystkie(uint8_t rejestr, uint8_t w) {
    digitalWrite(PIN_CS, LOW);
    for (int i = 0; i < 4; i++) { SPI.transfer(rejestr); SPI.transfer(w); }
    digitalWrite(PIN_CS, HIGH);
  }

  bool punktObrazu(int modul, int x, int y) const { return (stary_[y] >> (31 - (modul * 8 + x))) & 1; }

  // Bajt rejestru cyfry d dla modulu liczonego od lewej.
  uint8_t bajt(int modul, int d) const {
#if TYP_MODULU == MODUL_FC16
    return stary_[d] >> (24 - 8 * modul);
#else
    uint8_t b = 0;
    for (int i = 0; i < 8; i++) {
#if TYP_MODULU == MODUL_GENERIC
      bool p = punktObrazu(modul, 7 - d, 7 - i);
#elif TYP_MODULU == MODUL_PAROLA
      bool p = punktObrazu(modul, i, d);
#else
      bool p = punktObrazu(modul, i, 7 - d);
#endif
      if (p) b |= 1 << i;
    }
    return b;
#endif
  }

  void wyslijWiersz(int d) {
    digitalWrite(PIN_CS, LOW);
    for (int m = 0; m < 4; m++) { SPI.transfer(d + 1); SPI.transfer(bajt(m, d)); }   // pierwszy wyslany trafia najdalej, czyli na lewo
    digitalWrite(PIN_CS, HIGH);
  }
};
