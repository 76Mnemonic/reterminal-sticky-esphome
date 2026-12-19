# reTerminal Sticky – pilot ESPHome do Home Assistant

[English](README.md) | **Polski**

Własny firmware [ESPHome](https://esphome.io) do **Seeed reTerminal Sticky** (ESP32-S3, dotykowy e-papier 3,97"
800×480, 3 przyciski, mikrofon, brzęczyk, bateria 750 mAh). Robi z niego pilota Home Assistant na baterii:
pulpit domu, sterowanie światłami i urządzeniami, asystent głosowy, listy, zdjęcia z kamer, gry i dodatki.

> Interfejs jest **po polsku**. To działająca konfiguracja z prawdziwego domu, a nie gotowy produkt.
> Dopasowanie encji, obszarów i etykiet do własnego HA zajmie mniej więcej wieczór.

| Dom | Pilot (strefy) | Akcje | Czujniki |
|---|---|---|---|
| ![Dom](images/03_home.jpg) | ![Pilot](images/02_pilot.jpg) | ![Akcje](images/07_actions.jpg) | ![Czujniki](images/09_sensors.jpg) |

| Asystent | Dodatki | Saper | Statki |
|---|---|---|---|
| ![Asystent](images/04_assistant.jpg) | ![Dodatki](images/08_extras.jpg) | ![Saper](images/06_minesweeper.jpg) | ![Statki](images/05_battleship.jpg) |

## Funkcje

- **Dom:** zegar, pogoda, wywóz śmieci, otwarte okna, włączone światła, problemy i najbliższe wydarzenie z kalendarza.
- **Pilot:** strefy (piętra HA) → pomieszczenia (obszary HA) → kafelki. Kafelki to encje z etykietą `sticky`.
  Obsługuje światła (przytrzymanie = jasność), przełączniki, rolety, głowice, nawilżacze i odkurzacze.
- **Akcje:** przyciski i skrypty z etykietą `sticky_akcje`, potwierdzane drugim dotknięciem (albo jednym, jeśli tak ustawisz).
- **Czujniki:** temperatura, wilgotność, otwarcia, ruch, bezpieczeństwo, słabe baterie, ogrzewanie.
- **Asystent:** pytanie głosem przez potok Assist, odpowiedź na wybranym głośniku. Na tym samym ekranie są
  przypomnienia głosem i interkom.
- **Listy:** listy todo z etykietą `sticky_listy`. Można odhaczać pozycje i usuwać odhaczone.
- **Dzwonek i kamery:** zdjęcia na e-papierze (dithering Floyd–Steinberg).
- **Powiadomienia** wysyłane z HA i **poranne podsumowanie**.
- **System:** UPS, internet, aktualizacje HA, kopie zapasowe.
- **Dodatki:** kalkulator, stoper i minutnik, kalendarz, pogoda, radio (gra na wybranym głośniku).
- **Gry:** saper, statki, szachy (prosty silnik negamax), sudoku, reversi, 2048.
- **Bateria:** głęboki sen po 2 min bez dotyku, pobudka przyciskiem albo co 30 min, częściowe odświeżanie
  e-papieru, limit ładowania.

## Zawartość repozytorium

```text
esphome/sticky.yaml                 konfiguracja urządzenia (ekrany, dotyk, głos, usypianie)
esphome/sticky/*.h                  kod C++: gry, dodatki, radio, głęboki sen
esphome/sticky/*.svg                dodatkowe ikony (strefy bez dobrej ikony MDI)
esphome/secrets.yaml.example        sekrety do uzupełnienia
homeassistant/packages/sticky.yaml  pakiet HA: czujniki szablonowe z danymi dla ekranów
images/                             zdjęcia
```

## Jak to działa

Firmware nie ma na stałe wpisanych Twoich urządzeń. Pakiet HA tworzy czujniki szablonowe (`sensor.sticky_pilot`,
`sensor.sticky_dom`, `sensor.sticky_listy`, `sensor.sticky_kalendarz`, `sensor.sticky_pogoda`, `sensor.sticky_dzwonek`,
`sensor.sticky_kamery`, `sensor.sticky_powiadomienie`, `sensor.sticky_system`, …). W ich atrybutach jest zwarty JSON
poprzedzony znakiem `#`. Bez tego znaku HA zamieniłby JSON na słownik, a ESPHome dostałby zapis Pythona.
Sticky czyta te atrybuty przez API ESPHome i sam rysuje ekrany. Polecenia wracają jako akcje HA albo zdarzenia
(`esphome.sticky_*`).

## Szybki start

1. **Pakiet HA:** skopiuj `homeassistant/packages/sticky.yaml` do folderu pakietów
   (`homeassistant: packages: !include_dir_named packages` w `configuration.yaml`).
   Sprawdź konfigurację i raz uruchom HA ponownie (później wystarczy przeładowanie szablonów).
2. **Etykiety:** utwórz w HA poniższe etykiety i przypisz je encjom:
   - `sticky`: kafelki pilota,
   - `sticky_akcje`: ekran Akcje,
   - `sticky_listy`: listy widoczne na Sticky,
   - `sticky_pulpit`: ulubione na ekranie głównym,
   - `oswietlenie`: światła liczone na ekranie głównym jako „świeci”,
   - `bez_kontroli`: encje pomijane przy sprawdzaniu problemów.
3. **Dopasuj pakiet:** każda encja w nim to przykład. Zobacz instrukcje niżej.
4. **Firmware:** skopiuj `esphome/` do folderu konfiguracji ESPHome, utwórz `secrets.yaml` na podstawie
   `secrets.yaml.example` i w `substitutions` ustaw `ha_url` na adres swojego HA.
5. **Wgranie:** pierwszy raz przez USB (Sticky zgłasza się jako port szeregowy CH343, np. przez
   [web.esphome.io](https://web.esphome.io)), potem OTA z ESPHome Device Builder.
6. **Zezwolenie na akcje:** w HA **Ustawienia → Urządzenia i usługi → ESPHome → Sticky → Konfiguruj** i włącz
   *Zezwól urządzeniu na wykonywanie akcji Home Assistant*. Bez tego kafelki nic nie robią.

Sprawdzone na ESPHome 2026.12 i Home Assistant 2026.12.

## Instrukcje

### Jak dodać urządzenie do pilota

Dodaj encji etykietę `sticky`. Kafelek pojawi się w strefie **piętra** encji, w pomieszczeniu jej **obszaru**.
Encje bez obszaru nie są pokazywane. Jeśli piętro ma tylko jedno pomieszczenie, poziom pomieszczeń jest pomijany.

### Jak skrócić nazwę kafelka

Długie nazwy się nie mieszczą. W pakiecie znajdź `krotkie` i dopisz `'encja': 'Krótka nazwa'`.
Encje spoza tej listy mają nazwę z HA.

### Jak zmienić kolejność i ikony stref i pomieszczeń

- `kolejnosc`: kolejność stref (identyfikatory pięter HA oraz obszary pokazywane jako osobne strefy, np. domek, taras).
- `ikony_pom`: identyfikator obszaru → nazwa ikony MDI (bez `mdi:`).
- Dodatkowe ikony stref (`domek`, `taras`, `strych`, …) to pliki SVG w `esphome/sticky/`, przypisane w `sticky.yaml`
  (szukaj `ik_domek`).

### Jak dodać przycisk do ekranu Akcje

Utwórz `input_button` albo skrypt i nadaj mu etykietę `sticky_akcje`. Słownik `akcje` w pakiecie ustala kolejność,
krótką nazwę i ikonę. Akcje z listy `jedno` działają po jednym dotknięciu, pozostałe po dwóch.

### Głośniki (asystent, interkom, radio)

Głośniki nazywają się Biuro, Przedpokój i Salon. Wyszukaj `media_player.biuro` w `esphome/sticky.yaml`
i `esphome/sticky/radio.h` i podmień trzy encje oraz nazwy na swoje. W pakiecie jest jeszcze `sensor.sticky_glosniki`.
Zachowaj tę samą kolejność we wszystkich miejscach.

### Stacje radiowe

`esphome/sticky/radio.h`: tablica `RD_STACJE` zawiera nazwę, adres strumienia i typ. Strumienie HLS wymagają typu
`application/vnd.apple.mpegurl`.

### Kamery i dzwonek

- `sensor.sticky_kamery`: lista `[nazwa, ikona, encja kamery]`. Dopisz swoje kamery tam i na liście wyzwalaczy nad nią.
- `sensor.sticky_dzwonek`: dwa przykłady, dzwonek Eufy (`image.doorbell_last_event_image`) i dzwonek z kamerą
  (`camera.dzwonek_drzwi`). Usuń ten, którego nie masz.

### Ekran System (UPS, internet)

Sekcja korzysta z `sensor.ups_*` (integracja NUT) i `sensor.router_*` (czujniki WAN z integracji routera).
Zmień nazwy albo usuń części, których nie masz.

### Wgranie OTA, gdy Sticky śpi

Śpiący Sticky nie odpowiada na OTA („No route to host”). Włącz `input_boolean.sticky_nie_usypiaj` (utwórz go jako
pomocnika), obudź Sticky przyciskiem i uruchom instalację jeszcze raz. Potem wyłącz pomocnika.

## Najczęstsze pytania

**Czy to działa od razu po wgraniu?**
Nie. Pakiet był pisany dla jednego konkretnego domu. Sama budowa (etykiety, piętra, obszary) zadziała wszędzie,
ale przykładowe encje trzeba podmienić.

**Ekran jest pusty albo pokazuje „—”.**
Zwykle w Twoim HA nie ma którejś encji z pakietu. Otwórz **Narzędzia deweloperskie → Szablon**, wklej szablon
atrybutu tego czujnika i zobacz, czego brakuje. Usuń część, której nie potrzebujesz.

**Czego jeszcze firmware oczekuje od HA (czego nie ma w repozytorium)?**
`select.sticky_asystent` (tworzy go ESPHome) z potokiem Assist o nazwie `Interkom`, `script.sticky_interkom`,
`input_text.sticky_przypomnienie_glosnik`, `input_boolean.sticky_nie_usypiaj`, `todo.przypomnienia`, `tts.piper`
(dodatek Piper) oraz pomocników autora używanych na ekranie głównym (`sensor.historia_zdarzen`,
`sensor.dashboard_problemy`, `sensor.dom_okna_otwarte`, `sensor.dom_swiatla_wlaczone`, `input_boolean.monitoruj_dom`).
Zakładanie list głosem i usuwanie list było zrobione w Node-RED, więc też go tu nie ma. Bez tych elementów
powiązane funkcje nic nie robią, ale reszta działa.

**Otwarte okna się nie liczą.**
Lista szuka encji `binary_sensor`, których identyfikator zawiera `czujnik_otwarcia`. Zmień filtr w `sensor.sticky_dom`.
Encje zaczynające się od `00_` (budynki na działce) są celowo pomijane.

**Nowa ikona się nie pokazuje.**
Sticky rysuje ikony z czcionek MDI wbudowanych w firmware, a wbudowane są tylko znaki z listy w `sticky.yaml`
(szukaj `materialdesignicons`). Dopisz kod ikony do listy znaków właściwej czcionki i skompiluj ponownie.

**Czy da się zmienić język?**
Wszystkie teksty są po polsku, wpisane wprost w `sticky.yaml` i w pakiecie. Nie ma osobnych plików tłumaczeń.

**Jak długo działa na baterii?**
Około 14–16 h bez usypiania. Z głębokim snem (2 min bez dotyku, pobudka co 30 min) wystarcza na kilka dni.
Odczyt prądu z BQ27220 jest zawyżony około 10 razy, ale procent naładowania jest wiarygodny.

**Kompilacja się nie udaje albo trwa bardzo długo.**
Pierwsza kompilacja z komponentami kamer (`http_request`, `online_image`) to pełny build (~1450 plików).
IRAM jest zajęty prawie w 100%. Duże nowe komponenty mogą się nie zmieścić.

## Sprzęt

ESP32-S3R8, e-papier SSD1677 (pionowo, `rotation: 90`, współrzędne dotyku przeliczane w lambdzie), dotyk GT911
(0x5D, GPIO2/3), SHT40 (0x44), zegar PCF8563 (0x51), układ baterii BQ27220 (0x55, odczyt w lambdzie), mikrofon PDM
(`channel: left`, `correct_dc_offset: true`), brzęczyk GPIO48, przyciski GÓRA=GPIO5 / DÓŁ=GPIO6 / OK=GPIO4.
**PWR_HOLD GPIO45 i PWR_LOCK GPIO46 muszą być w stanie wysokim**, inaczej urządzenie się wyłącza.
Baza sprzętowa pochodzi z generatora Seeed Playground ESPHome (`model: seeed-reterminal-sticky`).

## Licencja

MIT, zobacz [LICENSE](LICENSE). Ikony Material Design i czcionka Inter są pobierane przy kompilacji, na ich własnych
licencjach.
