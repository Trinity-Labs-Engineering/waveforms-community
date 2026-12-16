#include "CompressorMeterEngine.h"

#include <cmath>
#include <iostream>

int main()
{
    using artemis::compressor::CompressorMeterEngine;
    using artemis::compressor::Parameters;

    Parameters hardKnee { -24.0f, 4.0f, 0.0f, 10.0f, 100.0f };
    if (std::abs (CompressorMeterEngine::transferOutputDb (-30.0f, hardKnee) - -30.0f) > 0.001f
        || std::abs (CompressorMeterEngine::transferOutputDb (-12.0f, hardKnee) - -21.0f) > 0.001f)
    {
        std::cerr << "Hard-knee transfer is incorrect\n";
        return 1;
    }

    Parameters softKnee { -24.0f, 4.0f, 8.0f, 10.0f, 100.0f };
    const auto atKneeStart = CompressorMeterEngine::transferOutputDb (-32.0f, softKnee);
    const auto atKneeMiddle = CompressorMeterEngine::transferOutputDb (-28.0f, softKnee);
    const auto atThreshold = CompressorMeterEngine::transferOutputDb (-24.0f, softKnee);
    if (std::abs (atKneeStart - -32.0f) > 0.001f
        || std::abs (atKneeMiddle - -30.4f) > 0.002f
        || std::abs (atThreshold - -30.0f) > 0.002f)
    {
        std::cerr << "Soft knee does not match the Guitarix transfer function\n";
        return 1;
    }

    CompressorMeterEngine engine;
    engine.prepare (48000.0);
    engine.setParameters ({ -24.0f, 4.0f, 0.0f, 0.1f, 100.0f });
    juce::AudioBuffer<float> buffer (2, 480);
    buffer.clear();
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            buffer.setSample (channel, sample, 0.5f);
    engine.push (buffer);
    const auto loud = engine.snapshot();
    if (loud.sequence != 1 || loud.detectorLevelDb < -7.0f || loud.detectorLevelDb > -5.0f
        || loud.gainReductionDb <= 0.0f || loud.outputLevelDb >= loud.detectorLevelDb)
    {
        std::cerr << "Audio-block telemetry is incorrect\n";
        return 1;
    }

    buffer.clear();
    engine.push (buffer);
    const auto release = engine.snapshot();
    if (release.sequence != 2 || release.detectorLevelDb <= -96.0f || release.detectorLevelDb >= loud.detectorLevelDb)
    {
        std::cerr << "Release smoothing is incorrect\n";
        return 1;
    }

    return 0;
}
