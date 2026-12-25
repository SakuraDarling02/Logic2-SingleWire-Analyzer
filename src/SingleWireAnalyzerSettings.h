#ifndef SINGLE_WIRE_ANALYZER_SETTINGS_H
#define SINGLE_WIRE_ANALYZER_SETTINGS_H

#include <AnalyzerSettings.h>
#include <AnalyzerTypes.h>

#include "SingleWireDecoder.h"

class SingleWireAnalyzerSettings : public AnalyzerSettings
{
public:
    SingleWireAnalyzerSettings();
    virtual ~SingleWireAnalyzerSettings();

    virtual bool SetSettingsFromInterfaces() override;
    void UpdateInterfacesFromSettings();
    virtual void LoadSettings( const char* settings ) override;
    virtual const char* SaveSettings() override;

    singlewire::DecoderConfig ToDecoderConfig() const;

    Channel mInputChannel;
    S32 mProtocolMode;
    S32 mBitThresholdUs;

    S32 mCustomStartMinUs;
    S32 mCustomStartPolarity;
    bool mCustomExpectAck;
    S32 mCustomPulseEncoding;
    S32 mCustomDataBits;
    S32 mCustomBitOrder;
    bool mCustomVerifyChecksum;

protected:
    AnalyzerSettingInterfaceChannel mInputChannelInterface;
    AnalyzerSettingInterfaceNumberList mProtocolModeInterface;
    AnalyzerSettingInterfaceInteger mBitThresholdUsInterface;

    AnalyzerSettingInterfaceInteger mCustomStartMinUsInterface;
    AnalyzerSettingInterfaceNumberList mCustomStartPolarityInterface;
    AnalyzerSettingInterfaceBool mCustomExpectAckInterface;
    AnalyzerSettingInterfaceNumberList mCustomPulseEncodingInterface;
    AnalyzerSettingInterfaceInteger mCustomDataBitsInterface;
    AnalyzerSettingInterfaceNumberList mCustomBitOrderInterface;
    AnalyzerSettingInterfaceBool mCustomVerifyChecksumInterface;
};

#endif // SINGLE_WIRE_ANALYZER_SETTINGS_H
