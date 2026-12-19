#pragma once
// reTerminal Sticky – głęboki sen (3.12.2026)
// Dołączane do firmware przez `esphome: includes:` w sticky.yaml.
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_sleep.h"
#include <cstring>
#include <string>

// Pamięć RTC przetrwa głęboki sen (nie przetrwa wyłączenia zasilania):
// ekran, na którym Sticky zasnął (Listy zostają widoczne na e-papierze i po wybudzeniu).
RTC_DATA_ATTR static int sticky_rtc_ekran = 0;
RTC_DATA_ATTR static int sticky_rtc_strona = 0;
RTC_DATA_ATTR static char sticky_rtc_lista[96] = {0};

inline void sticky_zapamietaj(int ekran, int strona, const std::string &lista) {
  sticky_rtc_ekran = ekran;
  sticky_rtc_strona = strona;
  strncpy(sticky_rtc_lista, lista.c_str(), sizeof(sticky_rtc_lista) - 1);
  sticky_rtc_lista[sizeof(sticky_rtc_lista) - 1] = 0;
}

// Czy start jest wybudzeniem z głębokiego snu (a nie włączeniem / resetem)
inline bool sticky_po_snie() {
  esp_sleep_wakeup_cause_t c = esp_sleep_get_wakeup_cause();
  return c == ESP_SLEEP_WAKEUP_TIMER || c == ESP_SLEEP_WAKEUP_EXT1 || c == ESP_SLEEP_WAKEUP_EXT0;
}

// Pobudka z zegara (co 30 min): tylko odświeżenie ekranu i z powrotem spać
inline bool sticky_pobudka_zegar() { return esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER; }

// Tuż przed głębokim snem:
//  - PWR_HOLD (GPIO45) i PWR_LOCK (GPIO46) muszą zostać HIGH, inaczej Sticky wyłączy się całkiem,
//  - GPIO39 (zgoda na ładowanie) zostaje jak jest – po podłączeniu kabla w czasie snu bateria się ładuje,
//  - przyciski GÓRA/DÓŁ/OK (GPIO5/6/4) podciągnięte do 3,3 V, żeby budziły stanem niskim (ext1 ANY_LOW).
inline void sticky_przed_snem() {
  gpio_hold_en(GPIO_NUM_45);
  gpio_hold_en(GPIO_NUM_46);
  gpio_hold_en(GPIO_NUM_39);
  gpio_deep_sleep_hold_en();
  const gpio_num_t przyciski[] = {GPIO_NUM_4, GPIO_NUM_5, GPIO_NUM_6};
  for (auto p : przyciski) {
    rtc_gpio_pullup_en(p);
    rtc_gpio_pulldown_dis(p);
  }
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
}

// Po starcie: zdejmij blokadę pinów (ESPHome ustawił już na nich właściwy stan)
inline void sticky_po_starcie() {
  gpio_hold_dis(GPIO_NUM_45);
  gpio_hold_dis(GPIO_NUM_46);
  gpio_hold_dis(GPIO_NUM_39);
  gpio_deep_sleep_hold_dis();
}
