#pragma once

#include <memory>
#include <new>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "nodeJson.hpp"

// Sendet Nodes als JSON, ohne die ganze Nachricht im Speicher zu halten.
// Der Bedarf hängt nur vom größten Attribut ab, nicht von deren Anzahl.

// Erzeugt das JSON Stück für Stück. Ein Stück ist ein Attribut oder der Anfang
// oder das Ende eines Nodes. Zwischen zwei Aufrufen von read() dürfen sich Nodes
// und Attribute ändern. Ein begonnenes Stück bleibt davon unberührt.
class NodeStream
{
public:
    // Alle Nodes: {"nodes":[...]}
    explicit NodeStream(nodes& newSource,
                        ArduinoJson::Allocator* newAllocator = ArduinoJson::detail::DefaultAllocator::instance())
        : source(newSource), allocator(newAllocator) {}

    // Ein Node: {"node":...}
    NodeStream(nodes& newSource, node* newNode,
               ArduinoJson::Allocator* newAllocator = ArduinoJson::detail::DefaultAllocator::instance())
        : source(newSource), allocator(newAllocator), current(newNode), single(true) {}

    // Füllt target und liefert die Anzahl der Bytes. Weniger als capacity gibt
    // es nur am Ende oder bei Speichermangel. Danach geht es an derselben
    // Stelle weiter.
    size_t read(uint8_t* target, size_t capacity)
    {
        size_t used = 0;
        while (used < capacity && !done())
        {
            if (restLength > 0)
            {
                const size_t size = restLength < capacity - used ? restLength : capacity - used;
                memcpy(target + used, rest.get() + restStart, size);
                used += size;
                restStart += size;
                restLength -= size;
                if (restLength == 0) rest.reset();
                continue;
            }

            nodeJson::Counter counter;
            if (!writePiece(counter)) break;
            const size_t length = counter.length;
            if (length <= capacity - used)
            {
                if (!writeExactly(target + used, length)) break;
                used += length;
            }
            else
            {
                // Passt nicht mehr ganz hinein: vollständig festhalten, damit
                // eine Wertänderung das Stück nicht mittendrin verändert.
                rest.reset(new (std::nothrow) uint8_t[length]);
                if (!rest) break;
                if (!writeExactly(rest.get(), length))
                {
                    rest.reset();
                    break;
                }
                restStart = 0;
                restLength = length;
            }
            advance();
        }
        return used;
    }

    bool done() const { return phase == Phase::finished && restLength == 0; }

    // Vor dem Löschen eines Nodes aufrufen. Ein begonnener Node wird
    // abgeschlossen, damit das JSON gültig bleibt.
    void nodeRemoved(const node* removed)
    {
        if (single)
        {
            if (removed == current) current = nullptr;
            return;
        }
        for (uint16_t i = 0; i < source.GetNumberOfNodes(); i++)
        {
            if (source.GetNode(i) != removed) continue;
            if (i < nodeIndex) --nodeIndex;
            else if (removed == current) current = nullptr;
            return;
        }
    }

private:
    enum class Phase : uint8_t { open, node, attributes, close, finished };

    nodes& source;
    ArduinoJson::Allocator* allocator;
    node* current = nullptr;  // Node, dessen Attribute gerade folgen
    std::unique_ptr<uint8_t[]> rest;
    size_t restStart = 0;
    size_t restLength = 0;
    uint16_t nodeIndex = 0;
    uint16_t attributeIndex = 0;
    Phase phase = Phase::open;
    bool single = false;
    bool firstNode = true;
    bool nodeEnded = false;  // Das zuletzt geschriebene Stück beendete den Node.

    bool attributeLeft() const
    {
        return current != nullptr && attributeIndex < current->GetNumberOfAttributes();
    }

    bool writeExactly(uint8_t* target, size_t length)
    {
        nodeJson::Buffer out(target, length);
        return writePiece(out) && out.complete();
    }

    // Schaltet nicht weiter, denn jedes Stück wird erst gezählt und dann geschrieben.
    template <typename Output>
    bool writePiece(Output& out)
    {
        switch (phase)
        {
        case Phase::open:
            nodeJson::writeText(out, single ? "{\"node\":" : "{\"nodes\":[");
            return true;
        case Phase::node:
        {
            node* next = single ? current : source.GetNode(nodeIndex);
            if (next == nullptr)
            {
                // Der einzelne Node wurde gerade gelöscht oder es folgt keiner mehr.
                if (single) nodeJson::writeText(out, "null");
                return true;
            }
            if (!firstNode) nodeJson::writeText(out, ",");
            return nodeJson::writeNodeStart(*next, out, allocator);
        }
        case Phase::attributes:
            nodeEnded = !attributeLeft();
            if (nodeEnded)
            {
                nodeJson::writeText(out, "]}");
                return true;
            }
            if (attributeIndex > 0) nodeJson::writeText(out, ",");
            return nodeJson::writeAttribute(*current->GetAttribute(attributeIndex), out, allocator);
        case Phase::close:
            nodeJson::writeText(out, single ? "}" : "]}");
            return true;
        case Phase::finished:
            break;
        }
        return true;
    }

    void advance()
    {
        switch (phase)
        {
        case Phase::open:
            phase = Phase::node;
            break;
        case Phase::node:
            if (!single) current = source.GetNode(nodeIndex);
            attributeIndex = 0;
            firstNode = false;
            phase = current != nullptr ? Phase::attributes : Phase::close;
            break;
        case Phase::attributes:
            if (!nodeEnded)
            {
                ++attributeIndex;
                break;
            }
            if (single)
            {
                phase = Phase::close;
                break;
            }
            // Nach dem Löschen steht unter nodeIndex schon der nächste Node.
            if (current != nullptr) ++nodeIndex;
            current = nullptr;
            phase = Phase::node;
            break;
        case Phase::close:
            phase = Phase::finished;
            break;
        case Phase::finished:
            break;
        }
    }
};

// Verpackt einen NodeStream in WebSocket-Fragmente und schreibt sie direkt in
// die TCP-Verbindung. Die Webserver-Bibliothek kann nur fertige Nachrichten senden.
class NodeSender
{
public:
    // Muss samt Kopf in den TCP-Sendepuffer passen. Beim ESP8266 sind das 1072 Byte.
    static constexpr size_t frameSize = 1024;

    template <typename... Args>
    explicit NodeSender(Args&&... args)
        : stream(static_cast<Args&&>(args)...), frame(new (std::nothrow) uint8_t[frameSize]) {}

    bool valid() const { return frame != nullptr; }
    bool started() const { return !first; }
    bool done() const { return length == 0 && stream.done(); }
    // Wahr, wenn zuletzt der Speicher für das nächste Stück fehlte.
    bool outOfMemory() const { return starved; }
    void nodeRemoved(const node* removed) { stream.nodeRemoved(removed); }

    // Sendet, soviel gerade in die Verbindung passt. Darf nur laufen, wenn sonst
    // niemand Daten in dieselbe Verbindung schreibt.
    template <typename Tcp>
    void send(Tcp& tcp, uint8_t flags)
    {
        starved = false;
        if (!tcp.canSend()) return;
        bool added = false;
        // Bestätigungen für diese Fragmente rufen send() erneut auf. Ohne die
        // Grenze liefe es bei schnellem Netz durch und hielte loop() auf.
        for (int frames = 0; frames < maxFrames && !done(); frames++)
        {
            if (length == 0 && !fill())
            {
                starved = true;
                break;
            }
            // Nur ganze Fragmente, damit kein Kontrollrahmen dazwischengerät.
            if (tcp.space() < length) break;
            const size_t size = tcp.add(reinterpret_cast<const char*>(frame.get() + start), length, flags);
            if (size == 0) break;
            added = true;
            start += size;
            length -= size;
            if (length > 0) break;
        }
        if (added) tcp.send();
    }

private:
    static constexpr size_t maxHeader = 4;
    static constexpr int maxFrames = 4;

    NodeStream stream;
    std::unique_ptr<uint8_t[]> frame;
    size_t start = 0;
    size_t length = 0;
    bool first = true;
    bool starved = false;

    bool fill()
    {
        const size_t size = stream.read(frame.get() + maxHeader, frameSize - maxHeader);
        if (size == 0) return false;
        // RFC 6455: Text beim ersten Fragment, danach Fortsetzung. Bis 125 Byte
        // muss die Länge im kurzen Kopf stehen.
        const uint8_t type = (first ? 0x01 : 0x00) | (stream.done() ? 0x80 : 0x00);
        first = false;
        if (size < 126)
        {
            start = maxHeader - 2;
            frame[start + 1] = static_cast<uint8_t>(size);
        }
        else
        {
            start = 0;
            frame[1] = 126;
            frame[2] = static_cast<uint8_t>(size >> 8);
            frame[3] = static_cast<uint8_t>(size & 0xFF);
        }
        frame[start] = type;
        length = size + maxHeader - start;
        return true;
    }
};
