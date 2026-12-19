#pragma once
// reTerminal Sticky – szachy z komputerem (3.12.2026). Dołączane przez `esphome: includes:` w sticky.yaml.
// Gracz gra białymi (na dole). Pełne zasady: roszady, bicie w przelocie, promocja (zawsze hetman),
// mat i pat (remis też przy samych królach). Silnik: negamax z cięciami alfa-beta, porządkowanie bić
// (MVV-LVA), przeszukiwanie bić na końcu (quiescence), pogłębianie iteracyjne z limitem czasu.
// Stan gry w pamięci RTC – przetrwa głęboki sen (nie przetrwa wyłączenia / wgrania firmware).
#include "esp_random.h"
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

enum { SZ_P = 1, SZ_N, SZ_B, SZ_R, SZ_Q, SZ_K };   // pionek, skoczek, goniec, wieża, hetman, król
// Pole = rząd * 8 + kolumna, rząd 0 = pierwsza linia (białe). Figury białe dodatnie, czarne ujemne.
struct SzPoz {
  int8_t b[64];
  int8_t s;      // strona na ruchu: 1 = białe, -1 = czarne
  uint8_t ro;    // roszady: 1 = białe krótka, 2 = białe długa, 4 = czarne krótka, 8 = czarne długa
  int8_t ep;     // pole bicia w przelocie albo -1
};
struct SzRuch {
  uint8_t z, na;
  int8_t pr;     // promocja (SZ_Q) albo 0
  uint8_t fl;    // 1 = bicie w przelocie, 2 = roszada
};

// Stan: -1 = jeszcze nie grano, 0 = ruch gracza, 1 = komputer myśli, 2 = wygrana, 3 = przegrana, 4 = remis
RTC_DATA_ATTR static SzPoz sz_poz;
RTC_DATA_ATTR static SzPoz sz_hist[8];      // pozycje przed ruchami gracza (Cofnij)
RTC_DATA_ATTR static int sz_nhist = 0;
RTC_DATA_ATTR static int sz_stan = -1;
RTC_DATA_ATTR static int sz_poziom = 1;     // 0 = łatwy, 1 = średni, 2 = trudny
RTC_DATA_ATTR static int sz_wyb = -1;       // zaznaczona figura gracza
RTC_DATA_ATTR static int sz_ost_z = -1, sz_ost_na = -1;   // ostatni ruch komputera
RTC_DATA_ATTR static char sz_gr[12] = {0};  // ostatni ruch gracza, np. „e2-e4”
RTC_DATA_ATTR static char sz_ko[12] = {0};  // ostatni ruch komputera

static const int8_t SZ_NDR[8] = {2, 2, 1, 1, -1, -1, -2, -2}, SZ_NDC[8] = {1, -1, 2, -2, 2, -2, 1, -1};
static const int8_t SZ_KDR[8] = {1, 1, 1, 0, 0, -1, -1, -1}, SZ_KDC[8] = {1, 0, -1, 1, -1, 1, 0, -1};
static const int8_t SZ_DR[8] = {1, -1, 0, 0, 1, 1, -1, -1}, SZ_DC[8] = {0, 0, 1, -1, 1, -1, 1, -1};   // 0–3 proste, 4–7 skosy
static const int SZ_WART[7] = {0, 100, 320, 330, 500, 900, 0};

// Czy pole sq jest atakowane przez stronę `by` (1 / -1)
inline bool sz_atak(const SzPoz &p, int sq, int by) {
  int r = sq / 8, c = sq % 8;
  int pr = r - by;
  if (pr >= 0 && pr < 8) {
    if (c > 0 && p.b[pr * 8 + c - 1] == by * SZ_P) return true;
    if (c < 7 && p.b[pr * 8 + c + 1] == by * SZ_P) return true;
  }
  for (int k = 0; k < 8; k++) {
    int rr = r + SZ_NDR[k], cc = c + SZ_NDC[k];
    if (rr >= 0 && rr < 8 && cc >= 0 && cc < 8 && p.b[rr * 8 + cc] == by * SZ_N) return true;
    rr = r + SZ_KDR[k]; cc = c + SZ_KDC[k];
    if (rr >= 0 && rr < 8 && cc >= 0 && cc < 8 && p.b[rr * 8 + cc] == by * SZ_K) return true;
  }
  for (int d = 0; d < 8; d++) {
    int rr = r + SZ_DR[d], cc = c + SZ_DC[d];
    while (rr >= 0 && rr < 8 && cc >= 0 && cc < 8) {
      int v = p.b[rr * 8 + cc];
      if (v) {
        if (v == by * SZ_Q || v == by * (d < 4 ? SZ_R : SZ_B)) return true;
        break;
      }
      rr += SZ_DR[d]; cc += SZ_DC[d];
    }
  }
  return false;
}

inline bool sz_szach(const SzPoz &p, int s) {
  for (int i = 0; i < 64; i++)
    if (p.b[i] == s * SZ_K) return sz_atak(p, i, -s);
  return false;
}

static const int SZ_MAX = 128;   // ruchów na pozycję (więcej się w praktyce nie zdarza)

// Ruchy pseudo-legalne (bez sprawdzenia, czy król zostaje w szachu); tylko_bicia = bicia i promocje
inline int sz_generuj(const SzPoz &p, SzRuch *m, bool tylko_bicia) {
  int n = 0, s = p.s;
  auto dodaj = [&](int z, int na, int8_t pr, uint8_t fl) {
    if (n < SZ_MAX) m[n++] = {(uint8_t) z, (uint8_t) na, pr, fl};
  };
  for (int z = 0; z < 64; z++) {
    int v = p.b[z] * s;
    if (v <= 0) continue;
    int r = z / 8, c = z % 8;
    if (v == SZ_P) {
      int r1 = r + s, ostatni = s > 0 ? 7 : 0;
      if (r1 < 0 || r1 > 7) continue;
      if (!p.b[r1 * 8 + c]) {
        if (r1 == ostatni) dodaj(z, r1 * 8 + c, SZ_Q, 0);
        else if (!tylko_bicia) {
          dodaj(z, r1 * 8 + c, 0, 0);
          int r2 = r + 2 * s;
          if (r == (s > 0 ? 1 : 6) && !p.b[r2 * 8 + c]) dodaj(z, r2 * 8 + c, 0, 0);
        }
      }
      for (int dc = -1; dc <= 1; dc += 2) {
        int cc = c + dc;
        if (cc < 0 || cc > 7) continue;
        int t = r1 * 8 + cc;
        if (p.b[t] * s < 0) dodaj(z, t, r1 == ostatni ? SZ_Q : 0, 0);
        else if (t == p.ep) dodaj(z, t, 0, 1);
      }
    } else if (v == SZ_N || v == SZ_K) {
      const int8_t *DR = v == SZ_N ? SZ_NDR : SZ_KDR, *DC = v == SZ_N ? SZ_NDC : SZ_KDC;
      for (int k = 0; k < 8; k++) {
        int rr = r + DR[k], cc = c + DC[k];
        if (rr < 0 || rr > 7 || cc < 0 || cc > 7) continue;
        int t = rr * 8 + cc;
        if (p.b[t] * s > 0 || (tylko_bicia && !p.b[t])) continue;
        dodaj(z, t, 0, 0);
      }
      if (v == SZ_K && !tylko_bicia) {
        if (s > 0 && z == 4 && !sz_atak(p, 4, -1)) {
          if ((p.ro & 1) && !p.b[5] && !p.b[6] && p.b[7] == SZ_R && !sz_atak(p, 5, -1) && !sz_atak(p, 6, -1)) dodaj(4, 6, 0, 2);
          if ((p.ro & 2) && !p.b[3] && !p.b[2] && !p.b[1] && p.b[0] == SZ_R && !sz_atak(p, 3, -1) && !sz_atak(p, 2, -1)) dodaj(4, 2, 0, 2);
        }
        if (s < 0 && z == 60 && !sz_atak(p, 60, 1)) {
          if ((p.ro & 4) && !p.b[61] && !p.b[62] && p.b[63] == -SZ_R && !sz_atak(p, 61, 1) && !sz_atak(p, 62, 1)) dodaj(60, 62, 0, 2);
          if ((p.ro & 8) && !p.b[59] && !p.b[58] && !p.b[57] && p.b[56] == -SZ_R && !sz_atak(p, 59, 1) && !sz_atak(p, 58, 1)) dodaj(60, 58, 0, 2);
        }
      }
    } else {
      int d0 = v == SZ_B ? 4 : 0, d1 = v == SZ_R ? 4 : 8;
      for (int d = d0; d < d1; d++) {
        int rr = r + SZ_DR[d], cc = c + SZ_DC[d];
        while (rr >= 0 && rr < 8 && cc >= 0 && cc < 8) {
          int t = rr * 8 + cc;
          if (p.b[t] * s > 0) break;
          if (p.b[t]) { dodaj(z, t, 0, 0); break; }
          if (!tylko_bicia) dodaj(z, t, 0, 0);
          rr += SZ_DR[d]; cc += SZ_DC[d];
        }
      }
    }
  }
  return n;
}

inline void sz_wykonaj(SzPoz &p, const SzRuch &m) {
  int8_t v = p.b[m.z];
  int s = p.s;
  p.b[m.na] = m.pr ? (int8_t) (s * m.pr) : v;
  p.b[m.z] = 0;
  if (m.fl == 1) p.b[m.na - 8 * s] = 0;
  if (m.fl == 2) {
    if (m.na == m.z + 2) { p.b[m.z + 1] = p.b[m.z + 3]; p.b[m.z + 3] = 0; }
    else { p.b[m.z - 1] = p.b[m.z - 4]; p.b[m.z - 4] = 0; }
  }
  const int sq[2] = {m.z, m.na};
  for (int k = 0; k < 2; k++) {
    switch (sq[k]) {
      case 4: p.ro &= ~3; break;
      case 60: p.ro &= ~12; break;
      case 7: p.ro &= ~1; break;
      case 0: p.ro &= ~2; break;
      case 63: p.ro &= ~4; break;
      case 56: p.ro &= ~8; break;
    }
  }
  p.ep = (abs(v) == SZ_P && abs(m.na - m.z) == 16) ? (m.z + m.na) / 2 : -1;
  p.s = -s;
}

inline int sz_legalne(const SzPoz &p, SzRuch *m) {
  SzRuch t[SZ_MAX];
  int n = sz_generuj(p, t, false), k = 0;
  for (int i = 0; i < n; i++) {
    SzPoz q = p;
    sz_wykonaj(q, t[i]);
    if (!sz_szach(q, p.s)) m[k++] = t[i];
  }
  return k;
}

// Ocena z punktu widzenia strony na ruchu: materiał + położenie (centrum, postęp pionków, król)
inline int sz_ocena(const SzPoz &p) {
  int wynik = 0, hetmany = 0, figury = 0;
  for (int i = 0; i < 64; i++) {
    int a = abs(p.b[i]);
    if (a == SZ_Q) hetmany++;
    if (a >= SZ_N && a <= SZ_Q) figury += SZ_WART[a];
  }
  bool koncowka = hetmany == 0 || figury < 2600;
  for (int i = 0; i < 64; i++) {
    int v = p.b[i];
    if (!v) continue;
    int s = v > 0 ? 1 : -1, a = abs(v), r = i / 8, c = i % 8;
    int cen = (14 - abs(2 * r - 7) - abs(2 * c - 7)) / 2;   // 0 (róg) … 6 (środek)
    int rz = s > 0 ? r : 7 - r;                              // rząd liczony od własnej strony
    int x = SZ_WART[a];
    switch (a) {
      case SZ_P: x += rz * (koncowka ? 14 : 7) + ((c == 3 || c == 4) && rz >= 3 ? 12 : 0); break;
      case SZ_N: x += cen * 6 - (rz == 0 ? 10 : 0); break;
      case SZ_B: x += cen * 3 - (rz == 0 ? 8 : 0); break;
      case SZ_R: x += rz == 6 ? 15 : 0; break;
      case SZ_Q: x += cen; break;
      case SZ_K: x += koncowka ? cen * 5 : (rz == 0 ? 10 : -20) - cen * 4 + ((c <= 2 || c >= 6) && rz == 0 ? 15 : 0); break;
    }
    wynik += s * x;
  }
  return wynik * p.s;
}

static SzRuch sz_buf[32][SZ_MAX];
static uint32_t sz_wezly = 0, sz_koniec_ms = 0;
static bool sz_przerwij = false;

// Kolejność: promocje i bicia (najcenniejsza ofiara, najtańszy napastnik) na początku
inline void sz_sortuj(const SzPoz &p, SzRuch *m, int n) {
  int w[SZ_MAX];
  for (int i = 0; i < n; i++) {
    int ofiara = abs(p.b[m[i].na]);
    w[i] = (m[i].pr ? 800 : 0) + (ofiara ? 10 * SZ_WART[ofiara] - SZ_WART[abs(p.b[m[i].z])] / 10 : 0) + (m[i].fl == 1 ? 900 : 0);
  }
  for (int i = 1; i < n; i++) {
    SzRuch mr = m[i];
    int wr = w[i], j = i - 1;
    while (j >= 0 && w[j] < wr) { m[j + 1] = m[j]; w[j + 1] = w[j]; j--; }
    m[j + 1] = mr; w[j + 1] = wr;
  }
}

inline bool sz_licz_wezel() {
  if ((++sz_wezly & 255) == 0) {
    esphome::App.feed_wdt();
    if (millis() > sz_koniec_ms) sz_przerwij = true;
  }
  return sz_przerwij;
}

inline int sz_szukaj_bicia(const SzPoz &p, int a, int b, int ply, int qd) {
  if (sz_licz_wezel()) return 0;
  int stoi = sz_ocena(p);
  if (stoi >= b) return stoi;
  if (stoi > a) a = stoi;
  if (qd <= 0 || ply >= 31) return a;
  SzRuch *m = sz_buf[ply];
  int n = sz_generuj(p, m, true);
  sz_sortuj(p, m, n);
  for (int i = 0; i < n; i++) {
    SzPoz q = p;
    sz_wykonaj(q, m[i]);
    if (sz_szach(q, p.s)) continue;
    int v = -sz_szukaj_bicia(q, -b, -a, ply + 1, qd - 1);
    if (sz_przerwij) return 0;
    if (v >= b) return v;
    if (v > a) a = v;
  }
  return a;
}

inline int sz_szukaj(const SzPoz &p, int d, int a, int b, int ply) {
  if (d <= 0 || ply >= 24) return sz_szukaj_bicia(p, a, b, ply, 6);
  if (sz_licz_wezel()) return 0;
  SzRuch *m = sz_buf[ply];
  int n = sz_generuj(p, m, false);
  sz_sortuj(p, m, n);
  int najl = -100000, legalne = 0;
  for (int i = 0; i < n; i++) {
    SzPoz q = p;
    sz_wykonaj(q, m[i]);
    if (sz_szach(q, p.s)) continue;
    legalne++;
    int v = -sz_szukaj(q, d - 1, -b, -a, ply + 1);
    if (sz_przerwij) return 0;
    if (v > najl) najl = v;
    if (v > a) a = v;
    if (a >= b) break;
  }
  if (!legalne) return sz_szach(p, p.s) ? -50000 + ply : 0;
  return najl;
}

inline void sz_opis(const SzPoz &p, const SzRuch &m, char *b) {
  if (m.fl == 2) { snprintf(b, 12, m.na > m.z ? "O-O" : "O-O-O"); return; }
  bool bicie = p.b[m.na] || m.fl == 1;
  snprintf(b, 12, "%c%d%c%c%d%s", 'a' + m.z % 8, m.z / 8 + 1, bicie ? 'x' : '-', 'a' + m.na % 8, m.na / 8 + 1, m.pr ? "=H" : "");
}

// Po ruchu: mat / pat / same króle
inline void sz_sprawdz() {
  SzRuch m[SZ_MAX];
  int n = sz_legalne(sz_poz, m);
  if (n == 0) {
    if (sz_szach(sz_poz, sz_poz.s)) sz_stan = sz_poz.s > 0 ? 3 : 2;
    else sz_stan = 4;
    return;
  }
  for (int i = 0; i < 64; i++)
    if (sz_poz.b[i] && abs(sz_poz.b[i]) != SZ_K) return;
  sz_stan = 4;
}

inline void sz_nowa() {
  static const int8_t T[8] = {SZ_R, SZ_N, SZ_B, SZ_Q, SZ_K, SZ_B, SZ_N, SZ_R};
  memset(sz_poz.b, 0, 64);
  for (int c = 0; c < 8; c++) {
    sz_poz.b[c] = T[c];
    sz_poz.b[8 + c] = SZ_P;
    sz_poz.b[48 + c] = -SZ_P;
    sz_poz.b[56 + c] = -T[c];
  }
  sz_poz.s = 1;
  sz_poz.ro = 15;
  sz_poz.ep = -1;
  sz_nhist = 0;
  sz_stan = 0;
  sz_wyb = -1;
  sz_ost_z = sz_ost_na = -1;
  sz_gr[0] = sz_ko[0] = 0;
}

inline void sz_przygotuj() {
  if (sz_stan < 0) sz_nowa();
}

// Ruch gracza z pola z na pole na (jeśli dozwolony). Zwraca true, gdy wykonany.
inline bool sz_ruch_gracza(int z, int na) {
  if (sz_stan != 0) return false;
  SzRuch m[SZ_MAX];
  int n = sz_legalne(sz_poz, m);
  for (int i = 0; i < n; i++) {
    if (m[i].z != z || m[i].na != na) continue;
    if (sz_nhist == 8) { memmove(sz_hist, sz_hist + 1, sizeof(SzPoz) * 7); sz_nhist = 7; }
    sz_hist[sz_nhist++] = sz_poz;
    sz_opis(sz_poz, m[i], sz_gr);
    sz_ko[0] = 0;
    sz_wykonaj(sz_poz, m[i]);
    sz_ost_z = sz_ost_na = -1;
    sz_sprawdz();
    return true;
  }
  return false;
}

// Ruch komputera (czarne). Łatwy: 1 półruch + losowość, średni: 2, trudny: do 4 w limicie 4 s.
inline void sz_komputer() {
  SzRuch m[SZ_MAX];
  int n = sz_legalne(sz_poz, m);
  if (n == 0) { sz_sprawdz(); return; }
  int gmax = sz_poziom == 0 ? 1 : (sz_poziom == 1 ? 2 : 4);
  sz_koniec_ms = millis() + (sz_poziom == 2 ? 4000 : 2500);
  sz_przerwij = false;
  sz_wezly = 0;
  sz_sortuj(sz_poz, m, n);
  SzRuch najl = m[0];
  for (int d = 1; d <= gmax; d++) {
    // najlepszy ruch z poprzedniej głębokości sprawdzany jako pierwszy
    for (int i = 0; i < n; i++)
      if (m[i].z == najl.z && m[i].na == najl.na) { SzRuch t = m[0]; m[0] = m[i]; m[i] = t; break; }
    int a = -100000, wybor = -1000000;
    SzRuch naj_d = najl;
    bool calosc = true;
    for (int i = 0; i < n; i++) {
      SzPoz q = sz_poz;
      sz_wykonaj(q, m[i]);
      if (sz_poziom == 0) {
        // Łatwy: dokładna ocena każdego ruchu (pełne okno) + losowy dodatek do 1,2 pionka
        int v = -sz_szukaj(q, d - 1, -100000, 100000, 1);
        if (sz_przerwij) { calosc = false; break; }
        int szum = (int) (esp_random() % 120);
        if (v + szum > wybor) { wybor = v + szum; naj_d = m[i]; }
        continue;
      }
      int v = -sz_szukaj(q, d - 1, -100000, -a, 1);
      if (sz_przerwij) { calosc = false; break; }
      if (v > a) { a = v; naj_d = m[i]; }
    }
    if (!calosc && d > 1) break;   // przerwana głębokość – zostaje ruch z poprzedniej
    najl = naj_d;
    if (!calosc) break;
  }
  sz_opis(sz_poz, najl, sz_ko);
  sz_ost_z = najl.z;
  sz_ost_na = najl.na;
  sz_wykonaj(sz_poz, najl);
  sz_stan = 0;
  sz_sprawdz();
}

inline void sz_cofnij() {
  if (sz_stan == 1 || sz_nhist == 0) return;
  sz_poz = sz_hist[--sz_nhist];
  sz_stan = 0;
  sz_wyb = -1;
  sz_ost_z = sz_ost_na = -1;
  sz_gr[0] = sz_ko[0] = 0;
}

// Bilans materiału z punktu widzenia białych (w pionkach)
inline int sz_material() {
  int w = 0;
  for (int i = 0; i < 64; i++)
    if (sz_poz.b[i]) w += (sz_poz.b[i] > 0 ? 1 : -1) * SZ_WART[abs(sz_poz.b[i])];
  return w / 100;
}
