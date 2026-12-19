#pragma once
// reTerminal Sticky – Sudoku (4.12.2026). Dołączane przez `esphome: includes:` w sticky.yaml.
// Plansza 9 × 9, pole = wiersz * 9 + kolumna. Zadanie generowane na Sticky: losowe przekształcenie
// wzorcowego rozwiązania, potem usuwanie cyfr, dopóki rozwiązanie zostaje jedyne.
// Stan gry w pamięci RTC – przetrwa głęboki sen (nie przetrwa wyłączenia / wgrania firmware).
#include "esp_random.h"
#include "esphome/core/application.h"
#include <cstdint>
#include <cstring>

static const int SD_N = 81;
static const int SD_USUN[3] = {42, 50, 56};   // łatwy / średni / trudny – ile cyfr usunąć (o ile zostaje jedno rozwiązanie)
struct SdRuch { uint8_t i, v; uint16_t n; };
RTC_DATA_ATTR static uint8_t sd_roz[SD_N] = {0};    // rozwiązanie
RTC_DATA_ATTR static uint8_t sd_p[SD_N] = {0};      // cyfry na planszy (0 = puste)
RTC_DATA_ATTR static uint8_t sd_dane[SD_N] = {0};   // 1 = cyfra z zadania (nie da się zmienić)
RTC_DATA_ATTR static uint16_t sd_not[SD_N] = {0};   // notatki: bit v = kandydat v
RTC_DATA_ATTR static int sd_stan = 0;               // 0 = brak gry, 1 = gra, 2 = rozwiązane
RTC_DATA_ATTR static int sd_poziom = 1;             // poziom następnej gry
RTC_DATA_ATTR static int sd_lv = 1;                 // poziom bieżącej gry
RTC_DATA_ATTR static int sd_wyb = -1;               // zaznaczone pole
RTC_DATA_ATTR static int sd_notatki = 0;            // 1 = cyfry idą do notatek
RTC_DATA_ATTR static int sd_spr = 0;                // 1 = pokaż błędy (po „Sprawdź”, do następnego ruchu)
RTC_DATA_ATTR static uint32_t sd_t0 = 0;            // start gry (epoch z zegara RTC)
RTC_DATA_ATTR static uint32_t sd_czas = 0;          // czas rozwiązania w sekundach
RTC_DATA_ATTR static SdRuch sd_hist[40] = {};          // cofanie: pole, poprzednia cyfra i notatki
RTC_DATA_ATTR static int sd_nh = 0;

inline bool sd_moze(const uint8_t *g, int i, int v) {
  int r = i / 9, c = i % 9, br = r / 3 * 3, bc = c / 3 * 3;
  for (int k = 0; k < 9; k++) {
    if (k != c && g[r * 9 + k] == v) return false;
    if (k != r && g[k * 9 + c] == v) return false;
    int j = (br + k / 3) * 9 + bc + k % 3;
    if (j != i && g[j] == v) return false;
  }
  return true;
}

// Liczba rozwiązań (najwyżej `limit`). Za każdym razem pole z najmniejszą liczbą kandydatów.
inline int sd_licz(uint8_t *g, int limit) {
  int best = -1, bestn = 10;
  uint16_t bestm = 0;
  for (int i = 0; i < SD_N; i++) {
    if (g[i]) continue;
    uint16_t m = 0;
    int n = 0;
    for (int v = 1; v <= 9; v++)
      if (sd_moze(g, i, v)) { m |= 1 << v; n++; }
    if (n == 0) return 0;
    if (n < bestn) { bestn = n; best = i; bestm = m; if (n == 1) break; }
  }
  if (best < 0) return 1;
  int s = 0;
  for (int v = 1; v <= 9 && s < limit; v++) {
    if (!(bestm & (1 << v))) continue;
    g[best] = v;
    s += sd_licz(g, limit - s);
    g[best] = 0;
  }
  return s;
}

template <typename T> inline void sd_tasuj(T *a, int n) {
  for (int i = n - 1; i > 0; i--) {
    int j = esp_random() % (i + 1);
    T t = a[i]; a[i] = a[j]; a[j] = t;
  }
}

// Kolejność 9 wierszy (albo kolumn): pasy 3 × 3 i wiersze w pasach losowo
inline void sd_kolejnosc(int *o) {
  int pas[3] = {0, 1, 2};
  sd_tasuj(pas, 3);
  for (int p = 0; p < 3; p++) {
    int w[3] = {0, 1, 2};
    sd_tasuj(w, 3);
    for (int k = 0; k < 3; k++) o[p * 3 + k] = pas[p] * 3 + w[k];
  }
}

inline void sd_nowa(uint32_t teraz) {
  // Rozwiązanie: wzorzec (r * 3 + r / 3 + c) % 9 po zamianie cyfr, wierszy, kolumn i ewentualnej transpozycji
  uint8_t cyf[9];
  for (int k = 0; k < 9; k++) cyf[k] = k + 1;
  sd_tasuj(cyf, 9);
  int wr[9], kl[9];
  sd_kolejnosc(wr);
  sd_kolejnosc(kl);
  bool tr = esp_random() & 1;
  for (int r = 0; r < 9; r++)
    for (int c = 0; c < 9; c++) {
      int rr = wr[r], cc = kl[c];
      if (tr) { int t = rr; rr = cc; cc = t; }
      sd_roz[r * 9 + c] = cyf[(rr * 3 + rr / 3 + cc) % 9];
    }
  // Zadanie: usuwanie cyfr w losowej kolejności, dopóki rozwiązanie jest jedyne
  memcpy(sd_p, sd_roz, SD_N);
  int ord[SD_N];
  for (int i = 0; i < SD_N; i++) ord[i] = i;
  sd_tasuj(ord, SD_N);
  sd_lv = sd_poziom % 3;
  int cel = SD_USUN[sd_lv], usun = 0;
  for (int k = 0; k < SD_N && usun < cel; k++) {
    int i = ord[k];
    uint8_t v = sd_p[i];
    sd_p[i] = 0;
    if (sd_licz(sd_p, 2) == 1) usun++;
    else sd_p[i] = v;
    esphome::App.feed_wdt();
  }
  for (int i = 0; i < SD_N; i++) { sd_dane[i] = sd_p[i] ? 1 : 0; sd_not[i] = 0; }
  sd_stan = 1;
  sd_wyb = -1;
  sd_notatki = 0;
  sd_spr = 0;
  sd_nh = 0;
  sd_t0 = teraz;
  sd_czas = 0;
}

// Wejście do gry: pierwsza gra po starcie Sticky = nowe zadanie
inline void sd_przygotuj(uint32_t teraz) {
  if (sd_stan == 0) sd_nowa(teraz);
}

inline int sd_puste() {
  int n = 0;
  for (int i = 0; i < SD_N; i++) if (!sd_p[i]) n++;
  return n;
}

inline int sd_ile(int v) {
  int n = 0;
  for (int i = 0; i < SD_N; i++) if (sd_p[i] == v) n++;
  return n;
}

inline int sd_bledy() {
  int n = 0;
  for (int i = 0; i < SD_N; i++) if (sd_p[i] && sd_p[i] != sd_roz[i]) n++;
  return n;
}

// Cyfra łamie zasady (ta sama w wierszu, kolumnie albo kwadracie)
inline bool sd_konflikt(int i) { return sd_p[i] && !sd_moze(sd_p, i, sd_p[i]); }

inline void sd_zapisz(int i) {
  if (sd_nh >= 40) { memmove(sd_hist, sd_hist + 1, 39 * sizeof(SdRuch)); sd_nh = 39; }
  sd_hist[sd_nh].i = i;
  sd_hist[sd_nh].v = sd_p[i];
  sd_hist[sd_nh].n = sd_not[i];
  sd_nh++;
}

// Cyfra v (1–9) w zaznaczone pole, 0 = gumka (cyfra i notatki). Ta sama cyfra drugi raz = wyczyść.
// Zwraca true, gdy coś się zmieniło.
inline bool sd_wpisz(int v, uint32_t teraz) {
  if (sd_stan != 1 || sd_wyb < 0 || sd_wyb >= SD_N || sd_dane[sd_wyb]) return false;
  int i = sd_wyb;
  if (sd_notatki && v) {
    if (sd_p[i]) return false;
    sd_zapisz(i);
    sd_not[i] ^= 1 << v;
  } else {
    if (v && sd_p[i] == v) v = 0;
    if (!v && !sd_p[i] && !sd_not[i]) return false;
    sd_zapisz(i);
    sd_p[i] = v;
    sd_not[i] = 0;
    if (v) {
      // Wpisana cyfra znika z notatek w tym samym wierszu, kolumnie i kwadracie
      int r = i / 9, c = i % 9, br = r / 3 * 3, bc = c / 3 * 3;
      for (int k = 0; k < 9; k++) {
        sd_not[r * 9 + k] &= ~(1 << v);
        sd_not[k * 9 + c] &= ~(1 << v);
        sd_not[(br + k / 3) * 9 + bc + k % 3] &= ~(1 << v);
      }
    }
  }
  sd_spr = 0;
  if (sd_puste() == 0 && sd_bledy() == 0) {
    sd_stan = 2;
    sd_wyb = -1;
    sd_czas = (sd_t0 && teraz > sd_t0) ? teraz - sd_t0 : 0;
  }
  return true;
}

inline bool sd_cofnij() {
  if (sd_stan != 1 || sd_nh == 0) return false;
  SdRuch r = sd_hist[--sd_nh];
  sd_p[r.i] = r.v;
  sd_not[r.i] = r.n;
  sd_wyb = r.i;
  sd_spr = 0;
  return true;
}
