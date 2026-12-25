#include "SingleWireAnalyzerResults.h"

#include <AnalyzerHelpers.h>
#include "SingleWireAnalyzer.h"
#include "SingleWireAnalyzerSettings.h"
#include "SingleWireDecoder.h"

#include <cstdio>
#include <fstream>
#include <string>

namespace {

std::string FormatDuration( double us )
{
    char buf[ 64 ];
    if( us >= 1000.0 )
    {
        std::snprintf( buf, sizeof( buf ), "%.2f ms", us / 1000.0 );
    }
    else
    {
        std::snprintf( buf, sizeof( buf ), "%.1f us", us );
    }
    return std::string( buf );
}

std::string FormatScaled100( S64 value_x100 )
{
    char buf[ 64 ];
    const double val = static_cast<double>( value_x100 ) / 100.0;
    if( ( value_x100 % 10 ) == 0 )
    {
        std::snprintf( buf, sizeof( buf ), "%.1f", val );
    }
    else
    {
        std::snprintf( buf, sizeof( buf ), "%.2f", val );
    }
    return std::string( buf );
}

} // namespace

SingleWireAnalyzerResults::SingleWireAnalyzerResults( SingleWireAnalyzer* analyzer, SingleWireAnalyzerSettings* settings )
    : AnalyzerResults(),
      mSettings( settings ),
      mAnalyzer( analyzer )
{
}

SingleWireAnalyzerResults::~SingleWireAnalyzerResults()
{
}

void SingleWireAnalyzerResults::GenerateBubbleText( U64 frame_index, Channel& /*channel*/, DisplayBase display_base )
{
    ClearResultStrings();
    const Frame frame = GetFrame( frame_index );

    char buf1[ 128 ];
    char buf2[ 128 ];

    switch( frame.mType )
    {
        case SW_FRAME_START:
        {
            const double dur_us = static_cast<double>( frame.mData1 ) / 10.0;
            const std::string dur_str = FormatDuration( dur_us );
            AddResultString( "S" );
            AddResultString( "Start" );
            std::snprintf( buf1, sizeof( buf1 ), "Start (%s)", dur_str.c_str() );
            AddResultString( buf1 );
            break;
        }

        case SW_FRAME_ACK:
        {
            const double p1_us = static_cast<double>( frame.mData1 ) / 10.0;
            const double p2_us = static_cast<double>( frame.mData2 ) / 10.0;
            AddResultString( "A" );
            AddResultString( "ACK" );
            std::snprintf( buf1, sizeof( buf1 ), "ACK (%.0f/%.0f us)", p1_us, p2_us );
            AddResultString( buf1 );
            break;
        }

        case SW_FRAME_DHT_HUMIDITY:
        {
            const S64 hum_x100 = static_cast<S64>( frame.mData2 );
            const std::string val_str = FormatScaled100( hum_x100 );
            char raw_str[ 64 ];
            AnalyzerHelpers::GetNumberString( frame.mData1, display_base, 16, raw_str, static_cast<U32>( sizeof( raw_str ) ) );

            std::snprintf( buf1, sizeof( buf1 ), "%s%%", val_str.c_str() );
            AddResultString( buf1 );
            std::snprintf( buf1, sizeof( buf1 ), "RH: %s%%", val_str.c_str() );
            AddResultString( buf1 );
            std::snprintf( buf2, sizeof( buf2 ), "Humidity: %s%% (%s)", val_str.c_str(), raw_str );
            AddResultString( buf2 );
            break;
        }

        case SW_FRAME_DHT_TEMPERATURE:
        {
            const S64 temp_x100 = static_cast<S64>( frame.mData2 );
            const std::string val_str = FormatScaled100( temp_x100 );
            char raw_str[ 64 ];
            AnalyzerHelpers::GetNumberString( frame.mData1, display_base, 16, raw_str, static_cast<U32>( sizeof( raw_str ) ) );

            std::snprintf( buf1, sizeof( buf1 ), "%sC", val_str.c_str() );
            AddResultString( buf1 );
            std::snprintf( buf1, sizeof( buf1 ), "T: %s C", val_str.c_str() );
            AddResultString( buf1 );
            std::snprintf( buf2, sizeof( buf2 ), "Temp: %s C (%s)", val_str.c_str(), raw_str );
            AddResultString( buf2 );
            break;
        }

        case SW_FRAME_CHECKSUM:
        {
            const bool is_err = ( frame.mFlags & DISPLAY_AS_ERROR_FLAG ) != 0;
            char rx_str[ 64 ];
            char exp_str[ 64 ];
            AnalyzerHelpers::GetNumberString( frame.mData1, display_base, 8, rx_str, static_cast<U32>( sizeof( rx_str ) ) );
            AnalyzerHelpers::GetNumberString( frame.mData2, display_base, 8, exp_str, static_cast<U32>( sizeof( exp_str ) ) );

            if( !is_err )
            {
                AddResultString( "OK" );
                std::snprintf( buf1, sizeof( buf1 ), "CS: %s OK", rx_str );
                AddResultString( buf1 );
                std::snprintf( buf2, sizeof( buf2 ), "Checksum: %s (OK)", rx_str );
                AddResultString( buf2 );
            }
            else
            {
                AddResultString( "ERR" );
                std::snprintf( buf1, sizeof( buf1 ), "CS ERR: %s", rx_str );
                AddResultString( buf1 );
                std::snprintf( buf2, sizeof( buf2 ), "Checksum ERR: %s != %s", rx_str, exp_str );
                AddResultString( buf2 );
            }
            break;
        }

        case SW_FRAME_DATA_BYTE:
        {
            const U32 bit_count = static_cast<U32>( ( frame.mData2 >> 16 ) & 0xFFFFU );
            const U32 byte_idx = static_cast<U32>( frame.mData2 & 0xFFFFU );
            const U32 num_bits = ( bit_count > 0 && bit_count <= 8 ) ? bit_count : 8;

            char val_str[ 64 ];
            AnalyzerHelpers::GetNumberString( frame.mData1, display_base, num_bits, val_str, static_cast<U32>( sizeof( val_str ) ) );

            AddResultString( val_str );
            std::snprintf( buf1, sizeof( buf1 ), "B%u: %s", byte_idx, val_str );
            AddResultString( buf1 );
            std::snprintf( buf2, sizeof( buf2 ), "Byte %u: %s", byte_idx, val_str );
            AddResultString( buf2 );
            break;
        }

        case SW_FRAME_ERROR:
        default:
        {
            const auto err = static_cast<singlewire::PacketError>( frame.mData1 );
            const U64 rx_bits = frame.mData2;
            AddResultString( "!" );
            AddResultString( singlewire::PacketErrorToString( err ) );
            if( err == singlewire::PacketError::Timeout || err == singlewire::PacketError::Glitch )
            {
                std::snprintf( buf1, sizeof( buf1 ), "%s (%llu bits)",
                               singlewire::PacketErrorToString( err ),
                               static_cast<unsigned long long>( rx_bits ) );
                AddResultString( buf1 );
            }
            break;
        }
    }
}

void SingleWireAnalyzerResults::GenerateExportFile( const char* file, DisplayBase display_base, U32 /*export_type_user_id*/ )
{
    std::ofstream file_stream( file, std::ios::out );

    const U64 trigger_sample = mAnalyzer->GetTriggerSample();
    const U32 sample_rate = mAnalyzer->GetSampleRate();

    file_stream << "Time [s],End Time [s],Frame Type,Value,Raw,Status\n";

    const U64 num_frames = GetNumFrames();
    for( U64 i = 0; i < num_frames; ++i )
    {
        const Frame frame = GetFrame( i );

        char start_time[ 128 ];
        char end_time[ 128 ];
        AnalyzerHelpers::GetTimeString( static_cast<U64>( frame.mStartingSampleInclusive ), trigger_sample, sample_rate, start_time, static_cast<U32>( sizeof( start_time ) ) );
        AnalyzerHelpers::GetTimeString( static_cast<U64>( frame.mEndingSampleInclusive ), trigger_sample, sample_rate, end_time, static_cast<U32>( sizeof( end_time ) ) );

        char raw_str[ 64 ] = "";
        std::string type_str;
        std::string val_str;
        std::string status_str = "OK";

        switch( frame.mType )
        {
            case SW_FRAME_START:
                type_str = "Start";
                val_str = FormatDuration( static_cast<double>( frame.mData1 ) / 10.0 );
                break;

            case SW_FRAME_ACK:
                type_str = "ACK";
                {
                    char tmp[ 64 ];
                    std::snprintf( tmp, sizeof( tmp ), "%.1f us / %.1f us",
                                   static_cast<double>( frame.mData1 ) / 10.0,
                                   static_cast<double>( frame.mData2 ) / 10.0 );
                    val_str = tmp;
                }
                break;

            case SW_FRAME_DHT_HUMIDITY:
                type_str = "Humidity";
                val_str = FormatScaled100( static_cast<S64>( frame.mData2 ) ) + " %";
                AnalyzerHelpers::GetNumberString( frame.mData1, display_base, 16, raw_str, static_cast<U32>( sizeof( raw_str ) ) );
                break;

            case SW_FRAME_DHT_TEMPERATURE:
                type_str = "Temperature";
                val_str = FormatScaled100( static_cast<S64>( frame.mData2 ) ) + " C";
                AnalyzerHelpers::GetNumberString( frame.mData1, display_base, 16, raw_str, static_cast<U32>( sizeof( raw_str ) ) );
                break;

            case SW_FRAME_CHECKSUM:
                type_str = "Checksum";
                AnalyzerHelpers::GetNumberString( frame.mData1, display_base, 8, raw_str, static_cast<U32>( sizeof( raw_str ) ) );
                val_str = raw_str;
                if( ( frame.mFlags & DISPLAY_AS_ERROR_FLAG ) != 0 )
                {
                    char exp_str[ 64 ];
                    AnalyzerHelpers::GetNumberString( frame.mData2, display_base, 8, exp_str, static_cast<U32>( sizeof( exp_str ) ) );
                    status_str = std::string( "Checksum Error (expected " ) + exp_str + ")";
                }
                break;

            case SW_FRAME_DATA_BYTE:
            {
                const U32 bit_count = static_cast<U32>( ( frame.mData2 >> 16 ) & 0xFFFFU );
                const U32 byte_idx = static_cast<U32>( frame.mData2 & 0xFFFFU );
                const U32 num_bits = ( bit_count > 0 && bit_count <= 8 ) ? bit_count : 8;
                type_str = "Byte " + std::to_string( byte_idx );
                AnalyzerHelpers::GetNumberString( frame.mData1, display_base, num_bits, raw_str, static_cast<U32>( sizeof( raw_str ) ) );
                val_str = raw_str;
                break;
            }

            case SW_FRAME_ERROR:
            default:
                type_str = "Error";
                val_str = std::to_string( static_cast<unsigned long long>( frame.mData2 ) ) + " bits";
                status_str = singlewire::PacketErrorToString( static_cast<singlewire::PacketError>( frame.mData1 ) );
                break;
        }

        file_stream << start_time << "," << end_time << "," << type_str << "," << val_str << "," << raw_str << "," << status_str << "\n";

        if( UpdateExportProgressAndCheckForCancel( i, num_frames ) )
        {
            file_stream.close();
            return;
        }
    }

    file_stream.close();
}

void SingleWireAnalyzerResults::GenerateFrameTabularText( U64 frame_index, DisplayBase display_base )
{
#ifdef SUPPORTS_PROTOCOL_SEARCH
    ClearTabularText();
    const Frame frame = GetFrame( frame_index );
    char buf[ 128 ];

    switch( frame.mType )
    {
        case SW_FRAME_START:
        {
            const std::string dur_str = FormatDuration( static_cast<double>( frame.mData1 ) / 10.0 );
            std::snprintf( buf, sizeof( buf ), "Start (%s)", dur_str.c_str() );
            AddTabularText( buf );
            break;
        }
        case SW_FRAME_ACK:
            AddTabularText( "ACK" );
            break;
        case SW_FRAME_DHT_HUMIDITY:
        {
            const std::string val_str = FormatScaled100( static_cast<S64>( frame.mData2 ) );
            std::snprintf( buf, sizeof( buf ), "Humidity: %s%%", val_str.c_str() );
            AddTabularText( buf );
            break;
        }
        case SW_FRAME_DHT_TEMPERATURE:
        {
            const std::string val_str = FormatScaled100( static_cast<S64>( frame.mData2 ) );
            std::snprintf( buf, sizeof( buf ), "Temp: %s C", val_str.c_str() );
            AddTabularText( buf );
            break;
        }
        case SW_FRAME_CHECKSUM:
        {
            char rx_str[ 64 ];
            AnalyzerHelpers::GetNumberString( frame.mData1, display_base, 8, rx_str, static_cast<U32>( sizeof( rx_str ) ) );
            const bool is_err = ( frame.mFlags & DISPLAY_AS_ERROR_FLAG ) != 0;
            std::snprintf( buf, sizeof( buf ), "Checksum %s (%s)", rx_str, is_err ? "ERR" : "OK" );
            AddTabularText( buf );
            break;
        }
        case SW_FRAME_DATA_BYTE:
        {
            const U32 bit_count = static_cast<U32>( ( frame.mData2 >> 16 ) & 0xFFFFU );
            const U32 byte_idx = static_cast<U32>( frame.mData2 & 0xFFFFU );
            const U32 num_bits = ( bit_count > 0 && bit_count <= 8 ) ? bit_count : 8;
            char val_str[ 64 ];
            AnalyzerHelpers::GetNumberString( frame.mData1, display_base, num_bits, val_str, static_cast<U32>( sizeof( val_str ) ) );
            std::snprintf( buf, sizeof( buf ), "Byte %u: %s", byte_idx, val_str );
            AddTabularText( buf );
            break;
        }
        case SW_FRAME_ERROR:
        default:
            AddTabularText( singlewire::PacketErrorToString( static_cast<singlewire::PacketError>( frame.mData1 ) ) );
            break;
    }
#endif
}

void SingleWireAnalyzerResults::GeneratePacketTabularText( U64 /*packet_id*/, DisplayBase /*display_base*/ )
{
}

void SingleWireAnalyzerResults::GenerateTransactionTabularText( U64 /*transaction_id*/, DisplayBase /*display_base*/ )
{
}
