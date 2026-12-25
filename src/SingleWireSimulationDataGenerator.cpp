#include "SingleWireSimulationDataGenerator.h"
#include "SingleWireAnalyzerSettings.h"
#include "SingleWireDecoder.h"

#include <AnalyzerHelpers.h>
#include <algorithm>
#include <cmath>

SingleWireSimulationDataGenerator::SingleWireSimulationDataGenerator()
    : mSettings( nullptr ),
      mSimulationSampleRateHz( 1000000 ),
      mPacketCounter( 0 )
{
}

SingleWireSimulationDataGenerator::~SingleWireSimulationDataGenerator()
{
}

void SingleWireSimulationDataGenerator::Initialize( U32 simulation_sample_rate, SingleWireAnalyzerSettings* settings )
{
    mSimulationSampleRateHz = simulation_sample_rate;
    mSettings = settings;
    mPacketCounter = 0;

    const auto cfg = mSettings->ToDecoderConfig();
    const auto params = singlewire::ResolveEffectiveParams( cfg );
    const BitState idle_state = params.start_is_high ? BIT_LOW : BIT_HIGH;

    mSimulationData.SetChannel( mSettings->mInputChannel );
    mSimulationData.SetSampleRate( simulation_sample_rate );
    mSimulationData.SetInitialBitState( idle_state );
}

U32 SingleWireSimulationDataGenerator::GenerateSimulationData( U64 largest_sample_requested, U32 sample_rate,
                                                               SimulationChannelDescriptor** simulation_channel )
{
    const U64 adjusted_largest_sample_requested =
        AnalyzerHelpers::AdjustSimulationTargetSample( largest_sample_requested, sample_rate, mSimulationSampleRateHz );

    while( mSimulationData.GetCurrentSampleNumber() < adjusted_largest_sample_requested )
    {
        EmitNextTransaction();
    }

    *simulation_channel = &mSimulationData;
    return 1;
}

void SingleWireSimulationDataGenerator::AdvanceUs( double duration_us )
{
    const double exact_samples = ( duration_us * 1e-6 ) * static_cast<double>( mSimulationSampleRateHz );
    U64 remaining = static_cast<U64>( std::llround( exact_samples ) );
    if( remaining == 0 )
    {
        remaining = 1;
    }

    constexpr U64 kMaxChunk = 0x7FFFFFFFULL;
    while( remaining > 0 )
    {
        const U32 step = static_cast<U32>( std::min<U64>( remaining, kMaxChunk ) );
        mSimulationData.Advance( step );
        remaining -= step;
    }
}

void SingleWireSimulationDataGenerator::EmitDhtPacket( const uint8_t bytes[ 5 ], double start_low_us )
{
    const double threshold = std::max( 10.0, static_cast<double>( mSettings->mBitThresholdUs ) );
    const double short_high_us = std::min( 27.0, threshold * 0.56 );
    const double long_high_us = std::max( 70.0, threshold * 1.45 );

    // Idle HIGH before start
    mSimulationData.TransitionIfNeeded( BIT_HIGH );
    AdvanceUs( 5000.0 );

    // Host start pulse (LOW)
    mSimulationData.TransitionIfNeeded( BIT_LOW );
    AdvanceUs( start_low_us );

    // Host release (HIGH ~30 us)
    mSimulationData.TransitionIfNeeded( BIT_HIGH );
    AdvanceUs( 30.0 );

    // Sensor ACK: 80 us LOW + 80 us HIGH
    mSimulationData.TransitionIfNeeded( BIT_LOW );
    AdvanceUs( 80.0 );
    mSimulationData.TransitionIfNeeded( BIT_HIGH );
    AdvanceUs( 80.0 );

    // 40 data bits (MSB first)
    for( int byte_idx = 0; byte_idx < 5; ++byte_idx )
    {
        for( int bit_pos = 7; bit_pos >= 0; --bit_pos )
        {
            const bool is_one = ( ( bytes[ byte_idx ] >> bit_pos ) & 1U ) != 0;

            mSimulationData.TransitionIfNeeded( BIT_LOW );
            AdvanceUs( 50.0 );

            mSimulationData.TransitionIfNeeded( BIT_HIGH );
            AdvanceUs( is_one ? long_high_us : short_high_us );
        }
    }

    // End-of-transmission 50 us LOW, then release to Idle HIGH
    mSimulationData.TransitionIfNeeded( BIT_LOW );
    AdvanceUs( 50.0 );
    mSimulationData.TransitionIfNeeded( BIT_HIGH );
    AdvanceUs( 10000.0 );
}

void SingleWireSimulationDataGenerator::EmitCustomPacket( const std::vector<uint8_t>& bits )
{
    const auto cfg = mSettings->ToDecoderConfig();
    const auto params = singlewire::ResolveEffectiveParams( cfg );

    const BitState start_state = params.start_is_high ? BIT_HIGH : BIT_LOW;
    const BitState idle_state = params.start_is_high ? BIT_LOW : BIT_HIGH;
    const BitState data_state = params.measure_high_pulse ? BIT_HIGH : BIT_LOW;
    const BitState sep_state = params.measure_high_pulse ? BIT_LOW : BIT_HIGH;

    const double start_us = params.start_min_us * 1.5;
    const double release_us = std::min( params.host_release_max_us * 0.25, std::max( 30.0, params.bit_threshold_us * 0.6 ) );
    const double ack_us = std::max( params.ack_part1_min_us * 1.5, params.bit_threshold_us * 1.6 );
    const double sep_us = std::max( 10.0, params.bit_threshold_us );
    const double short_us = std::max( 2.0, params.bit_threshold_us * 0.55 );
    const double long_us = params.bit_threshold_us * 1.60;

    // Idle
    mSimulationData.TransitionIfNeeded( idle_state );
    AdvanceUs( std::max( start_us * 2.0, 2000.0 ) );

    // Start pulse
    mSimulationData.TransitionIfNeeded( start_state );
    AdvanceUs( start_us );

    // Release gap
    mSimulationData.TransitionIfNeeded( idle_state );
    AdvanceUs( release_us );

    // Optional ACK
    if( params.expect_ack )
    {
        mSimulationData.TransitionIfNeeded( start_state );
        AdvanceUs( ack_us );
        mSimulationData.TransitionIfNeeded( idle_state );
        AdvanceUs( ack_us );
    }

    // Data bits
    for( uint8_t bit_val : bits )
    {
        const bool want_long = params.long_pulse_is_one ? ( bit_val != 0 ) : ( bit_val == 0 );
        const double data_us = want_long ? long_us : short_us;

        mSimulationData.TransitionIfNeeded( sep_state );
        AdvanceUs( sep_us );

        mSimulationData.TransitionIfNeeded( data_state );
        AdvanceUs( data_us );
    }

    // Trailing separator back to idle
    mSimulationData.TransitionIfNeeded( sep_state );
    AdvanceUs( sep_us );
    mSimulationData.TransitionIfNeeded( idle_state );
    AdvanceUs( std::max( start_us * 2.0, 2000.0 ) );
}

void SingleWireSimulationDataGenerator::EmitNextTransaction()
{
    const auto mode = static_cast<singlewire::ProtocolMode>( mSettings->mProtocolMode );

    if( mode == singlewire::ProtocolMode::DHT11 )
    {
        // Cycle through: normal positive, decimal positive, negative temp (V1.3+), intentional checksum error
        static const uint8_t kSamples[ 4 ][ 5 ] = {
            { 60, 0, 25, 3, static_cast<uint8_t>( 60 + 0 + 25 + 3 ) },                  // 60.0%, 25.3 C (OK)
            { 45, 5, 22, 8, static_cast<uint8_t>( 45 + 5 + 22 + 8 ) },                  // 45.5%, 22.8 C (OK)
            { 30, 0, 5, 0x82, static_cast<uint8_t>( 30 + 0 + 5 + 0x82 ) },              // 30.0%, -5.2 C (OK)
            { 72, 0, 28, 0, static_cast<uint8_t>( ( 72 + 0 + 28 + 0 + 1 ) & 0xFF ) }    // Intentional checksum error
        };
        EmitDhtPacket( kSamples[ mPacketCounter % 4 ], 18500.0 );
    }
    else if( mode == singlewire::ProtocolMode::DHT22 )
    {
        // DHT22: 16-bit humidity x10, 16-bit signed-magnitude temp x10, checksum
        static const uint8_t kSamples[ 4 ][ 5 ] = {
            { 0x02, 0x8C, 0x00, 0xF6, static_cast<uint8_t>( ( 0x02 + 0x8C + 0x00 + 0xF6 ) & 0xFF ) }, // 65.2%, 24.6 C
            { 0x01, 0xE7, 0x80, 0x65, static_cast<uint8_t>( ( 0x01 + 0xE7 + 0x80 + 0x65 ) & 0xFF ) }, // 48.7%, -10.1 C
            { 0x03, 0x2F, 0x01, 0x3A, static_cast<uint8_t>( ( 0x03 + 0x2F + 0x01 + 0x3A ) & 0xFF ) }, // 81.5%, 31.4 C
            { 0x02, 0x26, 0x00, 0xC8, static_cast<uint8_t>( ( 0x02 + 0x26 + 0x00 + 0xC8 + 1 ) & 0xFF ) } // Checksum ERR
        };
        EmitDhtPacket( kSamples[ mPacketCounter % 4 ], 1200.0 );
    }
    else
    {
        const auto cfg = mSettings->ToDecoderConfig();
        const auto params = singlewire::ResolveEffectiveParams( cfg );
        const uint32_t nbits = params.expected_bits;
        const uint32_t nbytes = ( nbits + 7 ) / 8;

        std::vector<uint8_t> bytes( nbytes, 0 );
        for( uint32_t i = 0; i < nbytes; ++i )
        {
            bytes[ i ] = static_cast<uint8_t>( ( 0x21 + mPacketCounter * 7 + i * 0x13 ) & 0xFF );
        }
        if( params.verify_checksum && nbytes >= 2 )
        {
            uint32_t sum = 0;
            for( uint32_t i = 0; i + 1 < nbytes; ++i )
            {
                sum += bytes[ i ];
            }
            bytes.back() = static_cast<uint8_t>( sum & 0xFF );
        }

        std::vector<uint8_t> bits;
        bits.reserve( nbits );
        for( uint32_t i = 0; i < nbits; ++i )
        {
            const uint32_t byte_idx = i / 8;
            const uint32_t bit_in_byte = i % 8;
            uint8_t bit_val = 0;
            if( params.bit_order == singlewire::BitOrder::MsbFirst )
            {
                const uint32_t bits_in_this_byte = std::min<uint32_t>( 8, nbits - byte_idx * 8 );
                const uint32_t shift = ( bits_in_this_byte - 1 ) - bit_in_byte;
                bit_val = ( bytes[ byte_idx ] >> shift ) & 1U;
            }
            else
            {
                bit_val = ( bytes[ byte_idx ] >> bit_in_byte ) & 1U;
            }
            bits.push_back( bit_val );
        }

        EmitCustomPacket( bits );
    }

    ++mPacketCounter;
}
