#include <unity.h>
#include <stdlib.h>
#include <string>
#include "virtualHomee/nodeJson.hpp"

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

// Das Ergebnis muss Byte für Byte dem bisherigen Aufbau entsprechen.
void check_same_as_document(int nodeCount, int attributeCount)
{
    nodes all;
    fill(all, nodeCount, attributeCount);
    JsonDocument doc;
    all.GetJSONArray(doc["nodes"].to<JsonArray>());
    Text expected;
    serializeJson(doc, expected);

    Text actual;
    TEST_ASSERT_TRUE(nodeJson::writeNodes(all, actual));
    TEST_ASSERT_EQUAL_STRING(expected.value.c_str(), actual.value.c_str());

    nodeJson::Counter counter;
    TEST_ASSERT_TRUE(nodeJson::writeNodes(all, counter));
    TEST_ASSERT_EQUAL(expected.value.size(), counter.length);
}

void test_same_output()
{
    check_same_as_document(0, 0);
    check_same_as_document(1, 0);
    check_same_as_document(2, 1);
    check_same_as_document(3, 40);
}

void test_out_of_memory_is_reported()
{
    nodes all;
    fill(all, 2, 3);
    int failures = 0;
    for (int limit = 0; limit < 200; limit++)
    {
        LimitedAllocator allocator(limit);
        Text out;
        if (nodeJson::writeNodes(all, out, &allocator))
        {
            // Wird Erfolg gemeldet, muss das JSON vollständig sein.
            Text expected;
            TEST_ASSERT_TRUE(nodeJson::writeNodes(all, expected));
            TEST_ASSERT_EQUAL_STRING(expected.value.c_str(), out.value.c_str());
            TEST_ASSERT_GREATER_THAN(0, failures);
            return;
        }
        ++failures;
    }
    TEST_FAIL_MESSAGE("Kein erfolgreicher Durchlauf");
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
    RUN_TEST(test_out_of_memory_is_reported);
    RUN_TEST(test_buffer_is_bounded);
    return UNITY_END();
}
