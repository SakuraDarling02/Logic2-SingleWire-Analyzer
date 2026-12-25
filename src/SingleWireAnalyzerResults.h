#ifndef SINGLE_WIRE_ANALYZER_RESULTS_H
#define SINGLE_WIRE_ANALYZER_RESULTS_H

#include <AnalyzerResults.h>

class SingleWireAnalyzer;
class SingleWireAnalyzerSettings;

enum SingleWireFrameType : U8
{
    SW_FRAME_START = 0,
    SW_FRAME_ACK = 1,
    SW_FRAME_DHT_HUMIDITY = 2,
    SW_FRAME_DHT_TEMPERATURE = 3,
    SW_FRAME_CHECKSUM = 4,
    SW_FRAME_DATA_BYTE = 5,
    SW_FRAME_ERROR = 6
};

class SingleWireAnalyzerResults : public AnalyzerResults
{
public:
    SingleWireAnalyzerResults( SingleWireAnalyzer* analyzer, SingleWireAnalyzerSettings* settings );
    virtual ~SingleWireAnalyzerResults();

    virtual void GenerateBubbleText( U64 frame_index, Channel& channel, DisplayBase display_base ) override;
    virtual void GenerateExportFile( const char* file, DisplayBase display_base, U32 export_type_user_id ) override;

    virtual void GenerateFrameTabularText( U64 frame_index, DisplayBase display_base ) override;
    virtual void GeneratePacketTabularText( U64 packet_id, DisplayBase display_base ) override;
    virtual void GenerateTransactionTabularText( U64 transaction_id, DisplayBase display_base ) override;

protected:
    SingleWireAnalyzerSettings* mSettings;
    SingleWireAnalyzer* mAnalyzer;
};

#endif // SINGLE_WIRE_ANALYZER_RESULTS_H
