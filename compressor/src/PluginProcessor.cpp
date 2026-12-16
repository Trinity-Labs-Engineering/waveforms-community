#include "PluginProcessor.h"

#include <juce_audio_utils/juce_audio_utils.h>

CompressorMeterAudioProcessor::CompressorMeterAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput ("Stereo input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Stereo output", juce::AudioChannelSet::stereo(), true))
{
}

void CompressorMeterAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

bool CompressorMeterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    return input == layouts.getMainOutputChannelSet()
        && (input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo());
}

void CompressorMeterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    engine.push (buffer);
    // Passive side tap: Guitarix remains the audible compressor and this
    // plug-in only mirrors its gain-computer parameters for visual telemetry.
}

juce::AudioProcessorEditor* CompressorMeterAudioProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CompressorMeterAudioProcessor();
}
