#include "CompressorMeterEngine.h"

#include <algorithm>
#include <cmath>

namespace artemis::compressor
{
namespace
{
float clampFinite (float value, float fallback, float minimum, float maximum) noexcept
{
    return std::clamp (std::isfinite (value) ? value : fallback, minimum, maximum);
}
}

void CompressorMeterEngine::prepare (double newSampleRate) noexcept
{
    if (newSampleRate > 0.0 && std::isfinite (newSampleRate))
        sampleRate.store (newSampleRate, std::memory_order_relaxed);
    envelopeDb = meterFloorDb;
}

void CompressorMeterEngine::setParameters (Parameters values) noexcept
{
    thresholdDb.store (clampFinite (values.thresholdDb, -24.0f, meterFloorDb, 12.0f), std::memory_order_relaxed);
    ratio.store (clampFinite (values.ratio, 4.0f, 1.0f, 100.0f), std::memory_order_relaxed);
    kneeDb.store (clampFinite (values.kneeDb, 6.0f, 0.0f, 48.0f), std::memory_order_relaxed);
    attackMs.store (clampFinite (values.attackMs, 10.0f, 0.1f, 2000.0f), std::memory_order_relaxed);
    releaseMs.store (clampFinite (values.releaseMs, 100.0f, 1.0f, 10000.0f), std::memory_order_relaxed);
}

Parameters CompressorMeterEngine::getParameters() const noexcept
{
    return {
        thresholdDb.load (std::memory_order_relaxed),
        ratio.load (std::memory_order_relaxed),
        kneeDb.load (std::memory_order_relaxed),
        attackMs.load (std::memory_order_relaxed),
        releaseMs.load (std::memory_order_relaxed),
    };
}

float CompressorMeterEngine::transferOutputDb (float inputDb, const Parameters& parameters) noexcept
{
    const auto threshold = parameters.thresholdDb;
    const auto safeRatio = std::max (1.0f, parameters.ratio);
    const auto knee = std::max (0.0f, parameters.kneeDb);
    // This is the transfer function from guitarix's compressor.dsp. Its knee
    // runs from threshold-knee to threshold and interpolates the ratio. Keep
    // the original 0.001 dB perturbation used to make a zero knee safe.
    const auto levelAboveKneeStart = std::max (0.0f, knee + inputDb - threshold);
    const auto kneeProgress = std::clamp (levelAboveKneeStart / (knee + 0.001f), 0.0f, 1.0f);
    const auto effectiveRatio = 1.0f - kneeProgress + kneeProgress * safeRatio;
    const auto gainDb = levelAboveKneeStart * (1.0f - effectiveRatio) / effectiveRatio;
    return inputDb + gainDb;
}

void CompressorMeterEngine::push (const juce::AudioBuffer<float>& buffer) noexcept
{
    const auto channels = buffer.getNumChannels();
    const auto samples = buffer.getNumSamples();
    if (channels <= 0 || samples <= 0)
        return;

    double sumSquares = 0.0;
    for (int channel = 0; channel < channels; ++channel)
    {
        const auto* input = buffer.getReadPointer (channel);
        for (int sample = 0; sample < samples; ++sample)
        {
            const auto value = static_cast<double> (input[sample]);
            sumSquares += value * value;
        }
    }

    const auto meanSquare = sumSquares / static_cast<double> (channels * samples);
    const auto blockDb = meanSquare > 0.0
        ? std::max (meterFloorDb, static_cast<float> (10.0 * std::log10 (meanSquare)))
        : meterFloorDb;
    const auto parameters = getParameters();
    const auto smoothingMs = blockDb > envelopeDb ? parameters.attackMs : parameters.releaseMs;
    const auto seconds = std::max (0.0001, static_cast<double> (smoothingMs) * 0.001);
    const auto coefficient = static_cast<float> (
        std::exp (-static_cast<double> (samples) / (sampleRate.load (std::memory_order_relaxed) * seconds)));
    envelopeDb = blockDb + coefficient * (envelopeDb - blockDb);

    const auto outputDb = transferOutputDb (envelopeDb, parameters);
    // Odd values mark an in-progress publication; even values are complete
    // frames. This keeps HTTP snapshots coherent without locking audio.
    publishedSequence.fetch_add (1, std::memory_order_acq_rel);
    publishedBlockSamples.store (samples, std::memory_order_relaxed);
    publishedDetectorDb.store (envelopeDb, std::memory_order_relaxed);
    publishedOutputDb.store (outputDb, std::memory_order_relaxed);
    publishedGainReductionDb.store (std::max (0.0f, envelopeDb - outputDb), std::memory_order_relaxed);
    publishedSequence.fetch_add (1, std::memory_order_release);
}

Frame CompressorMeterEngine::snapshot() const noexcept
{
    Frame result;
    std::uint64_t before = 0;
    do
    {
        before = publishedSequence.load (std::memory_order_acquire);
        if ((before & 1u) != 0u)
            continue;
        result.sampleRate = sampleRate.load (std::memory_order_relaxed);
        result.blockSamples = publishedBlockSamples.load (std::memory_order_relaxed);
        result.detectorLevelDb = publishedDetectorDb.load (std::memory_order_relaxed);
        result.outputLevelDb = publishedOutputDb.load (std::memory_order_relaxed);
        result.gainReductionDb = publishedGainReductionDb.load (std::memory_order_relaxed);
        result.parameters = getParameters();
        result.sequence = publishedSequence.load (std::memory_order_acquire);
    }
    while (before != result.sequence);
    result.sequence /= 2;
    return result;
}
}
