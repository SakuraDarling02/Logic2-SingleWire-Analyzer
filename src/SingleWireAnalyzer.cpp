#include "SingleWireAnalyzer.h"

#include <AnalyzerChannelData.h>
#include <algorithm>
#include <cmath>
#include <vector>

SingleWireAnalyzer::SingleWireAnalyzer()
    : Analyzer2(),
      mSettings(),
      mDataChannel( nullptr ),
      mSimulationDataGenerator(),
      mSimulationInitialized( false )
{
    SetAnalyzerSettings( &mSettings );
    UseFrameV2();
}

SingleWireAnalyzer::~SingleWireAnalyzer()
{
    KillThread();
}

void SingleWireAnalyzer::SetupResults()
{
    mResults.reset( new SingleWireAnalyzerResults( this, &mSettings ) );
    SetAnalyzerResults( mResults.get() );
    mResults->AddChannelBubblesWillAppearOn( mSettings.mInputChannel );
}

void SingleWireAnalyzer::AddNonOverlappingV1Frame( Frame& frame, bool& has_last_v1_end, U64& last_v1_end )
{
    if( frame.mEndingSampleInclusive <= frame.mStartingSampleInclusive )
    {
        return;
    }

    U64 start = static_cast<U64>( frame.mStartingSampleInclusive );
    U64 end = static_cast<U64>( frame.mEndingSampleInclusive );

    // Reserve a 1-sample gap so adjacent bubbles never collide on a shared edge sample
    if( end > start + 1 )
    {
        --end;
    }

    if( has_last_v1_end && start <= last_v1_end )
    {
        start = last_v1_end + 1;
    }

    if( end <= start )
    {
        return;
    }

    frame.mStartingSampleInclusive = static_cast<S64>( start );
    frame.mEndingSampleInclusive = static_cast<S64>( end );

    mResults->AddFrame( frame );
    last_v1_end = end;
    has_last_v1_end = true;
}

void SingleWireAnalyzer::EmitPacket( const singlewire::DecodedPacket& pkt, bool& has_last_v1_end, U64& last_v1_end )
{
    // 1. Start pulse bubble + Start marker
    mResults->AddMarker( pkt.start_begin, AnalyzerResults::Start, mSettings.mInputChannel );
    {
        Frame start_frame;
        start_frame.mType = SW_FRAME_START;
        start_frame.mFlags = 0;
        start_frame.mData1 = static_cast<U64>( std::llround( pkt.start_us * 10.0 ) );
        start_frame.mData2 = 0;
        start_frame.mStartingSampleInclusive = static_cast<S64>( pkt.start_begin );
        start_frame.mEndingSampleInclusive = static_cast<S64>( pkt.start_end );
        AddNonOverlappingV1Frame( start_frame, has_last_v1_end, last_v1_end );
    }

    // 2. Optional ACK bubble
    if( pkt.has_ack )
    {
        Frame ack_frame;
        ack_frame.mType = SW_FRAME_ACK;
        ack_frame.mFlags = 0;
        ack_frame.mData1 = static_cast<U64>( std::llround( pkt.ack_part1_us * 10.0 ) );
        ack_frame.mData2 = static_cast<U64>( std::llround( pkt.ack_part2_us * 10.0 ) );
        ack_frame.mStartingSampleInclusive = static_cast<S64>( pkt.ack_begin );
        ack_frame.mEndingSampleInclusive = static_cast<S64>( pkt.ack_end );
        AddNonOverlappingV1Frame( ack_frame, has_last_v1_end, last_v1_end );
    }

    // 3. Bit markers centered on every decoded bit's data pulse
    for( const auto& bit : pkt.bits )
    {
        mResults->AddMarker(
            bit.marker_sample,
            bit.value ? AnalyzerResults::One : AnalyzerResults::Zero,
            mSettings.mInputChannel );
    }

    // 4. Error packet handling
    if( pkt.error != singlewire::PacketError::None )
    {
        mResults->AddMarker( pkt.error_begin, AnalyzerResults::ErrorX, mSettings.mInputChannel );

        Frame err_frame;
        err_frame.mType = SW_FRAME_ERROR;
        err_frame.mFlags = DISPLAY_AS_ERROR_FLAG;
        err_frame.mData1 = static_cast<U64>( pkt.error );
        err_frame.mData2 = static_cast<U64>( pkt.bits.size() );
        err_frame.mStartingSampleInclusive = static_cast<S64>( pkt.error_begin );
        err_frame.mEndingSampleInclusive = static_cast<S64>( pkt.error_end );
        AddNonOverlappingV1Frame( err_frame, has_last_v1_end, last_v1_end );

#ifdef LOGIC2
        FrameV2 fv2;
        fv2.AddString( "status", singlewire::PacketErrorToString( pkt.error ) );
        fv2.AddInteger( "bits_received", static_cast<S64>( pkt.bits.size() ) );
        const U64 fv2_end = ( pkt.error_end > pkt.start_begin ) ? pkt.error_end : ( pkt.start_begin + 1 );
        mResults->AddFrameV2( fv2, "error", pkt.start_begin, fv2_end );
#endif
        mResults->CommitResults();
        return;
    }

    // 5. Complete packet bubbles
    const U64 packet_end = pkt.bits.empty() ? pkt.start_end : pkt.bits.back().end_sample;

    if( pkt.has_dht_values && pkt.bits.size() == 40 && pkt.bytes.size() == 5 )
    {
        // Humidity (bits 0..15)
        {
            Frame hum_frame;
            hum_frame.mType = SW_FRAME_DHT_HUMIDITY;
            hum_frame.mFlags = ( pkt.mode == singlewire::ProtocolMode::DHT22 ) ? 1 : 0;
            hum_frame.mData1 = ( static_cast<U64>( pkt.bytes[ 0 ] ) << 8 ) | pkt.bytes[ 1 ];
            hum_frame.mData2 = static_cast<U64>( static_cast<S64>( std::llround( pkt.humidity * 100.0 ) ) );
            hum_frame.mStartingSampleInclusive = static_cast<S64>( pkt.bits[ 0 ].start_sample );
            hum_frame.mEndingSampleInclusive = static_cast<S64>( pkt.bits[ 15 ].end_sample );
            AddNonOverlappingV1Frame( hum_frame, has_last_v1_end, last_v1_end );
        }

        // Temperature (bits 16..31)
        {
            Frame temp_frame;
            temp_frame.mType = SW_FRAME_DHT_TEMPERATURE;
            temp_frame.mFlags = ( pkt.mode == singlewire::ProtocolMode::DHT22 ) ? 1 : 0;
            temp_frame.mData1 = ( static_cast<U64>( pkt.bytes[ 2 ] ) << 8 ) | pkt.bytes[ 3 ];
            temp_frame.mData2 = static_cast<U64>( static_cast<S64>( std::llround( pkt.temperature * 100.0 ) ) );
            temp_frame.mStartingSampleInclusive = static_cast<S64>( pkt.bits[ 16 ].start_sample );
            temp_frame.mEndingSampleInclusive = static_cast<S64>( pkt.bits[ 31 ].end_sample );
            AddNonOverlappingV1Frame( temp_frame, has_last_v1_end, last_v1_end );
        }

        // Checksum (bits 32..39)
        {
            Frame cs_frame;
            cs_frame.mType = SW_FRAME_CHECKSUM;
            cs_frame.mFlags = pkt.checksum_ok ? 0 : DISPLAY_AS_ERROR_FLAG;
            cs_frame.mData1 = pkt.checksum_received;
            cs_frame.mData2 = pkt.checksum_expected;
            cs_frame.mStartingSampleInclusive = static_cast<S64>( pkt.bits[ 32 ].start_sample );
            cs_frame.mEndingSampleInclusive = static_cast<S64>( pkt.bits[ 39 ].end_sample );
            AddNonOverlappingV1Frame( cs_frame, has_last_v1_end, last_v1_end );
            if( !pkt.checksum_ok )
            {
                mResults->AddMarker( pkt.bits[ 32 ].start_sample, AnalyzerResults::ErrorDot, mSettings.mInputChannel );
            }
        }

#ifdef LOGIC2
        FrameV2 fv2;
        fv2.AddDouble( "humidity", pkt.humidity );
        fv2.AddDouble( "temperature", pkt.temperature );
        fv2.AddBoolean( "checksum_ok", pkt.checksum_ok );
        fv2.AddByte( "checksum", pkt.checksum_received );
        fv2.AddByte( "expected_checksum", pkt.checksum_expected );
        const std::string hex_str = singlewire::FormatHexBytes( pkt.bytes );
        fv2.AddString( "raw_hex", hex_str.c_str() );
        fv2.AddByteArray( "raw_bytes", pkt.bytes.data(), pkt.bytes.size() );
        fv2.AddString( "status", pkt.checksum_ok ? "OK" : "Checksum Error" );

        const char* frame_type = ( pkt.mode == singlewire::ProtocolMode::DHT22 ) ? "dht22" : "dht11";
        const U64 fv2_end = ( packet_end > pkt.start_begin ) ? packet_end : ( pkt.start_begin + 1 );
        mResults->AddFrameV2( fv2, frame_type, pkt.start_begin, fv2_end );
#endif
    }
    else
    {
        // Custom Single-Wire mode: emit per-byte bubbles (+ checksum bubble if enabled)
        const size_t nbits = pkt.bits.size();
        const size_t nbytes = pkt.bytes.size();

        for( size_t b = 0; b < nbytes; ++b )
        {
            const size_t first_bit = b * 8;
            const size_t last_bit = std::min( first_bit + 7, nbits - 1 );
            const U32 bits_in_byte = static_cast<U32>( last_bit - first_bit + 1 );

            const bool is_checksum_byte = pkt.has_checksum && ( b + 1 == nbytes );
            if( is_checksum_byte )
            {
                Frame cs_frame;
                cs_frame.mType = SW_FRAME_CHECKSUM;
                cs_frame.mFlags = pkt.checksum_ok ? 0 : DISPLAY_AS_ERROR_FLAG;
                cs_frame.mData1 = pkt.checksum_received;
                cs_frame.mData2 = pkt.checksum_expected;
                cs_frame.mStartingSampleInclusive = static_cast<S64>( pkt.bits[ first_bit ].start_sample );
                cs_frame.mEndingSampleInclusive = static_cast<S64>( pkt.bits[ last_bit ].end_sample );
                AddNonOverlappingV1Frame( cs_frame, has_last_v1_end, last_v1_end );
            }
            else
            {
                Frame byte_frame;
                byte_frame.mType = SW_FRAME_DATA_BYTE;
                byte_frame.mFlags = 0;
                byte_frame.mData1 = pkt.bytes[ b ];
                byte_frame.mData2 = ( static_cast<U64>( bits_in_byte ) << 16 ) | static_cast<U64>( b );
                byte_frame.mStartingSampleInclusive = static_cast<S64>( pkt.bits[ first_bit ].start_sample );
                byte_frame.mEndingSampleInclusive = static_cast<S64>( pkt.bits[ last_bit ].end_sample );
                AddNonOverlappingV1Frame( byte_frame, has_last_v1_end, last_v1_end );
            }
        }

#ifdef LOGIC2
        FrameV2 fv2;
        fv2.AddInteger( "bits", static_cast<S64>( nbits ) );
        const std::string hex_str = singlewire::FormatHexBytes( pkt.bytes );
        fv2.AddString( "raw_hex", hex_str.c_str() );
        if( !pkt.bytes.empty() )
        {
            fv2.AddByteArray( "raw_bytes", pkt.bytes.data(), pkt.bytes.size() );
        }
        if( nbits <= 63 )
        {
            fv2.AddInteger( "value", static_cast<S64>( pkt.raw_value ) );
        }
        if( pkt.has_checksum )
        {
            fv2.AddBoolean( "checksum_ok", pkt.checksum_ok );
            fv2.AddByte( "checksum", pkt.checksum_received );
            fv2.AddByte( "expected_checksum", pkt.checksum_expected );
            fv2.AddString( "status", pkt.checksum_ok ? "OK" : "Checksum Error" );
        }
        else
        {
            fv2.AddString( "status", "OK" );
        }
        const U64 fv2_end = ( packet_end > pkt.start_begin ) ? packet_end : ( pkt.start_begin + 1 );
        mResults->AddFrameV2( fv2, "packet", pkt.start_begin, fv2_end );
#endif
    }

    mResults->CommitResults();
}

void SingleWireAnalyzer::WorkerThread()
{
    const U32 sample_rate_hz = GetSampleRate();
    mDataChannel = GetAnalyzerChannelData( mSettings.mInputChannel );

    singlewire::SingleWireDecoder decoder( mSettings.ToDecoderConfig(), sample_rate_hz );

    U64 prev_sample = mDataChannel->GetSampleNumber();
    BitState prev_state = mDataChannel->GetBitState();

    bool has_last_v1_end = false;
    U64 last_v1_end = 0;

    std::vector<singlewire::DecodedPacket> packets;

    for( ;; )
    {
        mDataChannel->AdvanceToNextEdge();
        const U64 cur_sample = mDataChannel->GetSampleNumber();
        const BitState cur_state = mDataChannel->GetBitState();

        packets.clear();
        decoder.ProcessPulse( prev_state == BIT_HIGH, prev_sample, cur_sample, packets );

        for( const auto& pkt : packets )
        {
            EmitPacket( pkt, has_last_v1_end, last_v1_end );
        }

        prev_sample = cur_sample;
        prev_state = cur_state;

        ReportProgress( cur_sample );
        CheckIfThreadShouldExit();
    }
}

bool SingleWireAnalyzer::NeedsRerun()
{
    return false;
}

U32 SingleWireAnalyzer::GenerateSimulationData( U64 minimum_sample_index, U32 device_sample_rate,
                                                SimulationChannelDescriptor** simulation_channels )
{
    if( !mSimulationInitialized )
    {
        mSimulationDataGenerator.Initialize( GetSimulationSampleRate(), &mSettings );
        mSimulationInitialized = true;
    }

    return mSimulationDataGenerator.GenerateSimulationData( minimum_sample_index, device_sample_rate, simulation_channels );
}

U32 SingleWireAnalyzer::GetMinimumSampleRateHz()
{
    if( mSettings.mBitThresholdUs < 10 )
    {
        return 10000000; // 10 MHz for very fast custom single-wire signals
    }
    return 1000000; // 1 MHz (1 us resolution) for DHT11 / DHT22 and standard pulses
}

const char* SingleWireAnalyzer::GetAnalyzerName() const
{
    return "Single-Wire (DHT11/DHT22)";
}

const char* GetAnalyzerName()
{
    return "Single-Wire (DHT11/DHT22)";
}

Analyzer* CreateAnalyzer()
{
    return new SingleWireAnalyzer();
}

void DestroyAnalyzer( Analyzer* analyzer )
{
    delete analyzer;
}
