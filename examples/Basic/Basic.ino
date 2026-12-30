// Meldet sich bei homee als virtueller homee mit zwei Geräten: einem
// Temperatursensor und einem Schalter.

#if defined(ESP32)
#include <WiFi.h>
#elif defined(ESP8266)
#include <ESP8266WiFi.h>
#endif

#include <virtualHomee.h>
#include <virtualHomee/homee_defines.h>
#include <virtualHomee/homee_icons.h>

const char* ssid = "WLAN";
const char* password = "PASSWORT";

// Ohne Angabe ist die homee-ID die WLAN-MAC-Adresse des Boards.
virtualHomee vhih;

nodeAttributes* temperature;
unsigned long lastUpdate = 0;

// Wird aufgerufen, wenn homee den Schalter betätigt.
void onSwitch(nodeAttributes* attribute)
{
    Serial.println(attribute->getTargetValue() > 0 ? "Ein" : "Aus");
    attribute->setCurrentValue(attribute->getTargetValue());
    vhih.updateAttribute(attribute);
}

void setup()
{
    Serial.begin(115200);

    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) delay(500);

    node* sensor = new node(10, CANodeProfileTemperatureSensor, "Sensor");
    sensor->setImage(NodeIconTemperature);
    temperature = sensor->AddAttributes(new nodeAttributes(CAAttributeTypeTemperature));
    temperature->setUnit("°C");
    temperature->setMinimumValue(-20);
    temperature->setMaximumValue(60);
    temperature->setCurrentValue(21);
    vhih.addNode(sensor);

    node* plug = new node(20, CANodeProfileOnOffPlug, "Schalter");
    nodeAttributes* onOff = plug->AddAttributes(new nodeAttributes(CAAttributeTypeOnOff));
    onOff->setEditable(1);
    onOff->setMinimumValue(0);
    onOff->setMaximumValue(1);
    onOff->setCallback(onSwitch);
    vhih.addNode(plug);

    vhih.start();
    Serial.println("homee-ID: " + vhih.getHomeeId());
}

void loop()
{
    if (millis() - lastUpdate > 30000)
    {
        lastUpdate = millis();
        vhih.updateAttributeValue(temperature, random(200, 230) / 10.0);
    }
}
