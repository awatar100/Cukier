// Klient TCP proxy na surowym lwIP. WiFiClient::connect() blokuje, a tu nic nie czeka.
#pragma once
#include <Arduino.h>
#include <IPAddress.h>
#include <lwip/tcp.h>

class KlientProxy {
 public:
  enum Stan { WOLNY, TRWA, GOTOWE, BLAD };

  bool start(const uint8_t ip[4], uint16_t port, uint32_t teraz) {
    przerwij();
    ile_ = 0;
    od_ = teraz;
    stan_ = BLAD;
    pcb_ = tcp_new();
    if (!pcb_) return false;
    tcp_arg(pcb_, this);
    tcp_err(pcb_, naBlad);
    tcp_recv(pcb_, naDane);
    ip_addr_t adres;
    IP4_ADDR(ip_2_ip4(&adres), ip[0], ip[1], ip[2], ip[3]);
    IP_SET_TYPE(&adres, IPADDR_TYPE_V4);
    stan_ = TRWA;
    if (tcp_connect(pcb_, &adres, port, naPolaczenie) != ERR_OK) { przerwij(); stan_ = BLAD; return false; }
    return true;
  }

  Stan stan(uint32_t teraz) {
    if (stan_ == TRWA && teraz - od_ > 8000) { przerwij(); stan_ = BLAD; }
    return stan_;
  }
  const char* odpowiedz() const { return bufor_; }
  void zwolnij() { przerwij(); stan_ = WOLNY; }

 private:
  tcp_pcb* pcb_ = nullptr;
  volatile Stan stan_ = WOLNY;
  char bufor_[128];
  size_t ile_ = 0;
  uint32_t od_ = 0;

  void odepnij() {
    tcp_arg(pcb_, nullptr);
    tcp_err(pcb_, nullptr);
    tcp_recv(pcb_, nullptr);
  }
  void przerwij() {
    if (!pcb_) return;
    odepnij();
    tcp_abort(pcb_);
    pcb_ = nullptr;
  }

  static err_t naPolaczenie(void* arg, tcp_pcb* pcb, err_t) {
    KlientProxy* k = (KlientProxy*)arg;
    static const char ZAPYTANIE[] = "!Dx#\r";
    if (k && (tcp_write(pcb, ZAPYTANIE, 5, 0) != ERR_OK || tcp_output(pcb) != ERR_OK)) k->od_ -= 8001;   // zamknie to stan()
    return ERR_OK;
  }
  static void naBlad(void* arg, err_t) {           // lwIP juz zwolnilo pcb
    KlientProxy* k = (KlientProxy*)arg;
    if (!k) return;
    k->pcb_ = nullptr;
    if (k->stan_ == TRWA) k->stan_ = BLAD;
  }
  static err_t naDane(void* arg, tcp_pcb* pcb, pbuf* p, err_t) {
    KlientProxy* k = (KlientProxy*)arg;
    bool koniec = !p;
    if (p) {
      tcp_recved(pcb, p->tot_len);
      for (pbuf* q = p; q && k && !koniec; q = q->next)
        for (size_t i = 0; i < q->len && !koniec; i++) {
          char c = ((const char*)q->payload)[i];
          if (c == '\r') { k->bufor_[k->ile_] = 0; k->stan_ = GOTOWE; koniec = true; }
          else if (k->ile_ + 1 >= sizeof k->bufor_) koniec = true;
          else if (c == '!' || k->ile_) k->bufor_[k->ile_++] = c;
        }
      pbuf_free(p);
    }
    if (!koniec || !k) return ERR_OK;
    if (k->stan_ == TRWA) k->stan_ = BLAD;
    k->odepnij();
    k->pcb_ = nullptr;
    if (tcp_close(pcb) == ERR_OK) return ERR_OK;
    tcp_abort(pcb);
    return ERR_ABRT;
  }
};
