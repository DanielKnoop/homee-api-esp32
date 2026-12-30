#pragma once
// Kleiner lwIP-Ersatz für die Host-Tests von DiscoveryUdp. Zählt offene
// Puffer und Sockets, damit fehlende oder doppelte Freigaben auffallen.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

using u8_t = uint8_t;
using u16_t = uint16_t;
using err_t = int;
constexpr err_t ERR_OK = 0;
constexpr err_t ERR_USE = -8;
struct ip_addr_t { uint32_t addr; };
inline const ip_addr_t anyAddress{0};
#define IP_ADDR_ANY (&anyAddress)
enum pbuf_layer { PBUF_TRANSPORT };
enum pbuf_type { PBUF_RAM };

// Ein Paket kann wie bei lwIP aus mehreren Teilen bestehen.
struct pbuf { std::vector<std::string> parts; u16_t tot_len; };
struct udp_pcb;
using udp_recv_fn = void (*)(void*, udp_pcb*, pbuf*, const ip_addr_t*, u16_t);
struct udp_pcb { u16_t port; udp_recv_fn receive; void* arg; };

namespace lwipMock {
inline int openBuffers = 0;
inline int openSockets = 0;
inline bool failNew = false;
inline bool failBind = false;
inline bool failAlloc = false;
inline udp_pcb* socket = nullptr;
struct Sent { std::string data; uint32_t address; u16_t port; };
inline std::vector<Sent> sent;

inline pbuf* packet(std::vector<std::string> parts)
{
    size_t length = 0;
    for (const auto& part : parts) length += part.size();
    ++openBuffers;
    return new pbuf{std::move(parts), u16_t(length)};
}
} // namespace lwipMock

inline udp_pcb* udp_new()
{
    if (lwipMock::failNew) return nullptr;
    ++lwipMock::openSockets;
    return lwipMock::socket = new udp_pcb{};
}
inline err_t udp_bind(udp_pcb* pcb, const ip_addr_t*, u16_t port)
{
    pcb->port = port;
    return lwipMock::failBind ? ERR_USE : ERR_OK;
}
inline void udp_recv(udp_pcb* pcb, udp_recv_fn receive, void* arg)
{
    pcb->receive = receive;
    pcb->arg = arg;
}
inline void udp_remove(udp_pcb* pcb)
{
    --lwipMock::openSockets;
    lwipMock::socket = nullptr;
    delete pcb;
}
inline pbuf* pbuf_alloc(pbuf_layer, u16_t length, pbuf_type)
{
    return lwipMock::failAlloc ? nullptr : lwipMock::packet({std::string(length, '\0')});
}
inline u8_t pbuf_free(pbuf* p)
{
    --lwipMock::openBuffers;
    delete p;
    return 1;
}
inline u16_t pbuf_copy_partial(const pbuf* p, void* target, u16_t length, u16_t offset)
{
    std::string all;
    for (const auto& part : p->parts) all += part;
    const std::string piece = all.substr(offset, length);
    std::copy(piece.begin(), piece.end(), static_cast<char*>(target));
    return u16_t(piece.size());
}
inline err_t pbuf_take(pbuf* p, const void* data, u16_t length)
{
    p->parts = {std::string(static_cast<const char*>(data), length)};
    return ERR_OK;
}
inline err_t udp_sendto(udp_pcb*, pbuf* p, const ip_addr_t* address, u16_t port)
{
    lwipMock::sent.push_back({p->parts.at(0), address->addr, port});
    return ERR_OK;
}
