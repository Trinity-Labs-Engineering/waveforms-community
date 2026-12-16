#include "SpectrumEngine.h"

#include <algorithm>
#include <cmath>

namespace artemis::spectrum
{
SpectrumEngine::SpectrumEngine()
    : juce::Thread ("Artemis spectrum FFT"),
      fifoLeftSamples (fifoCapacity, 0.0f),
      fifoRightSamples (fifoCapacity, 0.0f),
      leftHistory (fftSize, 0.0f),
      rightHistory (fftSize, 0.0f),
      fftData (fftSize * 2, 0.0f)
{
    startThread (juce::Thread::Priority::low);
}

SpectrumEngine::~SpectrumEngine()
{
    signalThreadShouldExit();
    notify();
    stopThread (2000);
}

void SpectrumEngine::prepare (double newSampleRate)
{
    if (newSampleRate > 0.0)
        sampleRate.store (newSampleRate, std::memory_order_relaxed);
}

void SpectrumEngine::push (const juce::AudioBuffer<float>& buffer) noexcept
{
    const auto channels = buffer.getNumChannels();
    const auto samples = buffer.getNumSamples();
    if (channels <= 0 || samples <= 0)
        return;

    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo.prepareToWrite (samples, start1, size1, start2, size2);
    const auto* left = buffer.getReadPointer (0);
    const auto* right = channels > 1 ? buffer.getReadPointer (1) : left;
    auto copy = [&] (int target, int source, int count)
    {
        for (int index = 0; index < count; ++index)
        {
            fifoLeftSamples[static_cast<std::size_t> (target + index)] = left[source + index];
            fifoRightSamples[static_cast<std::size_t> (target + index)] = right[source + index];
        }
    };
    copy (start1, 0, size1);
    copy (start2, size1, size2);
    fifo.finishedWrite (size1 + size2);
    if (size1 + size2 < samples)
        droppedSamples.fetch_add (static_cast<std::uint64_t> (samples - size1 - size2), std::memory_order_relaxed);
}

Frame SpectrumEngine::snapshot() const
{
    const std::scoped_lock lock (frameMutex);
    return latestFrame;
}

void SpectrumEngine::run()
{
    while (! threadShouldExit())
    {
        drainInput();
        wait (3);
    }
}

void SpectrumEngine::drainInput()
{
    while (fifo.getNumReady() > 0)
    {
        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        fifo.prepareToRead (fifo.getNumReady(), start1, size1, start2, size2);
        auto consume = [&] (int source, int count)
        {
            for (int index = 0; index < count; ++index)
            {
                leftHistory[static_cast<std::size_t> (historyWrite)] = fifoLeftSamples[static_cast<std::size_t> (source + index)];
                rightHistory[static_cast<std::size_t> (historyWrite)] = fifoRightSamples[static_cast<std::size_t> (source + index)];
                historyWrite = (historyWrite + 1) % fftSize;
                historyCount = std::min (fftSize, historyCount + 1);
                ++samplesSinceAnalysis;
                if (historyCount == fftSize && samplesSinceAnalysis >= hopSize)
                {
                    samplesSinceAnalysis = 0;
                    analyse();
                }
            }
        };
        consume (start1, size1);
        consume (start2, size2);
        fifo.finishedRead (size1 + size2);
    }
}

void SpectrumEngine::analyse()
{
    Frame next;
    {
        const std::scoped_lock lock (frameMutex);
        next.sequence = latestFrame.sequence + 1;
    }
    next.sampleRate = sampleRate.load (std::memory_order_relaxed);
    next.frequencies.reserve (outputBinCount);

    const auto frequencyRatio = maximumFrequency / minimumFrequency;
    for (int index = 0; index < outputBinCount; ++index)
    {
        const auto proportion = static_cast<float> (index) / static_cast<float> (outputBinCount - 1);
        const auto frequency = minimumFrequency * std::pow (frequencyRatio, proportion);
        next.frequencies.push_back (frequency);
    }

    analyseChannel (leftHistory, next.left, next.sampleRate);
    analyseChannel (rightHistory, next.right, next.sampleRate);

    const std::scoped_lock lock (frameMutex);
    latestFrame = std::move (next);
}

void SpectrumEngine::analyseChannel (const std::vector<float>& channelHistory,
                                     ChannelFrame& channelFrame,
                                     double currentSampleRate)
{
    std::fill (fftData.begin(), fftData.end(), 0.0f);
    for (int index = 0; index < fftSize; ++index)
        fftData[static_cast<std::size_t> (index)] = channelHistory[static_cast<std::size_t> ((historyWrite + index) % fftSize)];

    window.multiplyWithWindowingTable (fftData.data(), fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    channelFrame.magnitudesDb.reserve (outputBinCount);
    const auto nyquist = currentSampleRate * 0.5;
    const auto frequencyRatio = maximumFrequency / minimumFrequency;
    const auto frequencyStep = std::pow (frequencyRatio, 1.0f / static_cast<float> (outputBinCount - 1));
    const auto halfStep = std::sqrt (frequencyStep);
    const auto normalisation = 2.0f / static_cast<float> (fftSize * 0.5);

    const auto firstPeakBin = juce::jmax (1, static_cast<int> (std::ceil (minimumFrequency * fftSize / currentSampleRate)));
    const auto lastPeakBin = juce::jmin (
        fftSize / 2,
        static_cast<int> (std::floor (juce::jmin (static_cast<double> (maximumFrequency), nyquist)
                                      * fftSize / currentSampleRate)));
    for (int bin = firstPeakBin; bin <= lastPeakBin; ++bin)
    {
        const auto db = juce::jmax (
            floorDb,
            juce::Decibels::gainToDecibels (
                fftData[static_cast<std::size_t> (bin)] * normalisation, floorDb));
        if (db > channelFrame.peakDb)
        {
            channelFrame.peakDb = db;
            channelFrame.peakFrequencyHz = static_cast<float> (bin * currentSampleRate / fftSize);
        }
    }

    for (int index = 0; index < outputBinCount; ++index)
    {
        const auto proportion = static_cast<float> (index) / static_cast<float> (outputBinCount - 1);
        const auto frequency = minimumFrequency * std::pow (frequencyRatio, proportion);
        float db = floorDb;
        if (frequency <= nyquist && firstPeakBin <= lastPeakBin)
        {
            const auto lowerFrequency = index == 0 ? minimumFrequency : frequency / halfStep;
            const auto upperFrequency = index == outputBinCount - 1 ? maximumFrequency : frequency * halfStep;
            const auto lowerBin = juce::jlimit (
                firstPeakBin, lastPeakBin,
                static_cast<int> (std::floor (lowerFrequency * fftSize / currentSampleRate)));
            const auto upperBin = juce::jlimit (
                lowerBin, lastPeakBin,
                static_cast<int> (std::ceil (juce::jmin (static_cast<double> (upperFrequency), nyquist)
                                             * fftSize / currentSampleRate)));
            float magnitude = 0.0f;
            for (int bin = lowerBin; bin <= upperBin; ++bin)
                magnitude = juce::jmax (magnitude, fftData[static_cast<std::size_t> (bin)]);
            db = juce::jmax (
                floorDb,
                juce::Decibels::gainToDecibels (magnitude * normalisation, floorDb));
        }
        channelFrame.magnitudesDb.push_back (db);
    }
}
}
