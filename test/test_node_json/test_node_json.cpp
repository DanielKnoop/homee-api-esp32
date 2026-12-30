#include <unity.h>
#include <stdlib.h>
#include <set>
#include <string>
#include "virtualHomee/nodeStream.hpp"

namespace {
struct Text
{
    std::string value;
    size_t write(uint8_t c) { value += char(c); return 1; }
    size_t write(const uint8_t* data, size_t size)
    {
        value.append(reinterpret_cast<const char*>(data), size);
        return size;
    }
};

// Verweigert nach einer festen Anzahl von Anforderungen weiteren Speicher.
struct LimitedAllocator : ArduinoJson::Allocator
{
    int remaining;
    explicit LimitedAllocator(int count) : remaining(count) {}
    void* allocate(size_t size) override { return remaining-- > 0 ? malloc(size) : nullptr; }
    void deallocate(void* pointer) override { free(pointer); }
    void* reallocate(void* pointer, size_t size) override { return realloc(pointer, size); }
};

void fill(nodes& all, int nodeCount, int attributeCount)
{
    for (int i = 0; i < nodeCount; i++)
    {
        node* n = new node(10 + i, 1, "Küche \"Nord\"");
        for (int j = 0; j < attributeCount; j++)
        {
            nodeAttributes* a = n->AddAttributes(new nodeAttributes(5));
            a->setUnit("°C");
            a->setCurrentValue(j + 0.5);
        }
        all.AddNode(n);
    }
}

std::string asDocument(nodes& all)
{
    JsonDocument doc;
    all.GetJSONArray(doc["nodes"].to<JsonArray>());
    Text out;
    serializeJson(doc, out);
    return out.value;
}

std::string readAll(NodeStream& stream, size_t chunk)
{
    std::string result;
    std::string buffer(chunk, '\0');
    while (!stream.done())
    {
        const size_t size = stream.read(reinterpret_cast<uint8_t*>(&buffer[0]), chunk);
        if (size == 0) TEST_FAIL_MESSAGE("Kein Fortschritt");
        result.append(buffer, 0, size);
    }
    return result;
}

// Das Ergebnis muss Byte für Byte dem Aufbau in einem Dokument entsprechen,
// egal wie klein die Stücke sind.
void check_same_as_document(int nodeCount, int attributeCount)
{
    nodes all;
    fill(all, nodeCount, attributeCount);
    const std::string expected = asDocument(all);
    for (size_t chunk : {1, 7, 125, 126, 1020, 100000})
    {
        NodeStream stream(all);
        TEST_ASSERT_EQUAL_STRING(expected.c_str(), readAll(stream, chunk).c_str());
    }
}

void test_same_output()
{
    check_same_as_document(0, 0);
    check_same_as_document(1, 0);
    check_same_as_document(2, 1);
    check_same_as_document(3, 40);
}

void test_more_than_255()
{
    check_same_as_document(1, 300);
    check_same_as_document(300, 1);
}

void test_single_node()
{
    nodes all;
    fill(all, 2, 3);
    Text expected;
    nodeJson::writeText(expected, "{\"node\":");
    TEST_ASSERT_TRUE(nodeJson::writeNode(*all.GetNode(1), expected));
    nodeJson::writeText(expected, "}");
    NodeStream stream(all, all.GetNode(1));
    TEST_ASSERT_EQUAL_STRING(expected.value.c_str(), readAll(stream, 100).c_str());
}

void test_default_ids_are_unique()
{
    node first(1, 1, "a");
    node second(2, 1, "b");
    std::set<uint32_t> ids;
    for (int i = 0; i < 300; i++)
    {
        ids.insert(first.AddAttributes(new nodeAttributes(5))->getId());
        ids.insert(second.AddAttributes(new nodeAttributes(5))->getId());
    }
    TEST_ASSERT_EQUAL(600, ids.size());
    // Gekoppelte homees kennen diese IDs.
    TEST_ASSERT_EQUAL(101, first.GetAttribute(0)->getId());
    TEST_ASSERT_EQUAL(201, first.GetAttribute(100)->getId());
    TEST_ASSERT_EQUAL(202, second.GetAttribute(0)->getId());
    TEST_ASSERT_EQUAL(300, first.GetNumberOfAttributes());
    JsonDocument doc;
    first.GetAttribute(299)->GetJSONObject(doc.to<JsonObject>());
    TEST_ASSERT_EQUAL(299, doc["instance"].as<int>());
}

// Nach jedem möglichen Fortschritt einen Node löschen: Das JSON bleibt gültig,
// und alle übrigen Nodes kommen genau einmal vor.
void test_remove_while_streaming()
{
    for (int removed = 0; removed < 3; removed++)
    {
        for (int before = 0; ; before++)
        {
            nodes all;
            fill(all, 3, 2);
            NodeStream stream(all);
            std::string text;
            uint8_t buffer[50];
            for (int i = 0; i < before && !stream.done(); i++)
            {
                const size_t size = stream.read(buffer, sizeof(buffer));
                text.append(reinterpret_cast<char*>(buffer), size);
            }
            const bool finished = stream.done();
            stream.nodeRemoved(all.GetNode(removed));
            all.RemoveNodeById(10 + removed);
            text += readAll(stream, sizeof(buffer));

            JsonDocument doc;
            TEST_ASSERT_FALSE(bool(deserializeJson(doc, text)));
            int seen[3] = {0, 0, 0};
            for (JsonObject n : doc["nodes"].as<JsonArray>())
            {
                const int index = n["id"].as<int>() - 10;
                seen[index]++;
                if (index != removed) TEST_ASSERT_EQUAL(2, n["attributes"].size());
            }
            for (int i = 0; i < 3; i++)
            {
                if (i == removed) TEST_ASSERT_LESS_OR_EQUAL(1, seen[i]);
                else TEST_ASSERT_EQUAL(1, seen[i]);
            }
            if (finished) break;
        }
    }
}

// Werte ändern sich, während ein Attribut erst halb gesendet ist.
void test_change_while_streaming()
{
    nodes all;
    fill(all, 2, 5);
    NodeStream stream(all);
    std::string text;
    uint8_t buffer[30];
    double value = 1;
    while (!stream.done())
    {
        const size_t size = stream.read(buffer, sizeof(buffer));
        text.append(reinterpret_cast<char*>(buffer), size);
        value = value > 1e9 ? 1 : value * 10;
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 5; j++) all.GetNode(i)->GetAttribute(j)->setCurrentValue(value);
    }
    JsonDocument doc;
    TEST_ASSERT_FALSE(bool(deserializeJson(doc, text)));
    TEST_ASSERT_EQUAL(5, doc["nodes"][1]["attributes"].size());
}

// Fehlt zwischendurch Speicher, geht es danach an derselben Stelle weiter.
void test_out_of_memory_is_resumed()
{
    nodes all;
    fill(all, 2, 3);
    const std::string expected = asDocument(all);
    int failures = 0;
    for (int limit = 0; limit < 50; limit++)
    {
        LimitedAllocator allocator(limit);
        NodeStream stream(all, &allocator);
        std::string text;
        uint8_t buffer[100];
        while (!stream.done())
        {
            const size_t size = stream.read(buffer, sizeof(buffer));
            text.append(reinterpret_cast<char*>(buffer), size);
            if (size > 0) continue;
            ++failures;
            allocator.remaining = 1000;
        }
        TEST_ASSERT_EQUAL_STRING(expected.c_str(), text.c_str());
    }
    TEST_ASSERT_GREATER_THAN(0, failures);
}

// Verbindung mit begrenztem Sendepuffer. add() prüft wie lwIP den Platz.
struct FakeTcp
{
    size_t room = 0;
    int sends = 0;
    bool refuse = false;
    std::string wire;
    bool canSend() const { return room > 0; }
    size_t space() const { return room; }
    size_t add(const char* data, size_t size, uint8_t)
    {
        if (refuse) return 0;
        TEST_ASSERT_LESS_OR_EQUAL(room, size);
        wire.append(data, size);
        room -= size;
        return size;
    }
    bool send() { ++sends; return true; }
};

// Setzt die Fragmente nach RFC 6455 wieder zusammen.
std::string decode(const std::string& wire, int& frames)
{
    std::string text;
    size_t position = 0;
    bool final = false;
    frames = 0;
    while (position < wire.size())
    {
        TEST_ASSERT_FALSE(final);
        const uint8_t type = wire[position];
        final = (type & 0x80) != 0;
        TEST_ASSERT_EQUAL(frames == 0 ? 1 : 0, type & 0x7F);
        size_t length = uint8_t(wire[position + 1]);
        position += 2;
        if (length == 126)
        {
            length = uint8_t(wire[position]) * 256 + uint8_t(wire[position + 1]);
            TEST_ASSERT_GREATER_THAN(125, length);
            position += 2;
        }
        else TEST_ASSERT_LESS_THAN(126, length);
        TEST_ASSERT_LESS_OR_EQUAL(wire.size() - position, length);
        text.append(wire, position, length);
        position += length;
        ++frames;
    }
    TEST_ASSERT_TRUE(final);
    return text;
}

void test_frames()
{
    for (int attributeCount : {0, 1, 3, 4, 100})
    {
        nodes all;
        fill(all, 2, attributeCount);
        const std::string expected = asDocument(all);
        for (size_t window : {1072, 2920, 5744})
        {
            NodeSender sender(all);
            TEST_ASSERT_TRUE(sender.valid());
            FakeTcp tcp;
            for (int round = 0; !sender.done(); round++)
            {
                TEST_ASSERT_LESS_THAN(1000, round);
                tcp.room = round % 3 == 0 ? window / 2 : window;
                tcp.refuse = round % 5 == 1;
                sender.send(tcp, 0);
            }
            int frames = 0;
            TEST_ASSERT_EQUAL_STRING(expected.c_str(), decode(tcp.wire, frames).c_str());
            TEST_ASSERT_GREATER_THAN(0, tcp.sends);
        }
    }
}

// Jede Gesamtlänge, damit das letzte Fragment auch kurz und genau 125 Byte lang ist.
void test_every_length()
{
    for (int extra = 0; extra < 1100; extra++)
    {
        nodes all;
        fill(all, 1, 1);
        all.GetNode(0)->setNote(std::string(extra, 'x'));
        NodeSender sender(all);
        FakeTcp tcp;
        while (!sender.done())
        {
            tcp.room = 1072;
            sender.send(tcp, 0);
        }
        int frames = 0;
        TEST_ASSERT_EQUAL_STRING(asDocument(all).c_str(), decode(tcp.wire, frames).c_str());
    }
}

void test_buffer_is_bounded()
{
    uint8_t data[6] = {0, 0, 0, 0, 0, 0xaa};
    nodeJson::Buffer exact(data, 5);
    nodeJson::writeText(exact, "12345");
    TEST_ASSERT_TRUE(exact.complete());
    nodeJson::writeText(exact, "6");
    TEST_ASSERT_FALSE(exact.complete());
    TEST_ASSERT_EQUAL_HEX8(0xaa, data[5]);

    nodeJson::Buffer shorter(data, 5);
    nodeJson::writeText(shorter, "1234");
    TEST_ASSERT_FALSE(shorter.complete());
}
} // namespace

void setUp() {}
void tearDown() {}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_same_output);
    RUN_TEST(test_more_than_255);
    RUN_TEST(test_single_node);
    RUN_TEST(test_default_ids_are_unique);
    RUN_TEST(test_remove_while_streaming);
    RUN_TEST(test_change_while_streaming);
    RUN_TEST(test_out_of_memory_is_resumed);
    RUN_TEST(test_frames);
    RUN_TEST(test_every_length);
    RUN_TEST(test_buffer_is_bounded);
    return UNITY_END();
}
