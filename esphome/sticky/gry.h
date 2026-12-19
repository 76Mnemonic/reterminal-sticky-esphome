#pragma once
// reTerminal Sticky – gry (3.12.2026). Dołączane przez `esphome: includes:` w sticky.yaml.
// Stan gier trzymany w pamięci RTC: przetrwa głęboki sen (nie przetrwa wyłączenia / wgrania firmware).
#include "esp_random.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

// =================== SAPER ===================
// Plansza 8 × 10 pól. Pole: bit 0 = mina, bit 1 = odkryte, bit 2 = flaga.
// Stan: 0 = nowa gra (min jeszcze nie ma – pierwsze dotknięcie zawsze bezpieczne), 1 = gra, 2 = wygrana, 3 = mina.
static const int SAPER_K = 8, SAPER_W = 10, SAPER_N = SAPER_K * SAPER_W;
static const int SAPER_POZIOMY[3] = {10, 14, 18};   // łatwy / średni / trudny – liczba min
RTC_DATA_ATTR static uint8_t saper_p[SAPER_N] = {0};
RTC_DATA_ATTR static int saper_stan = 0;
RTC_DATA_ATTR static int saper_poziom = 0;
RTC_DATA_ATTR static int saper_flaga = 0;         // 1 = tryb stawiania flag
RTC_DATA_ATTR static int saper_traf = -1;          // pole z miną, na którą trafiono
RTC_DATA_ATTR static uint32_t saper_t0 = 0;        // czas pierwszego ruchu (epoch, z zegara RTC)
RTC_DATA_ATTR static uint32_t saper_czas = 0;      // czas gry w sekundach (po wygranej / przegranej)

inline int saper_miny() { return SAPER_POZIOMY[saper_poziom % 3]; }

inline void saper_nowa() {
  memset(saper_p, 0, sizeof(saper_p));
  saper_stan = 0;
  saper_traf = -1;
  saper_t0 = 0;
  saper_czas = 0;
}

// Wywołuje f(j) dla każdego sąsiada pola i
template <typename F> inline void saper_wokol(int i, F f) {
  int r = i / SAPER_K, c = i % SAPER_K;
  for (int dr = -1; dr <= 1; dr++)
    for (int dc = -1; dc <= 1; dc++) {
      if (!dr && !dc) continue;
      int rr = r + dr, cc = c + dc;
      if (rr >= 0 && rr < SAPER_W && cc >= 0 && cc < SAPER_K) f(rr * SAPER_K + cc);
    }
}

inline int saper_liczba(int i) {
  int n = 0;
  saper_wokol(i, [&](int j) { if (saper_p[j] & 1) n++; });
  return n;
}

inline int saper_flagi() {
  int n = 0;
  for (int i = 0; i < SAPER_N; i++) if (saper_p[i] & 4) n++;
  return n;
}

// Rozłożenie min po pierwszym dotknięciu: z dala od pola `bez` i jego sąsiadów
inline void saper_rozloz(int bez) {
  bool zakaz[SAPER_N] = {false};
  zakaz[bez] = true;
  saper_wokol(bez, [&](int j) { zakaz[j] = true; });
  int ile = 0;
  while (ile < saper_miny()) {
    int i = esp_random() % SAPER_N;
    if (zakaz[i] || (saper_p[i] & 1)) continue;
    saper_p[i] |= 1;
    ile++;
  }
}

// Odkrycie pola; puste pola (0 min wokół) odkrywają sąsiadów
inline void saper_odkryj(int start) {
  int stos[SAPER_N], n = 0;
  stos[n++] = start;
  while (n > 0) {
    int i = stos[--n];
    if (saper_p[i] & 6) continue;   // już odkryte albo flaga
    saper_p[i] |= 2;
    if (saper_liczba(i) == 0)
      saper_wokol(i, [&](int j) { if (!(saper_p[j] & 6) && n < SAPER_N) stos[n++] = j; });
  }
}

inline bool saper_wygrana() {
  for (int i = 0; i < SAPER_N; i++)
    if (!(saper_p[i] & 1) && !(saper_p[i] & 2)) return false;
  return true;
}

inline void saper_koniec(int stan, uint32_t teraz) {
  saper_stan = stan;
  saper_czas = (saper_t0 && teraz > saper_t0) ? teraz - saper_t0 : 0;
  if (stan == 2)
    for (int i = 0; i < SAPER_N; i++) if (saper_p[i] & 1) saper_p[i] |= 4;   // wygrana: flagi na minach
}

// Dotknięcie pola i (teraz = czas epoch albo 0). Zwraca true, gdy coś się zmieniło.
inline bool saper_ruch(int i, uint32_t teraz) {
  if (i < 0 || i >= SAPER_N || saper_stan >= 2) return false;
  uint8_t &p = saper_p[i];
  if (saper_flaga) {
    if (p & 2) return false;
    p ^= 4;
    return true;
  }
  if (p & 4) return false;   // flaga chroni pole przed odkryciem
  if (saper_stan == 0) {
    saper_rozloz(i);
    saper_stan = 1;
    saper_t0 = teraz;
  }
  if (p & 2) {
    // Dotknięcie odkrytej liczby: gdy wokół stoi tyle flag, ile min – odkryj resztę sąsiadów
    int fl = 0;
    saper_wokol(i, [&](int j) { if (saper_p[j] & 4) fl++; });
    int n = saper_liczba(i);
    if (n == 0 || fl != n) return false;
    int mina = -1;
    saper_wokol(i, [&](int j) {
      if (saper_p[j] & 6) return;
      if (saper_p[j] & 1) { saper_p[j] |= 2; if (mina < 0) mina = j; }
      else saper_odkryj(j);
    });
    if (mina >= 0) { saper_traf = mina; saper_koniec(3, teraz); }
    else if (saper_wygrana()) saper_koniec(2, teraz);
    return true;
  }
  if (p & 1) {
    p |= 2;
    saper_traf = i;
    saper_koniec(3, teraz);
    return true;
  }
  saper_odkryj(i);
  if (saper_wygrana()) saper_koniec(2, teraz);
  return true;
}

// =================== STATKI ===================
// Dwie plansze 10 × 10 (gracz i komputer). Pole: numer statku 1–10 w bitach 4–7 (0 = woda), bit 1 = strzał.
// Flota: 1 × 4, 2 × 3, 3 × 2, 4 × 1 maszt; statki nie stykają się (także rogami).
// Po trafieniu strzela się dalej; po zatopieniu pola wokół statku są oznaczane jako pudła (dla obu stron).
// Stan: 0 = rozstawianie (Losuj / Start), 1 = gra, 2 = wygrana, 3 = przegrana.
static const int ST_N = 100;
static const int ST_DL[10] = {4, 3, 3, 2, 2, 2, 1, 1, 1, 1};
RTC_DATA_ATTR static uint8_t st_ja[ST_N] = {0};
RTC_DATA_ATTR static uint8_t st_ko[ST_N] = {0};
RTC_DATA_ATTR static int st_stan = 0;
RTC_DATA_ATTR static int st_widok = 0;            // 0 = plansza przeciwnika, 1 = moja flota
RTC_DATA_ATTR static int st_ruchy = 0;            // strzały gracza
RTC_DATA_ATTR static char st_kom[64] = {0};       // wynik strzału gracza
RTC_DATA_ATTR static char st_ai[96] = {0};        // strzały komputera w ostatniej turze

inline int st_id(uint8_t v) { return v >> 4; }

inline void st_nazwa(int i, char *b) { snprintf(b, 4, "%c%d", 'A' + i % 10, i / 10 + 1); }

// Pole (r, c) i wszystkie wokół bez statku
inline bool st_wolne(const uint8_t *p, int r, int c) {
  for (int dr = -1; dr <= 1; dr++)
    for (int dc = -1; dc <= 1; dc++) {
      int rr = r + dr, cc = c + dc;
      if (rr >= 0 && rr < 10 && cc >= 0 && cc < 10 && st_id(p[rr * 10 + cc])) return false;
    }
  return true;
}

inline void st_rozstaw(uint8_t *p) {
  for (;;) {
    memset(p, 0, ST_N);
    bool ok = true;
    for (int s = 0; s < 10 && ok; s++) {
      int L = ST_DL[s];
      bool polozony = false;
      for (int proba = 0; proba < 300 && !polozony; proba++) {
        bool poziomo = esp_random() & 1;
        int r = esp_random() % (poziomo ? 10 : 11 - L), c = esp_random() % (poziomo ? 11 - L : 10);
        bool dobre = true;
        for (int k = 0; k < L && dobre; k++)
          if (!st_wolne(p, r + (poziomo ? 0 : k), c + (poziomo ? k : 0))) dobre = false;
        if (!dobre) continue;
        for (int k = 0; k < L; k++) p[(r + (poziomo ? 0 : k)) * 10 + c + (poziomo ? k : 0)] = (s + 1) << 4;
        polozony = true;
      }
      if (!polozony) ok = false;
    }
    if (ok) return;
  }
}

inline bool st_zatopiony(const uint8_t *p, int id) {
  for (int i = 0; i < ST_N; i++)
    if (st_id(p[i]) == id && !(p[i] & 2)) return false;
  return true;
}

inline int st_zostalo(const uint8_t *p) {
  int n = 0;
  for (int id = 1; id <= 10; id++) if (!st_zatopiony(p, id)) n++;
  return n;
}

// Po zatopieniu: woda wokół statku oznaczona jako ostrzelana
inline void st_obrysuj(uint8_t *p, int id) {
  for (int i = 0; i < ST_N; i++) {
    if (st_id(p[i]) != id) continue;
    int r = i / 10, c = i % 10;
    for (int dr = -1; dr <= 1; dr++)
      for (int dc = -1; dc <= 1; dc++) {
        int rr = r + dr, cc = c + dc;
        if (rr >= 0 && rr < 10 && cc >= 0 && cc < 10) p[rr * 10 + cc] |= 2;
      }
  }
}

// Strzał w planszę p: 0 = pudło, 1 = trafiony, 2 = zatopiony, -1 = pole już ostrzelane
inline int st_strzel(uint8_t *p, int i) {
  if (p[i] & 2) return -1;
  p[i] |= 2;
  int id = st_id(p[i]);
  if (!id) return 0;
  if (st_zatopiony(p, id)) { st_obrysuj(p, id); return 2; }
  return 1;
}

// Cel komputera: dobijanie trafionego statku (w linii trafień albo obok), inaczej losowo „w szachownicę”
inline int st_cel_ai() {
  int h[4], nh = 0;
  for (int i = 0; i < ST_N && nh < 4; i++)
    if ((st_ja[i] & 2) && st_id(st_ja[i]) && !st_zatopiony(st_ja, st_id(st_ja[i]))) h[nh++] = i;
  int kand[16], nk = 0;
  auto dodaj = [&](int r, int c) {
    if (r >= 0 && r < 10 && c >= 0 && c < 10 && !(st_ja[r * 10 + c] & 2) && nk < 16) kand[nk++] = r * 10 + c;
  };
  if (nh >= 2) {
    int mn = h[0], mx = h[0];
    for (int j = 1; j < nh; j++) { if (h[j] < mn) mn = h[j]; if (h[j] > mx) mx = h[j]; }
    if (h[0] / 10 == h[1] / 10) { dodaj(mn / 10, mn % 10 - 1); dodaj(mx / 10, mx % 10 + 1); }
    else { dodaj(mn / 10 - 1, mn % 10); dodaj(mx / 10 + 1, mx % 10); }
  }
  if (nk == 0)
    for (int j = 0; j < nh; j++) {
      int r = h[j] / 10, c = h[j] % 10;
      dodaj(r - 1, c); dodaj(r + 1, c); dodaj(r, c - 1); dodaj(r, c + 1);
    }
  if (nk > 0) return kand[esp_random() % nk];
  int wolne[ST_N], nw = 0;
  for (int i = 0; i < ST_N; i++)
    if (!(st_ja[i] & 2) && ((i / 10 + i % 10) % 2 == 0)) wolne[nw++] = i;
  if (nw == 0)
    for (int i = 0; i < ST_N; i++) if (!(st_ja[i] & 2)) wolne[nw++] = i;
  return nw ? wolne[esp_random() % nw] : -1;
}

// Tura komputera: strzela, dopóki trafia
inline void st_tura_ai() {
  std::string s = "Komputer:";
  for (int n = 0; n < ST_N; n++) {
    int i = st_cel_ai();
    if (i < 0) break;
    int w = st_strzel(st_ja, i);
    char k[4];
    st_nazwa(i, k);
    s += std::string(n ? ", " : " ") + k + (w == 0 ? " pudło" : (w == 1 ? " trafił" : " zatopił"));
    if (w == 0) break;
    if (st_zostalo(st_ja) == 0) { st_stan = 3; snprintf(st_kom, sizeof(st_kom), "Przegrana – komputer zatopił flotę"); break; }
  }
  strncpy(st_ai, s.c_str(), sizeof(st_ai) - 1);
  st_ai[sizeof(st_ai) - 1] = 0;
}

inline void st_nowa() {
  st_rozstaw(st_ja);
  st_rozstaw(st_ko);
  st_stan = 0;
  st_widok = 1;
  st_ruchy = 0;
  snprintf(st_kom, sizeof(st_kom), "Twoja flota: Losuj albo Start");
  st_ai[0] = 0;
}

// Wejście do gry: pierwsza gra po starcie Sticky = nowe rozstawienie
inline void st_przygotuj() {
  bool sa = false;
  for (int i = 0; i < ST_N; i++) if (st_id(st_ja[i])) { sa = true; break; }
  if (!sa) st_nowa();
}

inline void st_start() {
  st_stan = 1;
  st_widok = 0;
  snprintf(st_kom, sizeof(st_kom), "Twój ruch – dotknij pole");
  st_ai[0] = 0;
}

// Strzał gracza w pole i planszy komputera. Zwraca true, gdy coś się zmieniło.
inline bool st_ruch(int i) {
  if (st_stan != 1 || st_widok != 0 || i < 0 || i >= ST_N) return false;
  int w = st_strzel(st_ko, i);
  if (w < 0) return false;
  st_ruchy++;
  char k[4];
  st_nazwa(i, k);
  static const char *NAZWY[5] = {"", "jednomasztowiec", "dwumasztowiec", "trójmasztowiec", "czteromasztowiec"};
  if (w == 0) {
    snprintf(st_kom, sizeof(st_kom), "%s pudło", k);
    st_tura_ai();
  } else if (w == 1) {
    snprintf(st_kom, sizeof(st_kom), "%s trafiony! Strzelaj dalej", k);
  } else {
    snprintf(st_kom, sizeof(st_kom), "%s zatopiony %s!", k, NAZWY[ST_DL[st_id(st_ko[i]) - 1]]);
    if (st_zostalo(st_ko) == 0) {
      st_stan = 2;
      snprintf(st_kom, sizeof(st_kom), "Wygrana! %d strzałów", st_ruchy);
    }
  }
  return true;
}
