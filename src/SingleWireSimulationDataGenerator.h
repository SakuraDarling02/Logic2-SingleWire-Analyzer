#ifndef SINGLE_WIRE_SIMULATION_DATA_GENERATOR_H
#define SINGLE_WIRE_SIMULATION_DATA_GENERATOR_H

#include <SimulationChannelDescriptor.h>
#include <cstdint>
#include <vector>

class SingleWireAnalyzerSettings;

class SingleWireSimulationDataGenerator
{
public:
    SingleWireSimulationDataGenerator();
    ~SingleWireSimulationDataGenerator();

    void Initialize( U32 simulation_sample_rate, SingleWireAnalyzerSettings* settings );
    U32 GenerateSimulationData( U64 newest_sample_requested, U32 sample_rate,
                                SimulationChannelDescriptor** simulation_channel );

protected:
    void AdvanceUs( double duration_us );
    void EmitNextTransaction();
    void EmitDhtPacket( const uint8_t bytes[ 5 ], double start_low_us );
    void EmitCustomPacket( const std::vector<uint8_t>& bits );

    SingleWireAnalyzerSettings* mSettings;
    U32 mSimulationSampleRateHz;
    U32 mPacketCounter;

    SimulationChannelDescriptor mSimulationData;
};

#endif // SINGLE_WIRE_SIMULATION_DATA_GENERATOR_H
