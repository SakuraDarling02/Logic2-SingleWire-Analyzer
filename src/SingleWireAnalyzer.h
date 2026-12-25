#ifndef SINGLE_WIRE_ANALYZER_H
#define SINGLE_WIRE_ANALYZER_H

#include <Analyzer.h>
#include "SingleWireAnalyzerResults.h"
#include "SingleWireAnalyzerSettings.h"
#include "SingleWireDecoder.h"
#include "SingleWireSimulationDataGenerator.h"

#include <memory>

class ANALYZER_EXPORT SingleWireAnalyzer : public Analyzer2
{
public:
    SingleWireAnalyzer();
    virtual ~SingleWireAnalyzer();

    virtual void SetupResults() override;
    virtual void WorkerThread() override;

    virtual U32 GenerateSimulationData( U64 newest_sample_requested, U32 sample_rate,
                                        SimulationChannelDescriptor** simulation_channels ) override;
    virtual U32 GetMinimumSampleRateHz() override;

    virtual const char* GetAnalyzerName() const override;
    virtual bool NeedsRerun() override;

protected:
    void EmitPacket( const singlewire::DecodedPacket& pkt, bool& has_last_v1_end, U64& last_v1_end );
    void AddNonOverlappingV1Frame( Frame& frame, bool& has_last_v1_end, U64& last_v1_end );

    SingleWireAnalyzerSettings mSettings;
    std::unique_ptr<SingleWireAnalyzerResults> mResults;
    AnalyzerChannelData* mDataChannel;

    SingleWireSimulationDataGenerator mSimulationDataGenerator;
    bool mSimulationInitialized;
};

extern "C" ANALYZER_EXPORT const char* __cdecl GetAnalyzerName();
extern "C" ANALYZER_EXPORT Analyzer* __cdecl CreateAnalyzer();
extern "C" ANALYZER_EXPORT void __cdecl DestroyAnalyzer( Analyzer* analyzer );

#endif // SINGLE_WIRE_ANALYZER_H
