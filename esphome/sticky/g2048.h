#pragma once
// reTerminal Sticky – 2048 (4.12.2026). Dołączane przez `esphome: includes:` w sticky.yaml.
// Plansza 4 × 4, pole = wiersz * 4 + kolumna. Przesunięcie: 0 = w lewo, 1 = w prawo, 2 = w górę, 3 = w dół.
// Stan gry w pamięci RTC – przetrwa głęboki sen (rekord trzyma firmware w globalu z restore_value).
#include "esp_random.h"
#include <cstdint>
#include <cstring>

RTC_DATA_ATTR static uint32_t g_p[16] = {0};
RTC_DATA_ATTR static uint32_t g_wynik = 0;
RTC_DATA_ATTR static int g_jest = 0;          // gra założona
RTC_DATA_ATTR static int g_stan = 0;          // 1 = gra, 2 = właśnie 2048 (można grać dalej), 3 = brak ruchów
RTC_DATA_ATTR static int g_bylo2048 = 0;      // 2048 już było – drugi raz bez komunikatu
RTC_DATA_ATTR static int g_nowy = -1;         // pole z nowym kafelkiem (oznaczone)
RTC_DATA_ATTR static uint32_t g_cof[16] = {0};  // cofanie jednego ruchu
RTC_DATA_ATTR static uint32_t g_cof_wynik = 0;
RTC_DATA_ATTR static int g_moze_cof = 0;
RTC_DATA_ATTR static int g_ruchy = 0;

inline void g_dodaj() {
  int wolne[16], n = 0;
  for (int i = 0; i < 16; i++) if (!g_p[i]) wolne[n++] = i;
  if (!n) { g_nowy = -1; return; }
  int i = wolne[esp_random() % n];
  g_p[i] = (esp_random() % 10) ? 2 : 4;
  g_nowy = i;
}

inline void g_nowa() {
  memset(g_p, 0, sizeof(g_p));
  g_wynik = 0;
  g_jest = 1;
  g_stan = 1;
  g_bylo2048 = 0;
  g_moze_cof = 0;
  g_ruchy = 0;
  g_dodaj();
  g_dodaj();
}

inline void g_przygotuj() {
  if (!g_jest) g_nowa();
}

// Indeks k-tego pola linii `l` patrząc w kierunku przesunięcia (k = 0 – pole, do którego kafelki się zsuwają)
inline int g_idx(int kier, int l, int k) {
  switch (kier) {
    case 0: return l * 4 + k;           // w lewo
    case 1: return l * 4 + 3 - k;       // w prawo
    case 2: return k * 4 + l;           // w górę
    default: return (3 - k) * 4 + l;    // w dół
  }
}

inline bool g_mozna() {
  for (int i = 0; i < 16; i++) {
    if (!g_p[i]) return true;
    if (i % 4 < 3 && g_p[i] == g_p[i + 1]) return true;
    if (i < 12 && g_p[i] == g_p[i + 4]) return true;
  }
  return false;
}

// Przesunięcie. Zwraca true, gdy coś się zmieniło (wtedy dochodzi nowy kafelek).
inline bool g_ruch(int kier) {
  if (!g_jest || g_stan == 3) return false;
  uint32_t przed[16];
  memcpy(przed, g_p, sizeof(g_p));
  uint32_t wynik_przed = g_wynik;
  bool zmiana = false;
  for (int l = 0; l < 4; l++) {
    uint32_t v[4], out[4] = {0, 0, 0, 0};
    int n = 0;
    for (int k = 0; k < 4; k++) { uint32_t x = g_p[g_idx(kier, l, k)]; if (x) v[n++] = x; }
    int m = 0;
    for (int k = 0; k < n; k++) {
      if (k + 1 < n && v[k] == v[k + 1]) { out[m++] = v[k] * 2; g_wynik += v[k] * 2; k++; }
      else out[m++] = v[k];
    }
    for (int k = 0; k < 4; k++) {
      int i = g_idx(kier, l, k);
      if (g_p[i] != out[k]) zmiana = true;
      g_p[i] = out[k];
    }
  }
  if (!zmiana) return false;
  memcpy(g_cof, przed, sizeof(g_cof));
  g_cof_wynik = wynik_przed;
  g_moze_cof = 1;
  g_ruchy++;
  g_dodaj();
  g_stan = 1;
  if (!g_bylo2048)
    for (int i = 0; i < 16; i++)
      if (g_p[i] >= 2048) { g_stan = 2; g_bylo2048 = 1; break; }
  if (!g_mozna()) g_stan = 3;
  return true;
}

inline bool g_cofnij() {
  if (!g_moze_cof) return false;
  memcpy(g_p, g_cof, sizeof(g_p));
  g_wynik = g_cof_wynik;
  g_moze_cof = 0;
  g_nowy = -1;
  g_stan = 1;
  return true;
}

inline uint32_t g_max() {
  uint32_t m = 0;
  for (int i = 0; i < 16; i++) if (g_p[i] > m) m = g_p[i];
  return m;
}
