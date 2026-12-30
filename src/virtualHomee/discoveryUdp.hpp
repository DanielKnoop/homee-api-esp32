#pragma once

#include <Arduino.h>
#include <lwip/udp.h>
#include <functional>
#include <utility>

// Beantwortet die homee-Suche auf dem ESP8266. Nutzt lwIP aus dem Core
// direkt und ersetzt die nicht mehr gepflegte Bibliothek ESPAsyncUDP.
// Der ESP32 verwendet weiterhin AsyncUDP aus seinem Core.
class DiscoveryUdp
{
public:
    // Bekommt den empfangenen Text und liefert die Antwort.
    // Bei einer leeren Antwort wird nichts gesendet.
    using Handler = std::function<String(const String&)>;

    // Eine Suchanfrage enthält nur die homee-ID. Längere Pakete werden
    // verworfen, damit sie den knappen Stack des ESP8266 nicht belasten.
    static constexpr size_t maxLength = 255;

    DiscoveryUdp() = default;
    DiscoveryUdp(const DiscoveryUdp&) = delete;
    DiscoveryUdp& operator=(const DiscoveryUdp&) = delete;
    ~DiscoveryUdp() { close(); }

    bool listen(uint16_t port, Handler newHandler)
    {
        close();
        handler = std::move(newHandler);
        pcb = udp_new();
        if (pcb == nullptr) return false;
        if (udp_bind(pcb, IP_ADDR_ANY, port) != ERR_OK)
        {
            close();
            return false;
        }
        udp_recv(pcb, &DiscoveryUdp::receive, this);
        return true;
    }

    void close()
    {
        if (pcb != nullptr) udp_remove(pcb);
        pcb = nullptr;
    }

private:
    // lwIP übergibt den Puffer an diese Funktion, sie muss ihn freigeben.
    static void receive(void* arg, udp_pcb* pcb, pbuf* packet, const ip_addr_t* address, u16_t port)
    {
        if (packet == nullptr) return;

        char text[maxLength + 1];
        const bool fits = packet->tot_len <= maxLength;
        if (fits)
        {
            const size_t length = pbuf_copy_partial(packet, text, packet->tot_len, 0);
            text[length] = '\0';
        }
        // Die Adresse kann im Paket liegen und wird deshalb vorher kopiert.
        const ip_addr_t remote = *address;
        pbuf_free(packet);
        if (!fits) return;

        const String reply = static_cast<DiscoveryUdp*>(arg)->handler(String(text));
        if (reply.length() == 0) return;

        pbuf* out = pbuf_alloc(PBUF_TRANSPORT, reply.length(), PBUF_RAM);
        if (out == nullptr) return;
        pbuf_take(out, reply.c_str(), reply.length());
        udp_sendto(pcb, out, &remote, port);
        pbuf_free(out);
    }

    udp_pcb* pcb = nullptr;
    Handler handler;
};
