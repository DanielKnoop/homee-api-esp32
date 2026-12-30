#include <unity.h>
#include "virtualHomee/discoveryUdp.hpp"

namespace {
String answer(const String& message)
{
    return message == "ESP1" ? String("initialized:ESP1:ESP1:homee") : String();
}

void deliver(std::vector<std::string> parts)
{
    // Die Adresse wird wie bei lwIP nur für die Dauer des Aufrufs übergeben.
    const ip_addr_t remote{42};
    udp_pcb* pcb = lwipMock::socket;
    pcb->receive(pcb->arg, pcb, lwipMock::packet(std::move(parts)), &remote, 5000);
    TEST_ASSERT_EQUAL(0, lwipMock::openBuffers);
}

void test_reply()
{
    DiscoveryUdp udp;
    TEST_ASSERT_TRUE(udp.listen(15263, answer));
    TEST_ASSERT_EQUAL(15263, lwipMock::socket->port);
    deliver({"ESP1"});
    TEST_ASSERT_EQUAL(1, lwipMock::sent.size());
    TEST_ASSERT_EQUAL_STRING("initialized:ESP1:ESP1:homee", lwipMock::sent[0].data.c_str());
    TEST_ASSERT_EQUAL(42, lwipMock::sent[0].address);
    TEST_ASSERT_EQUAL(5000, lwipMock::sent[0].port);
}

void test_split_packet()
{
    DiscoveryUdp udp;
    udp.listen(15263, answer);
    deliver({"ES", "P1"});
    TEST_ASSERT_EQUAL(1, lwipMock::sent.size());
}

void test_ignored_packets()
{
    DiscoveryUdp udp;
    udp.listen(15263, answer);
    deliver({"OTHER"});
    deliver({""});
    udp_pcb* pcb = lwipMock::socket;
    pcb->receive(pcb->arg, pcb, nullptr, nullptr, 0);
    TEST_ASSERT_EQUAL(0, lwipMock::sent.size());
}

void test_length_limit()
{
    size_t received = 0;
    DiscoveryUdp udp;
    udp.listen(15263, [&](const String& message) { received = message.length(); return String(); });
    deliver({std::string(DiscoveryUdp::maxLength + 1, 'x')});
    TEST_ASSERT_EQUAL(0, received);
    deliver({std::string(DiscoveryUdp::maxLength, 'x')});
    TEST_ASSERT_EQUAL(DiscoveryUdp::maxLength, received);
}

void test_restart_and_errors()
{
    {
        DiscoveryUdp udp;
        lwipMock::failNew = true;
        TEST_ASSERT_FALSE(udp.listen(15263, answer));
        lwipMock::failNew = false;
        lwipMock::failBind = true;
        TEST_ASSERT_FALSE(udp.listen(15263, answer));
        TEST_ASSERT_EQUAL(0, lwipMock::openSockets);
        lwipMock::failBind = false;
        TEST_ASSERT_TRUE(udp.listen(15263, answer));
        TEST_ASSERT_TRUE(udp.listen(15263, answer));
        TEST_ASSERT_EQUAL(1, lwipMock::openSockets);
        lwipMock::failAlloc = true;
        deliver({"ESP1"});
        TEST_ASSERT_EQUAL(0, lwipMock::sent.size());
        lwipMock::failAlloc = false;
        udp.close();
        udp.close();
        TEST_ASSERT_EQUAL(0, lwipMock::openSockets);
        TEST_ASSERT_TRUE(udp.listen(15263, answer));
        deliver({"ESP1"});
        TEST_ASSERT_EQUAL(1, lwipMock::sent.size());
    }
    TEST_ASSERT_EQUAL(0, lwipMock::openSockets);
}
} // namespace

void setUp() { lwipMock::sent.clear(); }
void tearDown() {}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_reply);
    RUN_TEST(test_split_packet);
    RUN_TEST(test_ignored_packets);
    RUN_TEST(test_length_limit);
    RUN_TEST(test_restart_and_errors);
    return UNITY_END();
}
