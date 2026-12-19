#pragma once
// reTerminal Sticky – radio (ekran 30, Dodatki → Radio, 4.12.2026).
// Stacje grają na głośnikach Google przez media_player.play_media z HA. Adresy sprawdzone 4.12.2026
// (nagłówek icy-name); Trójka to strumień HLS (.m3u8). Zmiana listy = zmiana tylko tutaj (najwyżej 8 stacji).
// Stan głośników przychodzi z czujnika HA „Sticky głośniki” (atrybut dane: {g: [[stan, głośność, tytuł, adres]…]}).
#include <string>
#include <cstdint>
#include "esphome/components/json/json_util.h"

struct RdStacja { const char *nazwa; const char *url; const char *typ; };

static const RdStacja RD_STACJE[] = {
  {"RMF FM",       "https://rs6-krk2.rmfstream.pl/rmf_fm",                        "music"},
  {"Radio ZET",    "https://zt.cdn.eurozet.pl/zet-net.mp3",                       "music"},
  {"Trójka",       "https://stream13.polskieradio.pl/pr3/pr3.sdp/playlist.m3u8",  "application/vnd.apple.mpegurl"},
  {"Radio 357",    "https://stream.radio357.pl",                                  "music"},
  {"Antyradio",    "https://an.cdn.eurozet.pl/ant-waw.mp3",                       "music"},
  {"Meloradio",    "https://ml.cdn.eurozet.pl/mel-net.mp3",                       "music"},
  {"Chillizet",    "https://ch.cdn.eurozet.pl/chi-net.mp3",                       "music"},
  {"RMF Chillout", "https://rs6-krk2.rmfstream.pl/rmf_chillout",                  "music"},
};
static const int RD_N = sizeof(RD_STACJE) / sizeof(RD_STACJE[0]);

// Głośniki: 0 Biuro, 1 Przedpokój, 2 Salon, 3 Wszędzie (wszystkie trzy – grają osobno, bez synchronizacji)
static const char *const RD_GL_ENC[] = {"media_player.biuro", "media_player.przedpokoj", "media_player.salon",
                                        "media_player.biuro,media_player.przedpokoj,media_player.salon"};

static const char *const RD_GL_NAZWA[] = {"Biuro", "Przedpokój", "Salon", "Wszędzie"};
static const char *const RD_GL_IK[] = {"desktop-tower", "door", "sofa", "home"};

// Stan jednego głośnika z czujnika HA
struct RdGl { std::string stan; int vol = -1; std::string tytul; std::string url; };

// Odczyt atrybutu „dane” ("#" + JSON); zwraca liczbę głośników (0 = brak danych)
inline int rd_czytaj(const std::string &j, RdGl out[3]) {
  int n = 0;
  if (j.size() < 2 || j[0] != '#') return 0;
  esphome::json::parse_json(j.substr(1), [&](JsonObject r) -> bool {
    for (JsonArray a : r["g"].as<JsonArray>()) {
      if (n >= 3) break;
      out[n].stan = a[0] | "";
      out[n].vol = a[1] | -1;
      out[n].tytul = a[2] | "";
      out[n].url = a[3] | "";
      n++;
    }
    return true;
  });
  return n;
}
inline bool rd_gra(const RdGl &g) { return g.stan == "playing" || g.stan == "buffering"; }

// Ostatnie dotknięcie (zanim HA potwierdzi): stacja (-2 = Stop) i głośność – pokazywane do 15 s
static int rd_klik = -1;
static uint32_t rd_klik_ms = 0;
static int rd_vol_lok = -1;
static uint32_t rd_vol_ms = 0;

// Indeks stacji po adresie strumienia (media_content_id z HA); -1 = inna / nic
inline int rd_stacja_po_url(const std::string &u) {
  if (u.empty()) return -1;
  for (int i = 0; i < RD_N; i++)
    if (u == RD_STACJE[i].url) return i;
  return -1;
}
