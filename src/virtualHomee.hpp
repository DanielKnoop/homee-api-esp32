#pragma once

// Note: ARDUINOJSON_POSITIVE_EXPONENTIATION_THRESHOLD is deliberately left at
// its default (1e7). Raising it to 1e9 — as this header did until now — is
// unsafe with ArduinoJson 7.4.3: values that fit exactly in a float are stored
// as one, which gives decomposeFloat() six decimal places to work with. It
// subtracts one per integral digit, so eight or more digits make the count
// negative, and writeDecimals() then runs `while (width--)` on an int8_t for
// 255 iterations past a 16-byte stack buffer. Verified on an ESP32-D0WDQ6:
// serializing 16777215 produced 149 bytes of corrupt JSON containing raw stack
// contents instead of the expected 14.
//
// Large exact values are kept readable by nodeAttributes::GetJSONObject(),
// which serializes integral numbers as integers — see the note there.

#if defined(ESP32)
#include <WiFi.h>
#include <AsyncTCP.h>
#include <AsyncUDP.h>
#elif defined(ESP8266)
#include <ESP8266WiFi.h>
#include <ESPAsyncTCP.h>
#include "virtualHomee/discoveryUdp.hpp"
#endif

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <AsyncWebSocket.h>
#include <memory>
#include <time.h>
#include <vector>

#if defined(ESP32)
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <atomic>
#define VHIH_MUTEX_TAKE(m) xSemaphoreTake(m, portMAX_DELAY)
#define VHIH_MUTEX_GIVE(m) xSemaphoreGive(m)
#else
// ESP8266 is single-core — no mutex needed
#define VHIH_MUTEX_TAKE(m) (void)0
#define VHIH_MUTEX_GIVE(m) (void)0
#endif

#include "ArduinoJson.h"
#include "virtualHomee/nodes.hpp"
#include "virtualHomee/nodeStream.hpp"

class virtualHomee
{
private:
    String homeeId;
    String version;
    const char* access_token = "iK8sd0SmfulPqbnsXYqqzebLrGb0tWjaNKFmt7jHfrz1Fkj1aRwJWWc7uFnElKjs";

    AsyncWebServer server;
    AsyncWebSocket& ws;  // Gehört nach addHandler() dem Server, der es auch löscht.
#if defined(ESP32)
    AsyncUDP udp;
#else
    DiscoveryUdp udp;
#endif

    nodes nds;
    bool firstStart = true;
    bool running = false;  // Zwischen start() und stop() wahr.

    // Nodes, die der Reihe nach an einen Client gehen. Solange es dieses Objekt
    // gibt, warten andere Nachrichten an ihn, weil sie sonst zwischen die
    // Fragmente gerieten.
    struct Transfer
    {
        struct Job
        {
            bool allNodes;
            int32_t nodeId;
        };
        std::vector<Job> jobs;
        std::unique_ptr<NodeSender> sender;            // läuft gerade
        std::vector<AsyncWebSocketSharedBuffer> waiting;
        std::vector<uint32_t> changedAttributes;       // nur der letzte Stand wird gesendet
        bool flushed = true;                           // seit dem letzten Job alles Wartende gesendet
        uint32_t starvedSince = 0;                     // 0: Speicher reicht
    };
    struct Connection
    {
        uint32_t id;
        AsyncWebSocketClient* client;
        std::unique_ptr<Transfer> transfer;
    };

    // Reusable TX buffer — protected by _mutex on ESP32.
    // Eliminates per-message heap allocation in the hot path.
#if defined(ESP32)
    // _mutex schützt die Nodes, _txBuf und die Reihenfolge beim Senden.
    // _clientsMutex schützt connections und hält deren Clients am Leben. Es wird
    // immer nach _mutex genommen. Wer es hält, darf keine Funktion aufrufen, die
    // einen Client trennen kann, denn clientDisconnected() braucht es ebenfalls.
    SemaphoreHandle_t _mutex = xSemaphoreCreateMutex();
    SemaphoreHandle_t _clientsMutex = xSemaphoreCreateMutex();
    std::atomic<size_t> numberOfWSClients{0};
    std::atomic<int> _waitingCalls{0};  // Aufrufe, die auf _mutex warten
#else
    size_t numberOfWSClients = 0;
#endif
    std::vector<uint8_t> _txBuf;
    std::vector<Connection> connections;

    void getSettings(JsonObject jsonDoc);
    void startDiscoveryService();
    void stopDiscoveryService();
    String getUrlParameterValue(const String& url,const String& parameterName);
    void sendWSMessage(JsonDocument& doc, AsyncWebSocketClient *client);
    bool writeAttributeMessage(nodeAttributes* attribute);
    void sendToAll(const AsyncWebSocketSharedBuffer& message, uint32_t attributeId);
    void sendToClient(uint32_t id, const AsyncWebSocketSharedBuffer& message, uint32_t attributeId);
    void requestNodes(uint32_t id, Transfer::Job job);
    void continueTransfer(uint32_t id);
    bool prepareNext(uint32_t id, AsyncWebSocketSharedBuffer& message, uint32_t& attributeId, bool& giveUp);
    static bool starvedTooLong(Transfer& transfer);
    Connection* findConnection(uint32_t id);
    std::vector<uint32_t> getClientIds();
    bool transferRunning();
    void lockForCall();
    void letCallsPass();
    void clientConnected(AsyncWebSocketClient* client);
    void clientDisconnected(uint32_t id);
    void closeClients(uint16_t code = 0, const char* message = nullptr);
    void initializeWebServer();
    void initializeWebsocketServer();
    static void handleHttpPostRequest(virtualHomee* context, AsyncWebServerRequest *request);
    static void handleHttpOptionsAccessToken(AsyncWebServerRequest *request);
public:
    void start();
    void stop();
    void addNode(node* n);
    void removeNodeById(uint32_t node_id);
    node* getNodeById(int32_t node_id);
    nodeAttributes* getAttributeById(uint32_t _id);
    void updateAttribute(nodeAttributes* _nodeAttribute);
    void updateAttributeValue(nodeAttributes* _nodeAttribute, double _newValue);
    void updateAttributeData(nodeAttributes* _nodeAttribute, const String& _data);
    void updateNode(node* _node);
    size_t getNumberOfWSClients();
    String getHomeeId();
    void setHomeeId(const String& _homeeId);
    // Version this vhih reports to the hub (GET:Settings and compatibility_check).
    // Override before start() if your hub disagrees with the default.
    String getVersion();
    void setVersion(const String& _version);

    virtualHomee();
    virtualHomee(const String& _homeeId);
    ~virtualHomee();
};
