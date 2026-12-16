#include "PluginProcessor.h"

#include <juce_audio_utils/juce_audio_utils.h>

SpectrumAudioProcessor::SpectrumAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput ("Stereo input", juce::AudioChannelSet::stereo(), true))
{
}

void SpectrumAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

bool SpectrumAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    return layouts.getMainOutputChannelSet().isDisabled()
        && (input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo());
}

void SpectrumAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    engine.push (buffer);
    // This processor is deliberately input-only: the analyser must never
    // create a second path from a tapped bus back to JACK playback.
}

juce::AudioProcessorEditor* SpectrumAudioProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpectrumAudioProcessor();
}
