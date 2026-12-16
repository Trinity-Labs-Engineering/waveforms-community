#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <cstdint>

namespace artemis::compressor
{
constexpr float meterFloorDb = -96.0f;

struct Parameters
{
    float thresholdDb = -24.0f;
    float ratio = 4.0f;
    float kneeDb = 6.0f;
    float attackMs = 10.0f;
    float releaseMs = 100.0f;
};

struct Frame
{
    std::uint64_t sequence = 0;
    double sampleRate = 0.0;
    int blockSamples = 0;
    float detectorLevelDb = meterFloorDb;
    float outputLevelDb = meterFloorDb;
    float gainReductionDb = 0.0f;
    Parameters parameters;
};

/** A passive, real-time-safe compressor gain-computer monitor.

    The engine never changes the audio buffer. It runs the same static soft-knee
    transfer calculation used by the UI and smooths its detector at audio-block
    cadence so attack/release are visible in the marker and GR meter.
*/
class CompressorMeterEngine final
{
public:
    CompressorMeterEngine() = default;
    void prepare (double newSampleRate) noexcept;
    void setParameters (Parameters newParameters) noexcept;
    Parameters getParameters() const noexcept;
    void push (const juce::AudioBuffer<float>& buffer) noexcept;
    Frame snapshot() const noexcept;

    static float transferOutputDb (float inputDb, const Parameters& parameters) noexcept;

private:
    std::atomic<double> sampleRate { 48000.0 };
    std::atomic<float> thresholdDb { -24.0f };
    std::atomic<float> ratio { 4.0f };
    std::atomic<float> kneeDb { 6.0f };
    std::atomic<float> attackMs { 10.0f };
    std::atomic<float> releaseMs { 100.0f };

    float envelopeDb = meterFloorDb;
    std::atomic<std::uint64_t> publishedSequence { 0 };
    std::atomic<int> publishedBlockSamples { 0 };
    std::atomic<float> publishedDetectorDb { meterFloorDb };
    std::atomic<float> publishedOutputDb { meterFloorDb };
    std::atomic<float> publishedGainReductionDb { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompressorMeterEngine)
};
}
