#include "SingleWireAnalyzerSettings.h"

#include <AnalyzerHelpers.h>
#include <cmath>

SingleWireAnalyzerSettings::SingleWireAnalyzerSettings()
    : mInputChannel( UNDEFINED_CHANNEL ),
      mProtocolMode( static_cast<S32>( singlewire::ProtocolMode::DHT11 ) ),
      mBitThresholdUs( 48 ),
      mCustomStartMinUs( 500 ),
      mCustomStartPolarity( static_cast<S32>( singlewire::StartPolarity::ActiveLow ) ),
      mCustomExpectAck( true ),
      mCustomPulseEncoding( static_cast<S32>( singlewire::PulseEncoding::HighLongIsOne ) ),
      mCustomDataBits( 40 ),
      mCustomBitOrder( static_cast<S32>( singlewire::BitOrder::MsbFirst ) ),
      mCustomVerifyChecksum( true )
{
    mInputChannelInterface.SetTitleAndTooltip( "Data", "Single-wire bidirectional data line (e.g. DHT11 / DHT22 DATA)" );
    mInputChannelInterface.SetChannel( mInputChannel );

    mProtocolModeInterface.SetTitleAndTooltip(
        "Protocol",
        "Select DHT11, DHT22/AM2302, or Custom Single-Wire pulse-width protocol." );
    mProtocolModeInterface.AddNumber(
        static_cast<double>( singlewire::ProtocolMode::DHT11 ),
        "DHT11",
        "Host start >= 10 ms LOW, 80 us ACK, 40-bit MSB, DHT11 humidity/temperature + 8-bit sum checksum" );
    mProtocolModeInterface.AddNumber(
        static_cast<double>( singlewire::ProtocolMode::DHT22 ),
        "DHT22 / AM2302",
        "Host start >= 0.5 ms LOW, 80 us ACK, 40-bit MSB, 16-bit x0.1 humidity/temperature + 8-bit sum checksum" );
    mProtocolModeInterface.AddNumber(
        static_cast<double>( singlewire::ProtocolMode::Custom ),
        "Custom Single-Wire",
        "Configurable single-wire pulse-width protocol using the Custom settings below" );
    mProtocolModeInterface.SetNumber( static_cast<double>( mProtocolMode ) );

    mBitThresholdUsInterface.SetTitleAndTooltip(
        "Bit 0/1 Threshold (us)",
        "Pulse width threshold in microseconds separating short and long data bits (DHT11/DHT22 default: 48 us)." );
    mBitThresholdUsInterface.SetMin( 1 );
    mBitThresholdUsInterface.SetMax( 50000 );
    mBitThresholdUsInterface.SetInteger( mBitThresholdUs );

    mCustomStartMinUsInterface.SetTitleAndTooltip(
        "Custom: Start Pulse Min (us)",
        "Minimum start pulse duration in microseconds (used only in Custom Single-Wire mode)." );
    mCustomStartMinUsInterface.SetMin( 1 );
    mCustomStartMinUsInterface.SetMax( 500000 );
    mCustomStartMinUsInterface.SetInteger( mCustomStartMinUs );

    mCustomStartPolarityInterface.SetTitleAndTooltip(
        "Custom: Start Polarity",
        "Active polarity of the start pulse (used only in Custom Single-Wire mode)." );
    mCustomStartPolarityInterface.AddNumber(
        static_cast<double>( singlewire::StartPolarity::ActiveLow ),
        "Active LOW (Idle HIGH)",
        "Bus idles HIGH; start pulse pulls LOW (like DHT11 / DHT22 / NEC IR)" );
    mCustomStartPolarityInterface.AddNumber(
        static_cast<double>( singlewire::StartPolarity::ActiveHigh ),
        "Active HIGH (Idle LOW)",
        "Bus idles LOW; start pulse drives HIGH" );
    mCustomStartPolarityInterface.SetNumber( static_cast<double>( mCustomStartPolarity ) );

    mCustomExpectAckInterface.SetTitleAndTooltip(
        "Custom: Expect ACK Pulse",
        "Expect a two-phase sensor ACK handshake after the start pulse (used only in Custom Single-Wire mode)." );
    mCustomExpectAckInterface.SetCheckBoxText( "Expect ACK handshake after start" );
    mCustomExpectAckInterface.SetValue( mCustomExpectAck );

    mCustomPulseEncodingInterface.SetTitleAndTooltip(
        "Custom: Bit Encoding",
        "Which pulse level carries bit width information and whether long pulse means 1 or 0 (Custom mode only)." );
    mCustomPulseEncodingInterface.AddNumber(
        static_cast<double>( singlewire::PulseEncoding::HighLongIsOne ),
        "HIGH Pulse Width (Long = 1, Short = 0)",
        "Measure HIGH pulse width; >= threshold decodes as 1 (DHT11 / DHT22 / NEC IR style)" );
    mCustomPulseEncodingInterface.AddNumber(
        static_cast<double>( singlewire::PulseEncoding::HighShortIsOne ),
        "HIGH Pulse Width (Short = 1, Long = 0)",
        "Measure HIGH pulse width; < threshold decodes as 1" );
    mCustomPulseEncodingInterface.AddNumber(
        static_cast<double>( singlewire::PulseEncoding::LowLongIsOne ),
        "LOW Pulse Width (Long = 1, Short = 0)",
        "Measure LOW pulse width; >= threshold decodes as 1" );
    mCustomPulseEncodingInterface.AddNumber(
        static_cast<double>( singlewire::PulseEncoding::LowShortIsOne ),
        "LOW Pulse Width (Short = 1, Long = 0)",
        "Measure LOW pulse width; < threshold decodes as 1" );
    mCustomPulseEncodingInterface.SetNumber( static_cast<double>( mCustomPulseEncoding ) );

    mCustomDataBitsInterface.SetTitleAndTooltip(
        "Custom: Data Bits",
        "Total number of bits per packet, 1..64 (used only in Custom Single-Wire mode)." );
    mCustomDataBitsInterface.SetMin( 1 );
    mCustomDataBitsInterface.SetMax( 64 );
    mCustomDataBitsInterface.SetInteger( mCustomDataBits );

    mCustomBitOrderInterface.SetTitleAndTooltip(
        "Custom: Bit Order",
        "Bit shift order for assembling bytes (used only in Custom Single-Wire mode)." );
    mCustomBitOrderInterface.AddNumber(
        static_cast<double>( singlewire::BitOrder::MsbFirst ),
        "MSB First",
        "Most significant bit arrives first" );
    mCustomBitOrderInterface.AddNumber(
        static_cast<double>( singlewire::BitOrder::LsbFirst ),
        "LSB First",
        "Least significant bit arrives first" );
    mCustomBitOrderInterface.SetNumber( static_cast<double>( mCustomBitOrder ) );

    mCustomVerifyChecksumInterface.SetTitleAndTooltip(
        "Custom: 8-bit Sum Checksum",
        "Verify that the final byte equals the low 8-bit sum of preceding bytes (when bits >= 16 and multiple of 8)." );
    mCustomVerifyChecksumInterface.SetCheckBoxText( "Verify last byte as 8-bit sum checksum" );
    mCustomVerifyChecksumInterface.SetValue( mCustomVerifyChecksum );

    AddInterface( &mInputChannelInterface );
    AddInterface( &mProtocolModeInterface );
    AddInterface( &mBitThresholdUsInterface );
    AddInterface( &mCustomStartMinUsInterface );
    AddInterface( &mCustomStartPolarityInterface );
    AddInterface( &mCustomExpectAckInterface );
    AddInterface( &mCustomPulseEncodingInterface );
    AddInterface( &mCustomDataBitsInterface );
    AddInterface( &mCustomBitOrderInterface );
    AddInterface( &mCustomVerifyChecksumInterface );

    AddExportOption( 0, "Export as CSV/Text file" );
    AddExportExtension( 0, "csv", "csv" );
    AddExportExtension( 0, "text", "txt" );

    ClearChannels();
    AddChannel( mInputChannel, "Data", false );
}

SingleWireAnalyzerSettings::~SingleWireAnalyzerSettings()
{
}

bool SingleWireAnalyzerSettings::SetSettingsFromInterfaces()
{
    const Channel input_channel = mInputChannelInterface.GetChannel();
    const S32 bit_threshold = mBitThresholdUsInterface.GetInteger();
    const S32 custom_start_min = mCustomStartMinUsInterface.GetInteger();
    const S32 custom_bits = mCustomDataBitsInterface.GetInteger();

    if( bit_threshold < 1 )
    {
        SetErrorText( "Bit 0/1 Threshold must be at least 1 us." );
        return false;
    }

    if( custom_start_min < 1 )
    {
        SetErrorText( "Custom Start Pulse Min must be at least 1 us." );
        return false;
    }

    if( custom_bits < 1 || custom_bits > 64 )
    {
        SetErrorText( "Custom Data Bits must be between 1 and 64." );
        return false;
    }

    mInputChannel = input_channel;
    mProtocolMode = static_cast<S32>( std::lround( mProtocolModeInterface.GetNumber() ) );
    mBitThresholdUs = bit_threshold;

    mCustomStartMinUs = custom_start_min;
    mCustomStartPolarity = static_cast<S32>( std::lround( mCustomStartPolarityInterface.GetNumber() ) );
    mCustomExpectAck = mCustomExpectAckInterface.GetValue();
    mCustomPulseEncoding = static_cast<S32>( std::lround( mCustomPulseEncodingInterface.GetNumber() ) );
    mCustomDataBits = custom_bits;
    mCustomBitOrder = static_cast<S32>( std::lround( mCustomBitOrderInterface.GetNumber() ) );
    mCustomVerifyChecksum = mCustomVerifyChecksumInterface.GetValue();

    ClearChannels();
    AddChannel( mInputChannel, "Data", true );

    return true;
}

void SingleWireAnalyzerSettings::UpdateInterfacesFromSettings()
{
    mInputChannelInterface.SetChannel( mInputChannel );
    mProtocolModeInterface.SetNumber( static_cast<double>( mProtocolMode ) );
    mBitThresholdUsInterface.SetInteger( mBitThresholdUs );

    mCustomStartMinUsInterface.SetInteger( mCustomStartMinUs );
    mCustomStartPolarityInterface.SetNumber( static_cast<double>( mCustomStartPolarity ) );
    mCustomExpectAckInterface.SetValue( mCustomExpectAck );
    mCustomPulseEncodingInterface.SetNumber( static_cast<double>( mCustomPulseEncoding ) );
    mCustomDataBitsInterface.SetInteger( mCustomDataBits );
    mCustomBitOrderInterface.SetNumber( static_cast<double>( mCustomBitOrder ) );
    mCustomVerifyChecksumInterface.SetValue( mCustomVerifyChecksum );
}

void SingleWireAnalyzerSettings::LoadSettings( const char* settings )
{
    SimpleArchive text_archive;
    text_archive.SetString( settings );

    text_archive >> mInputChannel;
    text_archive >> mProtocolMode;
    text_archive >> mBitThresholdUs;
    text_archive >> mCustomStartMinUs;
    text_archive >> mCustomStartPolarity;
    text_archive >> mCustomExpectAck;
    text_archive >> mCustomPulseEncoding;
    text_archive >> mCustomDataBits;
    text_archive >> mCustomBitOrder;
    text_archive >> mCustomVerifyChecksum;

    ClearChannels();
    AddChannel( mInputChannel, "Data", true );

    UpdateInterfacesFromSettings();
}

const char* SingleWireAnalyzerSettings::SaveSettings()
{
    SimpleArchive text_archive;

    text_archive << mInputChannel;
    text_archive << mProtocolMode;
    text_archive << mBitThresholdUs;
    text_archive << mCustomStartMinUs;
    text_archive << mCustomStartPolarity;
    text_archive << mCustomExpectAck;
    text_archive << mCustomPulseEncoding;
    text_archive << mCustomDataBits;
    text_archive << mCustomBitOrder;
    text_archive << mCustomVerifyChecksum;

    return SetReturnString( text_archive.GetString() );
}

singlewire::DecoderConfig SingleWireAnalyzerSettings::ToDecoderConfig() const
{
    singlewire::DecoderConfig cfg;
    cfg.mode = static_cast<singlewire::ProtocolMode>( mProtocolMode );
    cfg.bit_threshold_us = static_cast<double>( mBitThresholdUs );
    cfg.custom_start_min_us = static_cast<double>( mCustomStartMinUs );
    cfg.custom_start_polarity = static_cast<singlewire::StartPolarity>( mCustomStartPolarity );
    cfg.custom_expect_ack = mCustomExpectAck;
    cfg.custom_pulse_encoding = static_cast<singlewire::PulseEncoding>( mCustomPulseEncoding );
    cfg.custom_data_bits = static_cast<uint32_t>( mCustomDataBits );
    cfg.custom_bit_order = static_cast<singlewire::BitOrder>( mCustomBitOrder );
    cfg.custom_verify_checksum = mCustomVerifyChecksum;
    return cfg;
}
