#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

namespace artemis::spectrum
{
constexpr int fftOrder = 13;
constexpr int fftSize = 1 << fftOrder;
constexpr int outputBinCount = 384;
constexpr float minimumFrequency = 20.0f;
constexpr float maximumFrequency = 20000.0f;
constexpr float floorDb = -96.0f;

struct ChannelFrame
{
    std::vector<float> magnitudesDb;
    float peakFrequencyHz = 0.0f;
    float peakDb = floorDb;
};

struct Frame
{
    std::uint64_t sequence = 0;
    double sampleRate = 0.0;
    std::vector<float> frequencies;
    ChannelFrame left;
    ChannelFrame right;
};

class SpectrumEngine final : private juce::Thread
{
public:
    SpectrumEngine();
    ~SpectrumEngine() override;

    void prepare (double newSampleRate);
    void push (const juce::AudioBuffer<float>& buffer) noexcept;
    Frame snapshot() const;

private:
    void run() override;
    void drainInput();
    void analyse();
    void analyseChannel (const std::vector<float>& channelHistory,
                         ChannelFrame& channelFrame,
                         double currentSampleRate);

    static constexpr int fifoCapacity = fftSize * 4;
    static constexpr int hopSize = 512;
    juce::AbstractFifo fifo { fifoCapacity };
    std::vector<float> fifoLeftSamples;
    std::vector<float> fifoRightSamples;
    std::vector<float> leftHistory;
    std::vector<float> rightHistory;
    std::vector<float> fftData;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { fftSize, juce::dsp::WindowingFunction<float>::hann, false };
    std::atomic<double> sampleRate { 48000.0 };
    int historyWrite = 0;
    int historyCount = 0;
    int samplesSinceAnalysis = 0;
    mutable std::mutex frameMutex;
    Frame latestFrame;
    std::atomic<std::uint64_t> droppedSamples { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumEngine)
};
}
