#include "SpectrumEngine.h"

#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>

int main()
{
    constexpr double sampleRate = 48000.0;
    static_assert (artemis::spectrum::fftSize == 8192);
    static_assert (artemis::spectrum::minimumFrequency == 20.0f);
    static_assert (artemis::spectrum::maximumFrequency == 20000.0f);
    constexpr double leftTone = 1000.0;
    constexpr double rightTone = 2000.0;
    artemis::spectrum::SpectrumEngine engine;
    engine.prepare (sampleRate);
    juce::AudioBuffer<float> block (2, 512);
    double leftPhase = 0.0;
    double rightPhase = 0.0;
    for (int pass = 0; pass < 24; ++pass)
    {
        for (int sample = 0; sample < block.getNumSamples(); ++sample)
        {
            block.setSample (0, sample, static_cast<float> (0.5 * std::sin (leftPhase)));
            block.setSample (1, sample, static_cast<float> (0.25 * std::sin (rightPhase)));
            leftPhase += juce::MathConstants<double>::twoPi * leftTone / sampleRate;
            rightPhase += juce::MathConstants<double>::twoPi * rightTone / sampleRate;
        }
        engine.push (block);
        std::this_thread::sleep_for (std::chrono::milliseconds (1));
    }
    std::this_thread::sleep_for (std::chrono::milliseconds (100));
    const auto frame = engine.snapshot();
    const auto tolerance = sampleRate / artemis::spectrum::fftSize;
    if (frame.sequence == 0
        || frame.frequencies.size() != artemis::spectrum::outputBinCount
        || frame.left.magnitudesDb.size() != artemis::spectrum::outputBinCount
        || frame.right.magnitudesDb.size() != artemis::spectrum::outputBinCount
        || frame.frequencies.front() != artemis::spectrum::minimumFrequency
        || std::abs (frame.frequencies.back() - artemis::spectrum::maximumFrequency) > 0.01f
        || frame.left.peakFrequencyHz < artemis::spectrum::minimumFrequency
        || frame.left.peakFrequencyHz > artemis::spectrum::maximumFrequency
        || frame.right.peakFrequencyHz < artemis::spectrum::minimumFrequency
        || frame.right.peakFrequencyHz > artemis::spectrum::maximumFrequency
        || std::abs (frame.left.peakFrequencyHz - leftTone) > tolerance
        || std::abs (frame.right.peakFrequencyHz - rightTone) > tolerance)
    {
        std::cerr << "Expected independent 1 kHz / 2 kHz peaks, got "
                  << frame.left.peakFrequencyHz << " Hz / "
                  << frame.right.peakFrequencyHz << " Hz\n";
        return 1;
    }
    return 0;
}
