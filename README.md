# homee-api
Dieses Projekt ist eine Möglichkeit, das Smarthome-System homee mit einem ESP32 Controller zu verbinden.
Hierdurch ist es möglich, Sensoren und Aktoren auf Basis eines ESP32 und ESP8266 zu erstellen.

Ein Beispiel ist hier verfügbar: https://github.com/DanielKnoop/homee-co2-sensor

## Installation

### PlatformIO
Die Library in der `platformio.ini` eintragen:

```ini
lib_deps =
	danielknoop/homee-api-esp32@^0.6.0
```

Die passenden [Abhängigkeiten](#abhängigkeiten) für ESP32 und ESP8266 installiert
PlatformIO automatisch.

### Arduino IDE
Die Library steht nicht im Bibliotheksverwalter und wird als ZIP installiert:

1. Im Boardverwalter **esp32** von Espressif (Version 3.x oder 4.x) oder **esp8266** installieren. Dafür
   in den Einstellungen die passende zusätzliche Boardverwalter-URL eintragen:
   - ESP32: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
   - ESP8266: `https://arduino.esp8266.com/stable/package_esp8266com_index.json`
2. Beim gewünschten [Release](https://github.com/DanielKnoop/homee-api-esp32/releases)
   **Source code (zip)** herunterladen und über **Sketch → Bibliothek einbinden →
   .ZIP-Bibliothek hinzufügen** installieren.
3. Die Abhängigkeiten im Bibliotheksverwalter selbst installieren:

   | Name im Bibliotheksverwalter | Autor | ESP32 | ESP8266 |
   |---|---|---|---|
   | ArduinoJson (Version 7) | Benoit Blanchon | ja | ja |
   | ESP Async WebServer | ESP32Async | ja | ja |
   | Async TCP | ESP32Async | ja | – |
   | ESP Async TCP | ESP32Async | – | ja |

Es gibt ältere Libraries mit fast gleichem Namen, etwa `ESPAsyncWebServer` und `AsyncTCP`
ohne Leerzeichen. Entscheidend ist der Autor ESP32Async. Die Mindestversionen stehen unter
[Abhängigkeiten](#abhängigkeiten).

Im Sketch die Library mit `#include <virtualHomee.h>` einbinden. Ein fertiges Beispiel liegt unter
**Datei → Beispiele → homee-api-esp32 → Basic**. Der Code unter
[Verwendung](#verwendung) gilt unverändert.

## Verwendung
Die API gliedert sich im Kern in drei Teile.
Das API Objekt selbst, Nodes und Attributes.

Zunächst in es notwendig, die homee-Api zu erstellen (den virtualHomee).

```cpp
#include "virtualHomee.hpp"
#include "virtualHomee/homee_defines.h"  // optional: Enums für Profile und Attribut-Typen
#include "virtualHomee/homee_icons.h"    // optional: Konstanten für node::setImage()
virtualHomee vhih;
```

Jeder virtualHomee braucht eine eigene homee-ID. Voreingestellt ist die WLAN-MAC-Adresse
des Boards, mehrere Boards im selben Netz unterscheiden sich damit von selbst. Eine eigene
ID lässt sich beim Erstellen oder mit `setHomeeId()` vor `start()` festlegen. Nach dem
Koppeln sollte sie gleich bleiben.

```cpp
virtualHomee vhih("KELLER-1");
```

Pro Board ist nur ein virtualHomee möglich, weil der Port 7681 fest vorgegeben ist.

Diesem virtualHomee müssen Nodes hinzugefügt werden (Vorzugsweise im Bereich Setup).

```cpp
node* n1 = new node(10, CANodeProfileTemperatureAndHumiditySensor, "Luftsensor"); // entspricht 3001
vhih.addNode(n1);
```
Der Konstruktor vom Node nimmt dabei folgende Attribute entgegen: NodeId, Profile, Name

Diesem Node müssen noch Attribute zugeordnet werden. 

```cpp
    na1 = n1->AddAttributes(new nodeAttributes(CAAttributeTypeTemperature)); // entspricht 5
    na1->setUnit("°C");
    na1->setMinimumValue(-20);
    na1->setMaximumValue(60);
```

Profil- und Attribut-Typen lassen sich als reine Zahlen angeben oder über die Enums aus
`homee_defines.h`. Die Enums sind nur lesbarer, technisch identisch — die Datei enthält
keine Logik, ausschließlich Konstanten.

Das Icon eines Nodes leitet homee **nicht** automatisch aus dem Profil ab. Ohne
`setImage()` zeigt die App bei selteneren Profilen ein generisches Fragezeichen:

```cpp
n1->setImage(NodeIconTemperature); // entspricht "nodeicon_temperature"
```

Die maximale Anzahl an Nodes und Attributen hängt vom Arbeitsspeicher des Boards ab. Ein Attribut belegt dauerhaft rund 150 Byte. Fragt der homee alle Nodes ab, sendet die Library sie in kleinen Stücken. Der Speicherbedarf dafür hängt nicht von der Anzahl der Attribute ab. Auf einem NodeMCU (ESP8266) waren mit einer kleinen Testfirmware 280 Attribute möglich, 290 nicht mehr. Für den Dauerbetrieb sind höchstens 200 zu empfehlen. Auf einem ESP32 ohne PSRAM waren es 850, darüber wurde die Übertragung langsam und brach bei 950 ab. Mit eigenem Code oder langen Namen sind es weniger.

Reicht der Speicher zehn Sekunden lang nicht, trennt die Library die Verbindung mit dem Code 1011. Mit `-DDEBUG_VIRTUAL_HOMEE` erscheint dann ein Hinweis im seriellen Monitor.

Während die Nodes gesendet werden, warten Attribut-Updates. Auf dem ESP32 kann `updateAttribute()` dabei kurz blockieren, im Test bis zu 0,1 Sekunden bei 200 und 0,25 Sekunden bei 600 Attributen. Ist der Speicher knapp oder fallen viele Updates an, sendet die Library danach nur den letzten Stand. Kurze Zwischenwerte, etwa von einem Taster, können dabei verloren gehen.

Im loop bekommen die Attribute dann ihre Werte. Es empfiehlt sich daher, die Nodes im globalen Bereich zu speichern.

```cpp
nodeAttributes* na1;
```

```cpp
unsigned long previousMillis = 0;
const long interval = 60000; 

void loop()
{
  //Wir dürfen kein delay oder so verwenden, da hierdurch die Kommunikation mit dem homee gestört werden kann.
  unsigned long currentMillis = millis();
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;
    na1->setCurrentValue(random(-20, 60)); //schreibt einen zufälligen Wert zwischen -20 und +60
    vhih.updateAttribute(na1);
  }
}
```

Es ist auch möglich, Werte vom homee zu empfangen. Hierzu kann dem Attribute eine Callback-Funktion mitgegeben werden, welche gerufen wird, wenn der homee einen neuen Wert an das Attribut sendet.

```cpp
void setup()
{
  node* n2 = new node(20, CANodeProfileOnOffPlug, "Schalter");
  schalterAttribute = n2->AddAttributes(new nodeAttributes(CAAttributeTypeOnOff));
  schalterAttribute->setEditable(1);
  schalterAttribute->setMinimumValue(0);
  schalterAttribute->setMaximumValue(1);
  schalterAttribute->setCallback([](nodeAttributes* a)
  {
    a->setCurrentValue(a->getTargetValue());
    vhih.updateAttribute(a);
  });
}
```

Wenn der vhih fertig eingerichtet ist muss er noch mit 
```cpp
vhih.start();
```
gestartet werden.

Um den Sensor zum homee hinzuzufügen sucht man in der homee-app unter Geräte hinzufügen nach "homee in homee" und wählt dort "mit homee verbinden" aus. Hier gibt man die IP des ESP ein sowie irgendein Benutzernamen und Kennwort. Die Zugangsdaten werden vom vhih nicht geprüft, daher sind diese nicht relevant.

## Abhängigkeiten
Die Library ist für ESP8266 und ESP32 Boards ausgelegt.

* [ArduinoJson](https://github.com/bblanchon/ArduinoJson) ^7.4.3 (bblanchon)
* [ESPAsyncWebServer](https://github.com/ESP32Async/ESPAsyncWebServer) ^3.12.1 (ESP32Async)
    * ESP32: [AsyncTCP](https://github.com/ESP32Async/AsyncTCP) ^3.6.1 (ESP32Async)
    * ESP8266: [ESPAsyncTCP](https://github.com/ESP32Async/ESPAsyncTCP) ^2.0.0 (ESP32Async)

ESPAsyncTCP ist archiviert, wird vom aktuellen ESPAsyncWebServer für den ESP8266
aber weiterhin vorausgesetzt. Die Suche per UDP nutzt den jeweiligen Arduino-Core
und braucht keine weitere Bibliothek.

## Konstanten

* `src/virtualHomee/homee_defines.h` — Enums für Node-Profile, Attribut-Typen, Protokolle
  und Status-Codes (49 Gruppen). Struktur und Namenskonvention stammen aus dem
  [homee-api](https://github.com/stfnhmplr/homee-api) JS-SDK (MIT), die Werte sind gegen
  die aktuelle homee-Web-App abgeglichen.
* `src/virtualHomee/homee_icons.h` — `NodeIcon*`-Konstanten für `node::setImage()`.
  Inoffiziell, aus dem WebSocket-Protokoll eines homee-Cubes zusammengetragen.

Beide Header sind optional: die Library funktioniert unverändert mit reinen Zahlenwerten.

## Hinweise

Das Projekt ist angelehnt an die node-red Implementierung [node-red-contrib-homee](https://github.com/stfnhmplr/node-red-contrib-homee)
von stfnhmplr. Vielen Dank, auch an alle anderen Vorreiter aus dem [homee-Forum](https://community.hom.ee).

Die Konstanten-Header gehen auf einen Beitrag von [Oxi75](https://github.com/Oxi75) zurück
(PR #5). Danke dafür.

Ich stehe in keiner Verbindung zur homee GmbH oder zu codeatelier GmbH

## Tests und Updates

Die [CI](https://github.com/DanielKnoop/homee-api-esp32/actions/workflows/ci.yml)
verwendet den [gemeinsamen PlatformIO-Workflow](https://github.com/DanielKnoop/ci-workflows).
Sie baut die vier Firmware-Umgebungen ohne Zugangsdaten und prüft den Code mit
Cppcheck. Die Binärdateien sind sieben Tage als Build-Artefakte verfügbar.
Für lokale Builds kann man `prod_env.ini.example` nach `prod_env.ini` kopieren.

Mit PlatformIO Core 6.2.0, Python 3.11 oder neuer und einem C++17-Compiler
lassen sich folgende Prüfungen ohne Hardware ausführen.

```sh
pio test -e native
bash tools/sanitize.sh
bash tools/check_rgb.sh
python3 tools/updates.py check
python3 -m unittest discover -s tools
pio run
```

Der RGB-Test vergleicht jeden der 16.777.216 Werte als Dezimaltext.
Die Host-Tests prüfen die JSON-Nutzdaten von Nodes und Attribut-Updates
sowie die UDP-Suche des ESP8266 mit einem nachgebildeten lwIP.
Sie prüfen auch die WebSocket-Fragmente von `GET:nodes`, das Löschen und Ändern
während des Sendens und das Fortsetzen nach Speichermangel.
Die Netzwerkverbindung und das Verhalten eines physischen Hubs sind davon
ausgenommen. Den ArduinoJson-Schwellwert für Exponentialnotation bei 1e7
belassen. Ganzzahlen werden vor der Serialisierung als Integer gespeichert.
Bei `double` sind alle Ganzzahlen bis einschließlich 2^53 exakt darstellbar.
Für Nachkommastellen gilt weiterhin die Genauigkeit von ArduinoJson.

### Update-Vorschläge

- Täglich um 05:23 UTC vergleicht `python3 tools/updates.py homee` die
  bekannten Gruppen mit [my.hom.ee](https://my.hom.ee/scripts/app.min.js).
  Der Abgleich liest ausschließlich Konstanten. Er führt das JavaScript
  nicht aus. Die [Release Notes](https://homee.de/pages/release-notes)
  und der Dateiname im Stable-Link liefern Core-Version und Build-Hash.
- Dienstags um 06:43 UTC prüft `python3 tools/updates.py libraries` die
  PlatformIO Registry. Dependabot prüft die GitHub Actions wöchentlich.
- Lokal schreibt erst `--write` die Änderungen. Auf GitHub startet der
  manuelle Workflow **Aktualisierungen** standardmäßig als Probelauf.
  Automatische Änderungen landen in separaten Pull Requests mit eigener CI.
  Es gibt keinen automatischen Merge.
- Geänderte oder fehlende Werte, Änderungen an der Gruppenauswahl und
  unerwartete Formate stoppen den Abgleich. Bei einem roten Lauf die
  betroffenen Definitionen und die Zuordnung in `tools/updates.py` prüfen.
  Vier lokale Konstanten bleiben erhalten. Die übrigen 22 Gruppen sind
  ausdrücklich ausgenommen.

### Releases

1. Auf einem neuen Branch `python3 tools/release.py 0.4.1` mit der gewünschten
   Version aufrufen. Mit `--write` werden beide Manifeste und das Changelog
   aktualisiert. Ohne vorbereiteten Unreleased-Abschnitt dienen die Commits
   seit dem letzten Tag als Entwurf. Änderungen prüfen und per PR übernehmen.
2. Auf `main` im Workflow **Release freigeben** die vorbereitete Version
   eingeben. Die Vorschau baut und testet den Stand erneut und prüft, ob sich
   das Bibliothekspaket packen lässt. Das Ziel **GitHub** erstellt danach Tag
   und Release mit den Notizen aus dem Changelog.
3. Denselben Workflow mit dem Ziel **PlatformIO** starten. Er veröffentlicht
   den Stand des Tags in der PlatformIO Registry, auch wenn `main` schon
   weiter ist. Das Repository-Secret `PLATFORMIO_AUTH_TOKEN` muss dafür
   eingerichtet sein. Den Token zeigt `pio account token` nach der Anmeldung.
