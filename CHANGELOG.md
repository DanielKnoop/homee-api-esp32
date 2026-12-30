# Changelog

Alle nennenswerten Änderungen an diesem Projekt werden in dieser Datei dokumentiert.
Das Format orientiert sich an [Keep a Changelog](https://keepachangelog.com/de/1.0.0/),
die Versionierung an [SemVer](https://semver.org/lang/de/).

## [0.6.0] — 2026-12-30

### Added
- Beispiel-Sketch `Basic` für die Arduino IDE.
- `library.properties` nennt die Abhängigkeiten für den Arduino-Bibliotheksverwalter.

### Changed
- `GET:nodes` wird jetzt in kleinen Stücken erzeugt und gesendet. Der Sendepuffer
  wächst nicht mehr mit der Anzahl der Attribute, deshalb passen deutlich mehr auf
  ein Board. `updateNode()` nutzt denselben Weg, wenn der Speicher für die ganze
  Nachricht nicht reicht. Updates, die währenddessen anfallen, folgen danach.
- Fehlt beim Senden der Nodes zehn Sekunden lang Speicher, trennt die Library die
  Verbindung mit dem Code 1011. Bisher blieb die Anfrage ohne Antwort.
- Reicht der Speicher für ein Attribut-Update nicht, startet das Board nicht mehr neu.
  Die Library sendet später den letzten Stand.
- `GetNumberOfAttributes()`, `GetNumberOfNodes()` und die Instanz eines Attributs
  haben jetzt 16 statt 8 Bit.

### Fixed
- Ab dem 102. Attribut eines Nodes überschnitten sich die automatisch vergebenen IDs
  mit denen des nächsten Nodes, und Schaltbefehle konnten das falsche Attribut
  treffen. Diese Attribute bekommen jetzt IDs ab 2^30. Die ersten 101 IDs je Node
  bleiben gleich.
- Mit 256 Attributen in einem Node oder 256 Nodes lief der Zähler über, und sie
  fehlten in der Antwort.

## [0.5.0] — 2026-12-30

### Fixed
- Nach `stop()` mit verbundenem homee war der virtuelle homee trotz `start()` nicht
  mehr erreichbar, etwa nach einem WLAN-Ausfall. Der Server behält jetzt seinen
  Port und beantwortet Anfragen im gestoppten Zustand mit 404.
- Der ESP32 beantwortete die homee-Suche auch nach `stop()` noch.
- `stop()` konnte auf dem ESP32 beim Trennen mehrerer Clients auf bereits
  freigegebenen Speicher zugreifen.
- Bei vielen Attributen konnte `GET:nodes` fehlerhaftes JSON liefern oder das Board
  neu starten. Attribute werden jetzt einzeln serialisiert, und der Speicher wird
  vorher geprüft. Reicht er nicht, sendet die Library nichts. Das gilt auch für
  `updateNode()`.
- Der ESP8266 stürzte nach mehreren Verbindungen oder vielen Schaltbefehlen ab.
  Mit dem neuen Webserver tritt das im Test nicht mehr auf.
- Auf dem ESP32 war die voreingestellte homee-ID `000000000000`, wenn das Objekt vor
  dem WLAN-Start angelegt wurde, also auch bei einem globalen `virtualHomee vhih;`
  und bei LAN. Jetzt ist es die WLAN-MAC-Adresse des Boards. **Wer mit der alten ID
  gekoppelt hat, setzt sie mit `virtualHomee vhih("000000000000");` fest oder
  koppelt neu.**
- Das Löschen eines `virtualHomee`-Objekts führte zum Absturz. Verbundene Clients werden
  jetzt vorher getrennt, das dauert bis zu zwei Sekunden. Nach dem Löschen kann
  der Port noch rund zwei Minuten belegt sein. Für eine Pause deshalb `stop()` und
  `start()` verwenden.

### Changed
- Der ESP8266 nutzt jetzt wie der ESP32 `ESP32Async/ESPAsyncWebServer` ab `3.12.1`,
  dazu `ESP32Async/ESPAsyncTCP` ab `2.0.0`. Die bisherigen Pakete von mathieucarbou
  und esphome sind archiviert. Wer sie in der eigenen `platformio.ini` eingetragen
  hat, muss die Einträge entfernen.
- UDP-Suchanfragen mit mehr als 255 Zeichen ignoriert der ESP8266.

### Removed
- Die nicht mehr gepflegte Abhängigkeit `me-no-dev/ESPAsyncUDP`. Der ESP8266
  beantwortet die homee-Suche direkt über lwIP. Projekte, die `ESPAsyncUDP.h` selbst
  verwenden, müssen die Bibliothek nun selbst eintragen.

## [0.4.1] — 2026-12-27

### Fixed
- Mit aktivierter 64-Bit-Unterstützung gibt ArduinoJson ganzzahlige Attributwerte
  wie `2147483648` und `4294967040` jetzt ohne Rundung als Dezimalzahlen aus.

### Changed
- Die voreingestellte homee-Core-Version ist `2.42.3+8567dd34`.
- Für ESP32 steigen die Mindestversionen von ESPAsyncWebServer auf `3.12.1`
  und von AsyncTCP auf `3.6.1`. Die ESP8266-Abhängigkeiten bleiben unverändert.

### Added
- Automatische Builds für vier Boards, Cppcheck, Host-Tests mit Sanitizern und
  ein vollständiger Test aller 24-Bit-RGB-Werte.
- Update-Vorschläge für homee, PlatformIO-Bibliotheken und GitHub Actions.
  Releases werden separat manuell freigegeben.

## [0.4.0] — 2026-11-16

### Added
- `src/virtualHomee/homee_defines.h` — Enums für Node-Profile, Attribut-Typen, Protokolle
  und Status-Codes (49 Gruppen, 1064 Konstanten). Struktur und Namenskonvention stammen aus
  dem [homee-api](https://github.com/stfnhmplr/homee-api) JS-SDK (MIT), die Werte sind gegen
  die aktuelle homee-Web-App abgeglichen.
- `src/virtualHomee/homee_icons.h` — `NodeIcon*`-Konstanten für `node::setImage()`.
  Inoffiziell, aus dem WebSocket-Protokoll eines homee-Cubes zusammengetragen.
- `nodeAttributes::setName()` / `getName()`. Der Name wird nur serialisiert, wenn er gesetzt
  ist — ein leeres `"name"` an jedem Attribut würde die `GET:nodes`-Antwort unnötig aufblähen.
- `virtualHomee::setVersion()` / `getVersion()`. Die an den Hub gemeldete homee-Version war
  bisher nur einkompiliert; sie lässt sich jetzt vor `start()` überschreiben.
- Host-Tests für die numerische Serialisierung in `nodeAttributes::GetJSONObject()`,
  aufrufbar mit `pio test -e native`. `node`, `nodeAttributes` und `nodes` hängen von
  Arduino nur an `String`, der in `test/mocks/Arduino.h` nachgebildet wird — die Tests
  laufen damit ohne Hardware in unter zwei Sekunden.

### Changed
- Der Default für die gemeldete homee-Version ist jetzt `2.41.6+6628d59d`
  (vorher `2.41.3+46ad073c`).
- Beispielcode (`src/main.cpp`) und README nutzen die neuen Enum- und Icon-Konstanten
  statt unkommentierter Zahlen-Literale.

### Fixed
- Beschädigte `GET:nodes`-Antwort bei großen Attributwerten. `virtualHomee.hpp` hob
  `ARDUINOJSON_POSITIVE_EXPONENTIATION_THRESHOLD` auf `1e9` an; mit ArduinoJson 7.4.3
  führt das bei Werten mit acht oder mehr Vorkommastellen zu einem Pufferüberlauf in
  `writeDecimals()`. Auf einem ESP32-D0WDQ6 erzeugte `16777215` — das `maximum` des
  Color-Attributs aus dem Beispiel — 149 statt 14 Bytes, gefüllt mit rohem Stack-Inhalt.
  Der Schwellwert steht jetzt wieder auf dem Default, und `nodeAttributes::GetJSONObject()`
  serialisiert ganzzahlige Werte als Integer. Damit bleibt `16777215` exakt und in
  Klartext-Notation, statt als `1.677722e7` (= 16777220) gerundet zu werden.
- `virtualHomee::stop()` schließt den UDP-Discovery-Socket wieder. Er blieb bisher nach dem
  Stoppen offen. `stopDiscoveryService()` setzt dabei `firstStart` zurück, damit ein
  folgendes `start()` den Discovery-Dienst erneut aufsetzt.
- `nodes::~nodes()` gibt die Nodes frei. `node::~node()` löste seine Attribute bereits auf und
  `nodes::RemoveNodeById()` löschte den entfernten Node — nur der Destruktor tat nichts.

Die beiden Konstanten-Header gehen auf einen Beitrag von
[Oxi75](https://github.com/Oxi75) zurück (PR #5).

## [0.3.0] — 2026-05-25

### Changed
- Migration auf ArduinoJson v7 und die aktuell gepflegten Async-Libraries
  (ESP32Async für ESP32, mathieucarbou/esphome für ESP8266).
- Deutlich geringere Heap-Fragmentierung: wiederverwendbarer Sendepuffer statt
  Allokation pro Nachricht.
- `GET:nodes` serialisiert in zwei Durchgängen direkt in den WebSocket-Puffer und
  vermeidet damit eine vollständige Kopie der Antwort.
- Dual-Core-Absicherung für ESP32 (Mutex um den Sendepfad, atomarer Client-Zähler).

### Fixed
- Attribut-Updates und Spitzenverbrauch im RAM.
- `virtualHomee.h` als Arduino-Einstiegspunkt wiederhergestellt.

### Added
- Board-Umgebungen für UM TinyS3 und Seeed XIAO ESP32-S3.

## Vor 0.3.0

Für die Versionen 0.2.4 bis 0.2.7 wurde kein Changelog geführt. Die vollständige Historie
ist über `git log` und die zugehörigen Tags einsehbar.
