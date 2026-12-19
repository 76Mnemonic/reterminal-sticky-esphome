#pragma once
// reTerminal Sticky – Reversi z komputerem (4.12.2026). Dołączane przez `esphome: includes:` w sticky.yaml.
// Plansza 8 × 8, pole = wiersz * 8 + kolumna (wiersz 0 = „1” u góry, kolumna 0 = „a”).
// Gracz ma czarne (1) i zaczyna, komputer białe (-1). Silnik: negamax z cięciami alfa-beta,
// ocena = wagi pól (rogi!) + ruchliwość, na końcu gry liczba pionów; pogłębianie iteracyjne z limitem czasu.
// Stan gry w pamięci RTC – przetrwa głęboki sen (nie przetrwa wyłączenia / wgrania firmware).
#include "esp_random.h"
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

static const int RV_N = 64;
RTC_DATA_ATTR static int8_t rv_b[RV_N] = {0};
RTC_DATA_ATTR static int rv_jest = 0;           // gra założona
RTC_DATA_ATTR static int rv_stan = 0;           // 0 = ruch gracza, 1 = ruch komputera, 2 = koniec gry
RTC_DATA_ATTR static int rv_poziom = 1;         // 0 łatwy, 1 średni, 2 trudny
RTC_DATA_ATTR static int rv_ost = -1;           // ostatni ruch komputera
RTC_DATA_ATTR static char rv_kom[80] = {0};     // opis ostatniej tury
RTC_DATA_ATTR static int8_t rv_hist[8][RV_N] = {};   // cofanie: plansza przed ruchem gracza
RTC_DATA_ATTR static int rv_nh = 0;

static const int RV_DR[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
static const int RV_DC[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
static const int RV_W[RV_N] = {
    100, -20, 10, 5, 5, 10, -20, 100,
    -20, -50, -2, -2, -2, -2, -50, -20,
    10, -2, 1, 1, 1, 1, -2, 10,
    5, -2, 1, 0, 0, 1, -2, 5,
    5, -2, 1, 0, 0, 1, -2, 5,
    10, -2, 1, 1, 1, 1, -2, 10,
    -20, -50, -2, -2, -2, -2, -50, -20,
    100, -20, 10, 5, 5, 10, -20, 100};

// Ile pionów przejmie ruch `kto` na pole sq (0 = ruch niedozwolony); z `wykonaj` – wykonuje ruch
inline int rv_przejmij(int8_t *b, int sq, int kto, bool wykonaj) {
  if (b[sq]) return 0;
  int r = sq / 8, c = sq % 8, suma = 0;
  for (int d = 0; d < 8; d++) {
    int rr = r + RV_DR[d], cc = c + RV_DC[d], n = 0;
    while (rr >= 0 && rr < 8 && cc >= 0 && cc < 8 && b[rr * 8 + cc] == -kto) { rr += RV_DR[d]; cc += RV_DC[d]; n++; }
    if (n == 0 || rr < 0 || rr >= 8 || cc < 0 || cc >= 8 || b[rr * 8 + cc] != kto) continue;
    suma += n;
    if (wykonaj)
      for (int k = 1; k <= n; k++) b[(r + RV_DR[d] * k) * 8 + c + RV_DC[d] * k] = kto;
  }
  if (wykonaj && suma) b[sq] = kto;
  return suma;
}

inline int rv_ruchy(const int8_t *b, int kto, int8_t *m) {
  int n = 0;
  for (int sq = 0; sq < RV_N; sq++)
    if (!b[sq] && rv_przejmij(const_cast<int8_t *>(b), sq, kto, false)) m[n++] = sq;
  return n;
}

inline int rv_licz(const int8_t *b, int kto) {
  int n = 0;
  for (int i = 0; i < RV_N; i++) if (b[i] == kto) n++;
  return n;
}

inline void rv_nazwa(int sq, char *s) { s[0] = 'a' + sq % 8; s[1] = '1' + sq / 8; s[2] = 0; }

// ---- silnik ----
static uint32_t rv_koniec_ms = 0;
static bool rv_stop = false;
static uint32_t rv_wezly = 0;

inline int rv_ocena(const int8_t *b, int kto) {
  int s = 0;
  for (int i = 0; i < RV_N; i++) s += RV_W[i] * b[i];
  // Pola przy zajętym rogu przestają być złe
  static const int ROG[4] = {0, 7, 56, 63};
  static const int OBOK[4][3] = {{1, 8, 9}, {6, 15, 14}, {57, 48, 49}, {62, 55, 54}};
  for (int k = 0; k < 4; k++)
    if (b[ROG[k]])
      for (int j = 0; j < 3; j++) s -= RV_W[OBOK[k][j]] * b[OBOK[k][j]];
  int8_t m[32];
  s += 4 * (rv_ruchy(b, 1, m) - rv_ruchy(b, -1, m));
  return s * kto;
}

inline int rv_negamax(const int8_t *b, int kto, int gl, int alfa, int beta) {
  if ((++rv_wezly & 255) == 0) {
    esphome::App.feed_wdt();
    if (millis() > rv_koniec_ms) rv_stop = true;
  }
  if (rv_stop) return 0;
  int8_t m[32];
  int n = rv_ruchy(b, kto, m);
  if (n == 0) {
    int8_t m2[32];
    if (rv_ruchy(b, -kto, m2) == 0) {
      int r = rv_licz(b, kto) - rv_licz(b, -kto);
      return r > 0 ? 10000 + r : (r < 0 ? -10000 + r : 0);
    }
    if (gl == 0) return rv_ocena(b, kto);
    return -rv_negamax(b, -kto, gl - 1, -beta, -alfa);
  }
  if (gl == 0) return rv_ocena(b, kto);
  int best = -100000;
  for (int k = 0; k < n; k++) {
    int8_t c[RV_N];
    memcpy(c, b, RV_N);
    rv_przejmij(c, m[k], kto, true);
    int v = -rv_negamax(c, -kto, gl - 1, -beta, -alfa);
    if (rv_stop) return 0;
    if (v > best) best = v;
    if (v > alfa) alfa = v;
    if (alfa >= beta) break;
  }
  return best;
}

// Wybór ruchu komputera (białe, -1); -1 = brak ruchu
inline int rv_wybierz() {
  int8_t m[32];
  int n = rv_ruchy(rv_b, -1, m);
  if (n == 0) return -1;
  if (n == 1) return m[0];
  int poz = rv_poziom % 3;
  if (poz == 0 && (esp_random() % 100) < 35) return m[esp_random() % n];   // łatwy: czasem losowo
  int maxgl = poz == 0 ? 1 : (poz == 1 ? 3 : 10);
  rv_koniec_ms = millis() + (poz == 2 ? 3000 : 1500);
  rv_stop = false;
  rv_wezly = 0;
  int wynik = m[0];
  for (int gl = 1; gl <= maxgl; gl++) {
    int best = -100000, bm = m[0];
    for (int k = 0; k < n; k++) {
      int8_t c[RV_N];
      memcpy(c, rv_b, RV_N);
      rv_przejmij(c, m[k], -1, true);
      int v = -rv_negamax(c, 1, gl - 1, -100000, 100000);
      if (rv_stop) break;
      if (v > best || (v == best && (esp_random() & 1))) { best = v; bm = m[k]; }
    }
    if (rv_stop) break;
    wynik = bm;
    // Najlepszy ruch na początek listy (szybsze cięcia w kolejnej iteracji)
    for (int k = 0; k < n; k++) if (m[k] == bm) { m[k] = m[0]; m[0] = bm; break; }
  }
  return wynik;
}

inline void rv_wynik() {
  int ja = rv_licz(rv_b, 1), ko = rv_licz(rv_b, -1);
  rv_stan = 2;
  if (ja > ko) snprintf(rv_kom, sizeof(rv_kom), "Koniec – wygrałeś %d:%d!", ja, ko);
  else if (ko > ja) snprintf(rv_kom, sizeof(rv_kom), "Koniec – wygrał komputer %d:%d", ko, ja);
  else snprintf(rv_kom, sizeof(rv_kom), "Koniec – remis %d:%d", ja, ko);
}

inline void rv_nowa() {
  memset(rv_b, 0, sizeof(rv_b));
  rv_b[27] = -1; rv_b[36] = -1;   // d4, e5 – białe
  rv_b[28] = 1;  rv_b[35] = 1;    // e4, d5 – czarne
  rv_jest = 1;
  rv_stan = 0;
  rv_ost = -1;
  rv_nh = 0;
  snprintf(rv_kom, sizeof(rv_kom), "Grasz czarnymi – dotknij pole z kropką");
}

inline void rv_przygotuj() {
  if (!rv_jest) rv_nowa();
}

// Ruch gracza na pole sq. Zwraca true, gdy ruch był dozwolony.
inline bool rv_ruch(int sq) {
  if (rv_stan != 0 || sq < 0 || sq >= RV_N) return false;
  if (!rv_przejmij(rv_b, sq, 1, false)) return false;
  if (rv_nh >= 8) { memmove(rv_hist[0], rv_hist[1], 7 * RV_N); rv_nh = 7; }
  memcpy(rv_hist[rv_nh++], rv_b, RV_N);
  int n = rv_przejmij(rv_b, sq, 1, true);
  char s[3];
  rv_nazwa(sq, s);
  int8_t m[32];
  if (rv_ruchy(rv_b, -1, m)) {
    rv_stan = 1;
    snprintf(rv_kom, sizeof(rv_kom), "Ty: %s, przejęte %d. Komputer myśli…", s, n);
  } else if (rv_ruchy(rv_b, 1, m)) {
    snprintf(rv_kom, sizeof(rv_kom), "Ty: %s (+%d). Komputer nie ma ruchu – grasz dalej", s, n);
  } else {
    rv_wynik();
  }
  return true;
}

// Ruch komputera (wywołuje skrypt reversi_ai). Gdy gracz nie ma ruchu, komputer gra dalej.
inline void rv_komputer() {
  if (rv_stan != 1) return;
  std::string opis = "Komputer:";
  int8_t m[32];
  for (int t = 0; t < 30; t++) {
    int sq = rv_wybierz();
    if (sq < 0) break;
    int n = rv_przejmij(rv_b, sq, -1, true);
    rv_ost = sq;
    char s[3];
    rv_nazwa(sq, s);
    char k[24];
    snprintf(k, sizeof(k), "%s %s (+%d)", t ? "," : "", s, n);
    opis += k;
    if (rv_ruchy(rv_b, 1, m)) { rv_stan = 0; snprintf(rv_kom, sizeof(rv_kom), "%s", opis.c_str()); return; }
    if (!rv_ruchy(rv_b, -1, m)) { rv_wynik(); return; }
    opis += t ? "" : " – nie masz ruchu";
  }
  if (!rv_ruchy(rv_b, 1, m) && !rv_ruchy(rv_b, -1, m)) { rv_wynik(); return; }
  rv_stan = 0;
  snprintf(rv_kom, sizeof(rv_kom), "%s", opis.c_str());
}

inline bool rv_cofnij() {
  if (rv_stan == 1 || rv_nh == 0) return false;
  memcpy(rv_b, rv_hist[--rv_nh], RV_N);
  rv_stan = 0;
  rv_ost = -1;
  snprintf(rv_kom, sizeof(rv_kom), "Cofnięto twój ruch");
  return true;
}
