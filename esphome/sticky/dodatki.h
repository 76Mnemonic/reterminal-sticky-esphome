#pragma once
// reTerminal Sticky – dodatki (3.12.2026): kalkulator, stoper, minutnik, pomocnicze daty dla kalendarza.
// Dołączane przez `esphome: includes:` w sticky.yaml. Stan w zwykłej pamięci (sen go kasuje – stoper
// i minutnik w czasie pracy nie pozwalają Sticky zasnąć).
#include "esphome/core/hal.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>

// =================== KALKULATOR ===================
static std::string kal_wpis = "0";   // liczba na wyświetlaczu (z przecinkiem)
static std::string kal_wyr;          // działanie nad liczbą, np. „12 + 7 =”
static std::string kal_op;           // oczekujące działanie: + − × ÷ (UTF-8) albo ""
static double kal_acc = 0;
static bool kal_nowy = true;         // następna cyfra zaczyna nową liczbę
static bool kal_blad = false;

inline std::string kal_fmt(double v) {
  if (std::isnan(v) || std::isinf(v)) return "Błąd";
  if (fabs(v) < 1e-12) v = 0;
  char b[32];
  snprintf(b, sizeof(b), "%.10g", v);
  std::string s = b;
  for (auto &c : s) if (c == '.') c = ',';
  return s;
}

inline double kal_wartosc() {
  std::string s = kal_wpis;
  for (auto &c : s) if (c == ',') c = '.';
  return atof(s.c_str());
}

inline double kal_licz(double a, const std::string &op, double b) {
  if (op == "+") return a + b;
  if (op == "−") return a - b;
  if (op == "×") return a * b;
  if (op == "÷") return b == 0 ? NAN : a / b;
  return b;
}

inline void kal_wynik(double r) {
  kal_wpis = kal_fmt(r);
  kal_blad = kal_wpis == "Błąd";
  kal_acc = r;
}

inline void kal_klawisz(const std::string &k) {
  if (kal_blad && k != "C") { kal_wpis = "0"; kal_wyr = ""; kal_op = ""; kal_acc = 0; kal_nowy = true; kal_blad = false; }
  if (k.size() == 1 && k[0] >= '0' && k[0] <= '9') {
    if (kal_nowy || kal_wpis == "0") { kal_wpis = k; kal_nowy = false; }
    else if (kal_wpis.size() < 12) kal_wpis += k;
    if (kal_op.empty() && !kal_wyr.empty() && kal_wyr.back() == '=') kal_wyr = "";
  } else if (k == ",") {
    if (kal_nowy) { kal_wpis = "0,"; kal_nowy = false; }
    else if (kal_wpis.find(',') == std::string::npos) kal_wpis += ",";
  } else if (k == "C") {
    kal_wpis = "0"; kal_wyr = ""; kal_op = ""; kal_acc = 0; kal_nowy = true; kal_blad = false;
  } else if (k == "±") {
    if (kal_wpis == "0") return;
    if (kal_wpis[0] == '-') kal_wpis.erase(0, 1); else kal_wpis = "-" + kal_wpis;
  } else if (k == "%") {
    double v = kal_wartosc();
    v = (kal_op == "+" || kal_op == "−") ? kal_acc * v / 100 : v / 100;
    kal_wpis = kal_fmt(v);
  } else if (k == "=") {
    if (kal_op.empty()) return;
    double b = kal_wartosc();
    kal_wyr = kal_fmt(kal_acc) + " " + kal_op + " " + kal_fmt(b) + " =";
    kal_wynik(kal_licz(kal_acc, kal_op, b));
    kal_op = "";
    kal_nowy = true;
  } else {   // + − × ÷
    if (!kal_op.empty() && !kal_nowy) kal_wynik(kal_licz(kal_acc, kal_op, kal_wartosc()));
    else if (kal_op.empty()) kal_acc = kal_wartosc();
    if (kal_blad) return;
    kal_op = k;
    kal_wyr = kal_fmt(kal_acc) + " " + k;
    kal_wpis = kal_fmt(kal_acc);
    kal_nowy = true;
  }
}

// =================== STOPER ===================
static bool sp_dziala = false;
static uint32_t sp_start = 0, sp_suma = 0;   // ms
static std::vector<uint32_t> sp_okr;         // czasy okrążeń (od startu), najwyżej 6

inline uint32_t sp_czas() { return sp_suma + (sp_dziala ? millis() - sp_start : 0); }
inline void sp_start_stop() {
  if (sp_dziala) { sp_suma += millis() - sp_start; sp_dziala = false; }
  else { sp_start = millis(); sp_dziala = true; }
}
inline void sp_drugi() {   // w biegu: okrążenie, zatrzymany: zeruj
  if (sp_dziala) { if (sp_okr.size() >= 6) sp_okr.erase(sp_okr.begin()); sp_okr.push_back(sp_czas()); }
  else { sp_suma = 0; sp_okr.clear(); }
}
// „m:ss” (w biegu) albo „m:ss,d” (zatrzymany); od godziny „g:mm:ss”
inline std::string sp_tekst(uint32_t ms, bool dziesiate) {
  uint32_t s = ms / 1000;
  char b[24];
  if (s >= 3600) snprintf(b, sizeof(b), "%u:%02u:%02u", (unsigned) (s / 3600), (unsigned) (s / 60 % 60), (unsigned) (s % 60));
  else if (dziesiate) snprintf(b, sizeof(b), "%u:%02u,%u", (unsigned) (s / 60), (unsigned) (s % 60), (unsigned) (ms / 100 % 10));
  else snprintf(b, sizeof(b), "%u:%02u", (unsigned) (s / 60), (unsigned) (s % 60));
  return b;
}

// =================== MINUTNIK ===================
static int mn_ustaw = 300;          // ustawiony czas w sekundach
static bool mn_dziala = false;
static uint32_t mn_koniec = 0;      // millis() końca
static int mn_zostalo = 300;        // sekundy (gdy nie działa)
static bool mn_dzwoni = false;      // czas minął, czeka na „Zeruj”

inline int mn_sekundy() {
  if (!mn_dziala) return mn_zostalo;
  int32_t r = (int32_t) (mn_koniec - millis());
  return r > 0 ? (r + 999) / 1000 : 0;
}
inline void mn_zmien(int ds) {
  if (mn_dziala) return;
  mn_ustaw += ds;
  if (mn_ustaw < 60) mn_ustaw = 60;
  if (mn_ustaw > 180 * 60) mn_ustaw = 180 * 60;
  mn_zostalo = mn_ustaw;
  mn_dzwoni = false;
}
inline void mn_start_pauza() {
  if (mn_dzwoni) return;
  if (mn_dziala) { mn_zostalo = mn_sekundy(); mn_dziala = false; }
  else if (mn_zostalo > 0) { mn_koniec = millis() + mn_zostalo * 1000u; mn_dziala = true; }
}
inline void mn_zeruj() { mn_dziala = false; mn_dzwoni = false; mn_zostalo = mn_ustaw; }
// Sprawdzane co sekundę; true = właśnie minął czas
inline bool mn_sprawdz() {
  if (mn_dziala && mn_sekundy() == 0) { mn_dziala = false; mn_zostalo = 0; mn_dzwoni = true; return true; }
  return false;
}
inline bool dod_dziala() { return sp_dziala || mn_dziala || mn_dzwoni; }

// =================== DATY (kalendarz) ===================
// Dzień tygodnia: 0 = poniedziałek … 6 = niedziela
inline int dod_dzien_tyg(int r, int m, int d) {
  std::tm t = {};
  t.tm_year = r - 1900; t.tm_mon = m - 1; t.tm_mday = d; t.tm_hour = 12;
  mktime(&t);
  return (t.tm_wday + 6) % 7;
}
inline int dod_dni_mies(int r, int m) {
  static const int D[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  bool przest = (r % 4 == 0 && r % 100 != 0) || r % 400 == 0;
  return D[(m - 1) % 12] + (m == 2 && przest ? 1 : 0);
}
