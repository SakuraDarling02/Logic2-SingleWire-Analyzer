#include "SingleWireDecoder.h"

#include <algorithm>
#include <cstdio>

namespace singlewire {

EffectiveParams ResolveEffectiveParams(const DecoderConfig& config) {
    EffectiveParams p;
    p.bit_threshold_us = (config.bit_threshold_us > 0.5) ? config.bit_threshold_us : 48.0;

    if (config.mode == ProtocolMode::DHT11) {
        p.start_min_us = 10000.0;    // Datasheet >= 18 ms; allow 10 ms tolerance for clones
        p.start_max_us = 100000.0;   // Up to 100 ms
        p.host_release_max_us = 250.0;
        p.start_is_high = false;
        p.expect_ack = true;
        p.ack_part1_min_us = 35.0;   // Typical 80 us
        p.ack_part1_max_us = 160.0;
        p.ack_part2_min_us = 35.0;   // Typical 80 us
        p.ack_part2_max_us = 160.0;
        p.measure_high_pulse = true;
        p.long_pulse_is_one = true;
        p.bit_min_us = 2.0;
        p.bit_max_us = std::max(220.0, p.bit_threshold_us * 4.5);
        p.expected_bits = 40;
        p.bit_order = BitOrder::MsbFirst;
        p.verify_checksum = true;
    } else if (config.mode == ProtocolMode::DHT22) {
        p.start_min_us = 500.0;      // Datasheet >= 0.8~1 ms (many MCUs send 1~18 ms)
        p.start_max_us = 100000.0;
        p.host_release_max_us = 250.0;
        p.start_is_high = false;
        p.expect_ack = true;
        p.ack_part1_min_us = 35.0;
        p.ack_part1_max_us = 160.0;
        p.ack_part2_min_us = 35.0;
        p.ack_part2_max_us = 160.0;
        p.measure_high_pulse = true;
        p.long_pulse_is_one = true;
        p.bit_min_us = 2.0;
        p.bit_max_us = std::max(220.0, p.bit_threshold_us * 4.5);
        p.expected_bits = 40;
        p.bit_order = BitOrder::MsbFirst;
        p.verify_checksum = true;
    } else {
        // Custom Single-Wire mode
        p.start_min_us = std::max(1.0, config.custom_start_min_us);
        p.start_max_us = std::max(p.start_min_us * 20.0, 200000.0);
        p.start_is_high = (config.custom_start_polarity == StartPolarity::ActiveHigh);
        p.expect_ack = config.custom_expect_ack;
        if (p.expect_ack) {
            p.host_release_max_us = std::max(p.bit_threshold_us * 10.0, 500.0);
        } else {
            // Allow long space after start pulse (e.g., NEC IR 9ms start + 4.5ms space)
            p.host_release_max_us = std::max({p.start_min_us * 2.0, p.bit_threshold_us * 10.0, 10000.0});
        }
        p.ack_part1_min_us = std::max(1.0, p.bit_threshold_us * 0.2);
        p.ack_part1_max_us = std::max(p.bit_threshold_us * 10.0, 500.0);
        p.ack_part2_min_us = p.ack_part1_min_us;
        p.ack_part2_max_us = p.ack_part1_max_us;

        switch (config.custom_pulse_encoding) {
            case PulseEncoding::HighLongIsOne:
                p.measure_high_pulse = true;
                p.long_pulse_is_one = true;
                break;
            case PulseEncoding::HighShortIsOne:
                p.measure_high_pulse = true;
                p.long_pulse_is_one = false;
                break;
            case PulseEncoding::LowLongIsOne:
                p.measure_high_pulse = false;
                p.long_pulse_is_one = true;
                break;
            case PulseEncoding::LowShortIsOne:
                p.measure_high_pulse = false;
                p.long_pulse_is_one = false;
                break;
        }

        p.bit_min_us = 0.5;
        p.bit_max_us = std::max(p.bit_threshold_us * 8.0, 500.0);
        p.expected_bits = std::clamp<uint32_t>(config.custom_data_bits, 1, 64);
        p.bit_order = config.custom_bit_order;
        p.verify_checksum = config.custom_verify_checksum &&
                            (p.expected_bits >= 16) &&
                            ((p.expected_bits % 8) == 0);
    }

    return p;
}

std::string FormatHexBytes(const std::vector<uint8_t>& bytes) {
    std::string out;
    out.reserve(bytes.size() * 3);
    char buf[8];
    for (size_t i = 0; i < bytes.size(); ++i) {
        if (i > 0) {
            out.push_back(' ');
        }
        std::snprintf(buf, sizeof(buf), "%02X", static_cast<unsigned int>(bytes[i]));
        out.append(buf);
    }
    return out;
}

const char* PacketErrorToString(PacketError error) {
    switch (error) {
        case PacketError::None:       return "OK";
        case PacketError::NoResponse: return "No Response";
        case PacketError::BadAckLow:  return "Invalid ACK (Part 1)";
        case PacketError::BadAckHigh: return "Invalid ACK (Part 2)";
        case PacketError::Timeout:    return "Bit Timeout";
        case PacketError::Glitch:     return "Pulse Glitch";
    }
    return "Unknown Error";
}

SingleWireDecoder::SingleWireDecoder(const DecoderConfig& config, uint32_t sample_rate_hz)
    : mConfig(config),
      mParams(ResolveEffectiveParams(config)),
      mSampleRateHz(sample_rate_hz > 0 ? sample_rate_hz : 1000000) {
    Reset();
}

void SingleWireDecoder::Reset() {
    mState = State::Idle;
    mCurrent = DecodedPacket{};
    mCurrent.mode = mConfig.mode;
    mHasPendingBitStart = false;
    mPendingBitStart = 0;
}

double SingleWireDecoder::SamplesToUs(uint64_t samples) const {
    return (static_cast<double>(samples) * 1e6) / static_cast<double>(mSampleRateHz);
}

bool SingleWireDecoder::IsStartPulse(bool is_high, double dur_us) const {
    return (is_high == mParams.start_is_high) &&
           (dur_us >= mParams.start_min_us) &&
           (dur_us <= mParams.start_max_us);
}

void SingleWireDecoder::StartNewPacket(uint64_t start_sample, uint64_t end_sample, double dur_us) {
    mCurrent = DecodedPacket{};
    mCurrent.mode = mConfig.mode;
    mCurrent.start_begin = start_sample;
    mCurrent.start_end = end_sample;
    mCurrent.start_us = dur_us;
    mCurrent.bits.reserve(mParams.expected_bits);
    mHasPendingBitStart = false;
    mPendingBitStart = 0;
    mState = State::WaitAfterStart;
}

void SingleWireDecoder::EmitErrorPacket(PacketError error, uint64_t err_begin, uint64_t err_end,
                                        std::vector<DecodedPacket>& out_packets) {
    mCurrent.error = error;
    mCurrent.error_begin = err_begin;
    mCurrent.error_end = (err_end > err_begin) ? err_end : (err_begin + 1);
    out_packets.push_back(mCurrent);
    Reset();
}

void SingleWireDecoder::FinalizeCompletePacket(std::vector<DecodedPacket>& out_packets) {
    mCurrent.error = PacketError::None;
    mCurrent.bytes.clear();
    mCurrent.raw_value = 0;

    const uint32_t nbits = static_cast<uint32_t>(mCurrent.bits.size());
    const uint32_t nbytes = (nbits + 7) / 8;
    mCurrent.bytes.assign(nbytes, 0);

    for (uint32_t i = 0; i < nbits; ++i) {
        const uint8_t b = mCurrent.bits[i].value & 1U;
        const uint32_t byte_idx = i / 8;
        const uint32_t bit_in_byte = i % 8;

        if (mParams.bit_order == BitOrder::MsbFirst) {
            const uint32_t bits_in_this_byte = std::min<uint32_t>(8, nbits - byte_idx * 8);
            const uint32_t shift = (bits_in_this_byte - 1) - bit_in_byte;
            mCurrent.bytes[byte_idx] |= static_cast<uint8_t>(b << shift);
            mCurrent.raw_value = (mCurrent.raw_value << 1) | b;
        } else {
            mCurrent.bytes[byte_idx] |= static_cast<uint8_t>(b << bit_in_byte);
            if (i < 64) {
                mCurrent.raw_value |= (static_cast<uint64_t>(b) << i);
            }
        }
    }

    // Checksum calculation (low 8 bits of sum of preceding bytes)
    if (mParams.verify_checksum && mCurrent.bytes.size() >= 2) {
        uint32_t sum = 0;
        for (size_t i = 0; i + 1 < mCurrent.bytes.size(); ++i) {
            sum += mCurrent.bytes[i];
        }
        mCurrent.has_checksum = true;
        mCurrent.checksum_expected = static_cast<uint8_t>(sum & 0xFFU);
        mCurrent.checksum_received = mCurrent.bytes.back();
        mCurrent.checksum_ok = (mCurrent.checksum_received == mCurrent.checksum_expected);
    }

    // DHT11 / DHT22 engineering conversion
    if ((mConfig.mode == ProtocolMode::DHT11 || mConfig.mode == ProtocolMode::DHT22) &&
        mCurrent.bytes.size() == 5) {
        const uint8_t b0 = mCurrent.bytes[0];
        const uint8_t b1 = mCurrent.bytes[1];
        const uint8_t b2 = mCurrent.bytes[2];
        const uint8_t b3 = mCurrent.bytes[3];

        mCurrent.has_dht_values = true;

        if (mConfig.mode == ProtocolMode::DHT11) {
            // Aosong DHT11 (including V1.3+ decimal and negative sign in bit 7 of b3)
            const double hum_dec = (b1 < 10) ? (b1 * 0.1) : (b1 * 0.01);
            mCurrent.humidity = static_cast<double>(b0) + hum_dec;

            const bool is_neg = (b3 & 0x80U) != 0;
            const uint8_t temp_dec_raw = static_cast<uint8_t>(b3 & 0x7FU);
            const double temp_dec = (temp_dec_raw < 10) ? (temp_dec_raw * 0.1) : (temp_dec_raw * 0.01);
            const double temp_mag = static_cast<double>(b2) + temp_dec;
            mCurrent.temperature = is_neg ? -temp_mag : temp_mag;
        } else {
            // DHT22 / AM2302: 16-bit signed-magnitude tenths
            const uint16_t raw_hum = static_cast<uint16_t>((static_cast<uint16_t>(b0) << 8) | b1);
            mCurrent.humidity = static_cast<double>(raw_hum) * 0.1;

            const bool is_neg = (b2 & 0x80U) != 0;
            const uint16_t raw_temp = static_cast<uint16_t>((static_cast<uint16_t>(b2 & 0x7FU) << 8) | b3);
            const double temp_mag = static_cast<double>(raw_temp) * 0.1;
            mCurrent.temperature = is_neg ? -temp_mag : temp_mag;
        }
    }

    out_packets.push_back(mCurrent);
    Reset();
}

void SingleWireDecoder::ProcessPulse(bool is_high, uint64_t start_sample, uint64_t end_sample,
                                     std::vector<DecodedPacket>& out_packets) {
    if (end_sample <= start_sample) {
        return;
    }

    const double dur_us = SamplesToUs(end_sample - start_sample);

    switch (mState) {
        case State::Idle: {
            if (IsStartPulse(is_high, dur_us)) {
                StartNewPacket(start_sample, end_sample, dur_us);
            }
            break;
        }

        case State::WaitAfterStart: {
            if (is_high == mParams.start_is_high) {
                // Unexpected same polarity without release edge; resync if it's a start pulse
                Reset();
                if (IsStartPulse(is_high, dur_us)) {
                    StartNewPacket(start_sample, end_sample, dur_us);
                }
                break;
            }

            if (dur_us > mParams.host_release_max_us) {
                // Clamp the visual error bubble right after the start pulse instead of spanning seconds of idle
                const uint64_t max_err_samples =
                    static_cast<uint64_t>((mParams.host_release_max_us * 1e-6) * mSampleRateHz);
                const uint64_t err_end = std::min(end_sample, start_sample + std::max<uint64_t>(max_err_samples, 1));
                EmitErrorPacket(PacketError::NoResponse, start_sample, err_end, out_packets);
                break;
            }

            if (mParams.expect_ack) {
                mState = State::WaitAckPart1;
            } else {
                mState = State::ReadBits;
                mHasPendingBitStart = false;
            }
            break;
        }

        case State::WaitAckPart1: {
            // If another valid start pulse arrived instead of ACK, finish old packet as NoResponse and start anew
            if (IsStartPulse(is_high, dur_us)) {
                const uint64_t err_begin = mCurrent.start_end + 1;
                const uint64_t err_end = (start_sample > err_begin) ? (start_sample - 1) : (err_begin + 1);
                EmitErrorPacket(PacketError::NoResponse, err_begin, err_end, out_packets);
                StartNewPacket(start_sample, end_sample, dur_us);
                break;
            }

            if (is_high != mParams.start_is_high ||
                dur_us < mParams.ack_part1_min_us ||
                dur_us > mParams.ack_part1_max_us) {
                EmitErrorPacket(PacketError::BadAckLow, start_sample, end_sample, out_packets);
                break;
            }

            mCurrent.ack_begin = start_sample;
            mCurrent.ack_part1_us = dur_us;
            mState = State::WaitAckPart2;
            break;
        }

        case State::WaitAckPart2: {
            if (is_high == mParams.start_is_high ||
                dur_us < mParams.ack_part2_min_us ||
                dur_us > mParams.ack_part2_max_us) {
                const uint64_t max_err_samples =
                    static_cast<uint64_t>((mParams.ack_part2_max_us * 1e-6) * mSampleRateHz);
                const uint64_t err_end = std::min(end_sample, start_sample + std::max<uint64_t>(max_err_samples, 1));
                EmitErrorPacket(PacketError::BadAckHigh, mCurrent.ack_begin, err_end, out_packets);
                break;
            }

            mCurrent.has_ack = true;
            mCurrent.ack_end = end_sample;
            mCurrent.ack_part2_us = dur_us;
            mState = State::ReadBits;
            mHasPendingBitStart = false;
            break;
        }

        case State::ReadBits: {
            // If a new start pulse interrupts an incomplete transmission, report timeout and immediately start new packet
            if (IsStartPulse(is_high, dur_us)) {
                const uint64_t err_begin = mCurrent.bits.empty()
                    ? (mCurrent.has_ack ? mCurrent.ack_end + 1 : mCurrent.start_end + 1)
                    : (mCurrent.bits.back().end_sample + 1);
                const uint64_t err_end = (start_sample > err_begin) ? (start_sample - 1) : (err_begin + 1);
                EmitErrorPacket(PacketError::Timeout, err_begin, err_end, out_packets);
                StartNewPacket(start_sample, end_sample, dur_us);
                break;
            }

            if (dur_us > mParams.bit_max_us) {
                const uint64_t max_err_samples =
                    static_cast<uint64_t>((mParams.bit_max_us * 1e-6) * mSampleRateHz);
                const uint64_t err_begin = mHasPendingBitStart ? mPendingBitStart : start_sample;
                const uint64_t err_end = std::min(end_sample, start_sample + std::max<uint64_t>(max_err_samples, 1));
                EmitErrorPacket(PacketError::Timeout, err_begin, err_end, out_packets);
                break;
            }

            if (dur_us < mParams.bit_min_us) {
                EmitErrorPacket(PacketError::Glitch, start_sample, end_sample, out_packets);
                break;
            }

            if (is_high != mParams.measure_high_pulse) {
                // Lead-in / separator pulse before the measured data pulse (e.g., 50 us LOW in DHT11)
                mPendingBitStart = start_sample;
                mHasPendingBitStart = true;
                break;
            }

            // Measured data pulse
            const bool is_long = (dur_us >= mParams.bit_threshold_us);
            const uint8_t bit_val = mParams.long_pulse_is_one ? (is_long ? 1 : 0) : (is_long ? 0 : 1);

            DecodedBit bit;
            bit.value = bit_val;
            bit.start_sample = mHasPendingBitStart ? mPendingBitStart : start_sample;
            bit.pulse_start_sample = start_sample;
            bit.end_sample = end_sample;
            bit.marker_sample = start_sample + (end_sample - start_sample) / 2;
            bit.pulse_us = dur_us;

            mCurrent.bits.push_back(bit);
            mHasPendingBitStart = false;

            if (mCurrent.bits.size() == mParams.expected_bits) {
                FinalizeCompletePacket(out_packets);
            }
            break;
        }
    }
}

} // namespace singlewire
