#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "ArduinoJson.h"
#include "nodes.hpp"

// Schreibt Nodes als JSON, ohne sie vollständig im Speicher aufzubauen.
//
// ArduinoJson lässt bei Speichermangel Felder weg und meldet das nur über
// overflowed(). Ein JsonDocument für einen ganzen Node mit vielen Attributen
// führte so auf dem ESP8266 zu fehlerhaftem JSON. Hier ist immer nur ein
// Attribut im Speicher, und jeder Fehlschlag wird gemeldet.
namespace nodeJson {

// Zählt nur die benötigten Bytes.
struct Counter
{
    size_t length = 0;
    size_t write(uint8_t) { ++length; return 1; }
    size_t write(const uint8_t*, size_t size) { length += size; return size; }
};

// Schreibt in einen Puffer fester Größe und nie darüber hinaus.
class Buffer
{
public:
    Buffer(uint8_t* newTarget, size_t newCapacity) : target(newTarget), capacity(newCapacity) {}

    size_t write(uint8_t c) { return write(&c, 1); }
    size_t write(const uint8_t* data, size_t size)
    {
        if (size > capacity - used)
        {
            fits = false;
            return 0;
        }
        memcpy(target + used, data, size);
        used += size;
        return size;
    }

    // Wahr, wenn der Puffer genau gefüllt wurde.
    bool complete() const { return fits && used == capacity; }

private:
    uint8_t* target;
    size_t capacity;
    size_t used = 0;
    bool fits = true;
};

// Hält das letzte Zeichen zurück, damit sich ein Objekt fortsetzen lässt.
template <typename Output>
class WithoutLast
{
public:
    explicit WithoutLast(Output& newOut) : out(newOut) {}
    size_t write(uint8_t c)
    {
        if (pending) out.write(last);
        last = c;
        pending = true;
        return 1;
    }
    size_t write(const uint8_t* data, size_t size)
    {
        for (size_t i = 0; i < size; i++) write(data[i]);
        return size;
    }

private:
    Output& out;
    uint8_t last = 0;
    bool pending = false;
};

template <typename Output>
void writeText(Output& out, const char* text)
{
    out.write(reinterpret_cast<const uint8_t*>(text), strlen(text));
}

// Alle Funktionen liefern false, wenn der Speicher nicht gereicht hat.
// allocator ist nur für Tests gedacht.
template <typename Output>
bool writeNode(node& source, Output& out,
               ArduinoJson::Allocator* allocator = ArduinoJson::detail::DefaultAllocator::instance())
{
    {
        JsonDocument doc(allocator);
        source.AddJSONProperties(doc.to<JsonObject>());
        if (doc.overflowed()) return false;
        WithoutLast<Output> open(out);
        serializeJson(doc, open);
    }
    writeText(out, ",\"attributes\":[");
    for (uint8_t i = 0; i < source.GetNumberOfAttributes(); i++)
    {
        if (i > 0) writeText(out, ",");
        JsonDocument doc(allocator);
        source.GetAttribute(i)->GetJSONObject(doc.to<JsonObject>());
        if (doc.overflowed()) return false;
        serializeJson(doc, out);
    }
    writeText(out, "]}");
    return true;
}

template <typename Output>
bool writeNodes(nodes& source, Output& out,
                ArduinoJson::Allocator* allocator = ArduinoJson::detail::DefaultAllocator::instance())
{
    writeText(out, "{\"nodes\":[");
    for (uint8_t i = 0; i < source.GetNumberOfNodes(); i++)
    {
        if (i > 0) writeText(out, ",");
        if (!writeNode(*source.GetNode(i), out, allocator)) return false;
    }
    writeText(out, "]}");
    return true;
}

} // namespace nodeJson
