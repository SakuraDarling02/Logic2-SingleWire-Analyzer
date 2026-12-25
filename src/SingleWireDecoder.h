#ifndef SINGLE_WIRE_DECODER_H
#define SINGLE_WIRE_DECODER_H

#include <cstdint>
#include <string>
#include <vector>

namespace singlewire {

enum class ProtocolMode : int {
    DHT11 = 0,
    DHT22 = 1,
    Custom = 2
};

enum class StartPolarity : int {
    ActiveLow = 0,  // Idle HIGH, Start pulls LOW (DHT11 / DHT22 / NEC IR)
    ActiveHigh = 1  // Idle LOW, Start drives HIGH
};

enum class PulseEncoding : int {
    HighLongIsOne = 0,   // Measure HIGH pulse width; >= threshold => 1 (DHT11 / DHT22)
    HighShortIsOne = 1,  // Measure HIGH pulse width; <  threshold => 1
    LowLongIsOne = 2,    // Measure LOW  pulse width; >= threshold => 1
    LowShortIsOne = 3    // Measure LOW  pulse width; <  threshold => 1
};

enum class BitOrder : int {
    MsbFirst = 0,
    LsbFirst = 1
};

enum class PacketError : int {
    None = 0,
    NoResponse = 1,
    BadAckLow = 2,
    BadAckHigh = 3,
    Timeout = 4,
    Glitch = 5
};

struct DecoderConfig {
    ProtocolMode mode = ProtocolMode::DHT11;
    double bit_threshold_us = 48.0;

    // Used only when mode == ProtocolMode::Custom
    double custom_start_min_us = 500.0;
    StartPolarity custom_start_polarity = StartPolarity::ActiveLow;
    bool custom_expect_ack = true;
    PulseEncoding custom_pulse_encoding = PulseEncoding::HighLongIsOne;
    uint32_t custom_data_bits = 40;
    BitOrder custom_bit_order = BitOrder::MsbFirst;
    bool custom_verify_checksum = true;
};

struct EffectiveParams {
    double start_min_us = 10000.0;
    double start_max_us = 100000.0;
    double host_release_max_us = 250.0;
    bool start_is_high = false;
    bool expect_ack = true;
    double ack_part1_min_us = 35.0;
    double ack_part1_max_us = 160.0;
    double ack_part2_min_us = 35.0;
    double ack_part2_max_us = 160.0;
    bool measure_high_pulse = true;
    bool long_pulse_is_one = true;
    double bit_threshold_us = 48.0;
    double bit_min_us = 2.0;
    double bit_max_us = 220.0;
    uint32_t expected_bits = 40;
    BitOrder bit_order = BitOrder::MsbFirst;
    bool verify_checksum = true;
};

struct DecodedBit {
    uint8_t value = 0;
    uint64_t start_sample = 0;       // Beginning of bit slot (including lead-in pulse if present)
    uint64_t pulse_start_sample = 0; // Beginning of measured data pulse
    uint64_t end_sample = 0;         // End of measured data pulse
    uint64_t marker_sample = 0;      // Center of measured data pulse
    double pulse_us = 0.0;
};

struct DecodedPacket {
    ProtocolMode mode = ProtocolMode::DHT11;
    PacketError error = PacketError::None;

    uint64_t start_begin = 0;
    uint64_t start_end = 0;
    double start_us = 0.0;

    bool has_ack = false;
    uint64_t ack_begin = 0;
    uint64_t ack_end = 0;
    double ack_part1_us = 0.0;
    double ack_part2_us = 0.0;

    uint64_t error_begin = 0;
    uint64_t error_end = 0;

    std::vector<DecodedBit> bits;
    std::vector<uint8_t> bytes;
    uint64_t raw_value = 0;

    bool has_dht_values = false;
    double humidity = 0.0;
    double temperature = 0.0;

    bool has_checksum = false;
    bool checksum_ok = true;
    uint8_t checksum_received = 0;
    uint8_t checksum_expected = 0;
};

EffectiveParams ResolveEffectiveParams(const DecoderConfig& config);
std::string FormatHexBytes(const std::vector<uint8_t>& bytes);
const char* PacketErrorToString(PacketError error);

class SingleWireDecoder {
public:
    SingleWireDecoder(const DecoderConfig& config, uint32_t sample_rate_hz);

    void Reset();

    // Feed a constant-level pulse [start_sample, end_sample].
    // Any completed or errored packets are appended to `out_packets`.
    void ProcessPulse(bool is_high, uint64_t start_sample, uint64_t end_sample,
                      std::vector<DecodedPacket>& out_packets);

    const DecoderConfig& GetConfig() const { return mConfig; }
    const EffectiveParams& GetParams() const { return mParams; }

private:
    enum class State {
        Idle,
        WaitAfterStart,
        WaitAckPart1,
        WaitAckPart2,
        ReadBits
    };

    double SamplesToUs(uint64_t samples) const;
    bool IsStartPulse(bool is_high, double dur_us) const;
    void StartNewPacket(uint64_t start_sample, uint64_t end_sample, double dur_us);
    void EmitErrorPacket(PacketError error, uint64_t err_begin, uint64_t err_end,
                         std::vector<DecodedPacket>& out_packets);
    void FinalizeCompletePacket(std::vector<DecodedPacket>& out_packets);

    DecoderConfig mConfig;
    EffectiveParams mParams;
    uint32_t mSampleRateHz = 1000000;

    State mState = State::Idle;
    DecodedPacket mCurrent;
    bool mHasPendingBitStart = false;
    uint64_t mPendingBitStart = 0;
};

} // namespace singlewire

#endif // SINGLE_WIRE_DECODER_H
