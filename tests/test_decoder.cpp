#include "SingleWireDecoder.h"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

using namespace singlewire;

namespace {

int g_failures = 0;

void Check(bool cond, const char* msg, int line) {
    if (!cond) {
        std::cerr << "[FAIL] line " << line << ": " << msg << "\n";
        ++g_failures;
    }
}

void CheckNear(double actual, double expected, double eps, const char* msg, int line) {
    if (std::fabs(actual - expected) > eps) {
        std::cerr << "[FAIL] line " << line << ": " << msg
                  << " (actual=" << actual << ", expected=" << expected << ")\n";
        ++g_failures;
    }
}

#define EXPECT_TRUE(cond) Check((cond), #cond, __LINE__)
#define EXPECT_EQ(a, b) Check(((a) == (b)), #a " == " #b, __LINE__)
#define EXPECT_NEAR(a, b, eps) CheckNear((a), (b), (eps), #a " ~= " #b, __LINE__)

class PulseFeeder {
public:
    PulseFeeder(SingleWireDecoder& dec, uint32_t sample_rate_hz)
        : mDecoder(dec), mSampleRateHz(sample_rate_hz) {}

    void Push(bool is_high, double duration_us, std::vector<DecodedPacket>& out) {
        const uint64_t samples = static_cast<uint64_t>(std::llround(duration_us * 1e-6 * mSampleRateHz));
        const uint64_t end = mCursor + (samples > 0 ? samples : 1);
        mDecoder.ProcessPulse(is_high, mCursor, end, out);
        mCursor = end;
    }

    void PushDhtPacket(const uint8_t bytes[5], double start_low_us,
                       std::vector<DecodedPacket>& out,
                       double low_bit_us = 50.0, double zero_high_us = 27.0, double one_high_us = 70.0) {
        Push(true, 5000.0, out);          // Idle HIGH
        Push(false, start_low_us, out);   // Host Start LOW
        Push(true, 30.0, out);            // Host Release HIGH
        Push(false, 80.0, out);           // Sensor ACK LOW
        Push(true, 80.0, out);            // Sensor ACK HIGH
        for (int b = 0; b < 5; ++b) {
            for (int bit = 7; bit >= 0; --bit) {
                const bool one = ((bytes[b] >> bit) & 1U) != 0;
                Push(false, low_bit_us, out);
                Push(true, one ? one_high_us : zero_high_us, out);
            }
        }
        Push(false, 50.0, out);           // Trailing 50 us LOW
        Push(true, 5000.0, out);          // Return to idle
    }

private:
    SingleWireDecoder& mDecoder;
    uint32_t mSampleRateHz = 1000000;
    uint64_t mCursor = 0;
};

void TestDht11PositiveAndNegativeAndChecksumError() {
    DecoderConfig cfg;
    cfg.mode = ProtocolMode::DHT11;
    cfg.bit_threshold_us = 48.0;

    SingleWireDecoder dec(cfg, 1000000);
    PulseFeeder feeder(dec, 1000000);
    std::vector<DecodedPacket> packets;

    // 1) Normal DHT11: RH=60.0%, T=25.3 C
    const uint8_t p1[5] = {60, 0, 25, 3, static_cast<uint8_t>(60 + 0 + 25 + 3)};
    feeder.PushDhtPacket(p1, 18500.0, packets);
    EXPECT_EQ(packets.size(), 1U);
    if (packets.size() == 1U) {
        EXPECT_EQ(packets[0].error, PacketError::None);
        EXPECT_TRUE(packets[0].has_ack);
        EXPECT_TRUE(packets[0].has_dht_values);
        EXPECT_TRUE(packets[0].has_checksum);
        EXPECT_TRUE(packets[0].checksum_ok);
        EXPECT_NEAR(packets[0].humidity, 60.0, 1e-6);
        EXPECT_NEAR(packets[0].temperature, 25.3, 1e-6);
        EXPECT_EQ(FormatHexBytes(packets[0].bytes), "3C 00 19 03 58");
    }

    // 2) Negative DHT11 V1.3+: RH=42.5%, T=-10.1 C (b2=10, b3=0x81)
    packets.clear();
    const uint8_t p2[5] = {42, 5, 10, 0x81, static_cast<uint8_t>((42 + 5 + 10 + 0x81) & 0xFF)};
    feeder.PushDhtPacket(p2, 20000.0, packets);
    EXPECT_EQ(packets.size(), 1U);
    if (packets.size() == 1U) {
        EXPECT_EQ(packets[0].error, PacketError::None);
        EXPECT_TRUE(packets[0].checksum_ok);
        EXPECT_NEAR(packets[0].humidity, 42.5, 1e-6);
        EXPECT_NEAR(packets[0].temperature, -10.1, 1e-6);
    }

    // 3) Checksum mismatch
    packets.clear();
    const uint8_t p3[5] = {50, 0, 20, 0, 71}; // expected 70
    feeder.PushDhtPacket(p3, 18000.0, packets);
    EXPECT_EQ(packets.size(), 1U);
    if (packets.size() == 1U) {
        EXPECT_EQ(packets[0].error, PacketError::None);
        EXPECT_TRUE(packets[0].has_checksum);
        EXPECT_TRUE(!packets[0].checksum_ok);
        EXPECT_EQ(packets[0].checksum_received, 71U);
        EXPECT_EQ(packets[0].checksum_expected, 70U);
    }
}

void TestDht22PositiveAndNegative() {
    DecoderConfig cfg;
    cfg.mode = ProtocolMode::DHT22;
    cfg.bit_threshold_us = 48.0;

    SingleWireDecoder dec(cfg, 4000000); // 4 MHz
    PulseFeeder feeder(dec, 4000000);
    std::vector<DecodedPacket> packets;

    // 1) RH=65.2% (0x028C), T=24.6 C (0x00F6)
    const uint8_t p1[5] = {0x02, 0x8C, 0x00, 0xF6, static_cast<uint8_t>((0x02 + 0x8C + 0x00 + 0xF6) & 0xFF)};
    feeder.PushDhtPacket(p1, 1200.0, packets);
    EXPECT_EQ(packets.size(), 1U);
    if (packets.size() == 1U) {
        EXPECT_EQ(packets[0].error, PacketError::None);
        EXPECT_TRUE(packets[0].checksum_ok);
        EXPECT_NEAR(packets[0].humidity, 65.2, 1e-6);
        EXPECT_NEAR(packets[0].temperature, 24.6, 1e-6);
    }

    // 2) RH=48.7% (0x01E7), T=-10.1 C (0x8065)
    packets.clear();
    const uint8_t p2[5] = {0x01, 0xE7, 0x80, 0x65, static_cast<uint8_t>((0x01 + 0xE7 + 0x80 + 0x65) & 0xFF)};
    feeder.PushDhtPacket(p2, 1000.0, packets);
    EXPECT_EQ(packets.size(), 1U);
    if (packets.size() == 1U) {
        EXPECT_EQ(packets[0].error, PacketError::None);
        EXPECT_TRUE(packets[0].checksum_ok);
        EXPECT_NEAR(packets[0].humidity, 48.7, 1e-6);
        EXPECT_NEAR(packets[0].temperature, -10.1, 1e-6);
    }
}

void TestErrorRecoveryAndPartialPacket() {
    DecoderConfig cfg;
    cfg.mode = ProtocolMode::DHT11;
    cfg.bit_threshold_us = 48.0;

    SingleWireDecoder dec(cfg, 1000000);
    PulseFeeder feeder(dec, 1000000);
    std::vector<DecodedPacket> packets;

    // 1) Host start with no sensor response (stays HIGH for 50 ms)
    feeder.Push(true, 1000.0, packets);
    feeder.Push(false, 19000.0, packets);
    feeder.Push(true, 50000.0, packets);
    EXPECT_EQ(packets.size(), 1U);
    if (packets.size() == 1U) {
        EXPECT_EQ(packets[0].error, PacketError::NoResponse);
    }

    // 2) Truncated packet (only 12 bits then bus times out), immediately followed by a valid packet!
    packets.clear();
    feeder.Push(false, 18500.0, packets);
    feeder.Push(true, 30.0, packets);
    feeder.Push(false, 80.0, packets);
    feeder.Push(true, 80.0, packets);
    for (int i = 0; i < 12; ++i) {
        feeder.Push(false, 50.0, packets);
        feeder.Push(true, (i % 2 == 0) ? 70.0 : 27.0, packets);
    }
    feeder.Push(true, 5000.0, packets); // idle timeout -> flushes partial packet
    // Now send a valid packet
    const uint8_t ok_pkt[5] = {55, 0, 26, 4, static_cast<uint8_t>(55 + 0 + 26 + 4)};
    feeder.PushDhtPacket(ok_pkt, 18500.0, packets);

    EXPECT_EQ(packets.size(), 2U);
    if (packets.size() == 2U) {
        EXPECT_EQ(packets[0].error, PacketError::Timeout);
        EXPECT_EQ(packets[0].bits.size(), 12U);
        EXPECT_EQ(packets[1].error, PacketError::None);
        EXPECT_TRUE(packets[1].checksum_ok);
        EXPECT_NEAR(packets[1].humidity, 55.0, 1e-6);
        EXPECT_NEAR(packets[1].temperature, 26.4, 1e-6);
    }
}

void TestCustomProtocolNecStyleAndLowWidthLsb() {
    // Test 1: NEC IR-like (9 ms LOW start, 4.5 ms HIGH space, NO ACK, 32-bit LSB first, HIGH pulse width threshold 1100 us)
    {
        DecoderConfig cfg;
        cfg.mode = ProtocolMode::Custom;
        cfg.bit_threshold_us = 1100.0;
        cfg.custom_start_min_us = 8000.0;
        cfg.custom_start_polarity = StartPolarity::ActiveLow;
        cfg.custom_expect_ack = false;
        cfg.custom_pulse_encoding = PulseEncoding::HighLongIsOne;
        cfg.custom_data_bits = 32;
        cfg.custom_bit_order = BitOrder::LsbFirst;
        cfg.custom_verify_checksum = false;

        SingleWireDecoder dec(cfg, 1000000);
        PulseFeeder feeder(dec, 1000000);
        std::vector<DecodedPacket> packets;

        const uint8_t nec_bytes[4] = {0x00, 0xFF, 0x45, 0xBA};
        feeder.Push(true, 10000.0, packets);
        feeder.Push(false, 9000.0, packets);  // 9 ms leader
        feeder.Push(true, 4500.0, packets);   // 4.5 ms space
        for (int b = 0; b < 4; ++b) {
            for (int bit = 0; bit < 8; ++bit) {
                const bool one = ((nec_bytes[b] >> bit) & 1U) != 0;
                feeder.Push(false, 560.0, packets);
                feeder.Push(true, one ? 1690.0 : 560.0, packets);
            }
        }
        feeder.Push(false, 560.0, packets);   // stop burst
        feeder.Push(true, 10000.0, packets);

        EXPECT_EQ(packets.size(), 1U);
        if (packets.size() == 1U) {
            EXPECT_EQ(packets[0].error, PacketError::None);
            EXPECT_EQ(packets[0].bits.size(), 32U);
            EXPECT_EQ(FormatHexBytes(packets[0].bytes), "00 FF 45 BA");
            EXPECT_EQ(packets[0].raw_value, 0xBA45FF00ULL);
        }
    }

    // Test 2: Active HIGH start, LOW pulse width encoding (Long=1), 24-bit MSB with 8-bit sum checksum
    {
        DecoderConfig cfg;
        cfg.mode = ProtocolMode::Custom;
        cfg.bit_threshold_us = 100.0;
        cfg.custom_start_min_us = 400.0;
        cfg.custom_start_polarity = StartPolarity::ActiveHigh;
        cfg.custom_expect_ack = false;
        cfg.custom_pulse_encoding = PulseEncoding::LowLongIsOne;
        cfg.custom_data_bits = 24;
        cfg.custom_bit_order = BitOrder::MsbFirst;
        cfg.custom_verify_checksum = true;

        SingleWireDecoder dec(cfg, 1000000);
        PulseFeeder feeder(dec, 1000000);
        std::vector<DecodedPacket> packets;

        const uint8_t payload[3] = {0x12, 0x34, 0x46}; // 0x12 + 0x34 = 0x46
        feeder.Push(false, 2000.0, packets);  // Idle LOW
        feeder.Push(true, 600.0, packets);    // Start HIGH
        feeder.Push(false, 50.0, packets);    // Release LOW
        for (int b = 0; b < 3; ++b) {
            for (int bit = 7; bit >= 0; --bit) {
                const bool one = ((payload[b] >> bit) & 1U) != 0;
                feeder.Push(true, 60.0, packets);              // Separator HIGH
                feeder.Push(false, one ? 160.0 : 40.0, packets); // Measured LOW
            }
        }
        feeder.Push(true, 60.0, packets);
        feeder.Push(false, 2000.0, packets);

        EXPECT_EQ(packets.size(), 1U);
        if (packets.size() == 1U) {
            EXPECT_EQ(packets[0].error, PacketError::None);
            EXPECT_TRUE(packets[0].has_checksum);
            EXPECT_TRUE(packets[0].checksum_ok);
            EXPECT_EQ(FormatHexBytes(packets[0].bytes), "12 34 46");
            EXPECT_EQ(packets[0].raw_value, 0x123446ULL);
        }
    }
}

} // namespace

int main() {
    TestDht11PositiveAndNegativeAndChecksumError();
    TestDht22PositiveAndNegative();
    TestErrorRecoveryAndPartialPacket();
    TestCustomProtocolNecStyleAndLowWidthLsb();

    if (g_failures == 0) {
        std::cout << "All SingleWireDecoder tests PASSED!\n";
        return 0;
    }
    std::cerr << g_failures << " test assertion(s) FAILED.\n";
    return 1;
}
