#if JucePlugin_Build_Standalone

#include <memory>

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace
{
class SpectrumStandaloneApp final : public juce::JUCEApplication
{
public:
    SpectrumStandaloneApp()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = JucePlugin_Name;
        options.filenameSuffix = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName = "~/.config";
       #endif
        properties.setStorageParameters (options);
    }

    const juce::String getApplicationName() override { return JucePlugin_Name; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override { return false; }
    void anotherInstanceStarted (const juce::String&) override {}

    void initialise (const juce::String&) override
    {
        auto* settings = properties.getUserSettings();
        // JUCE defaults effect standalones to muted input as feedback
        // protection. A passive analyser must always receive the selected
        // capture/JACK input, irrespective of an older saved setting.
        settings->setValue ("shouldMuteInput", false);

        constexpr juce::StandalonePluginHolder::PluginInOuts channels[] { { 2, 0 } };
        const juce::Array<juce::StandalonePluginHolder::PluginInOuts> channelConfig (
            channels, juce::numElementsInArray (channels));

        window = std::make_unique<juce::StandaloneFilterWindow> (
            getApplicationName(),
            juce::LookAndFeel::getDefaultLookAndFeel().findColour (
                juce::ResizableWindow::backgroundColourId),
            settings, false, juce::String(), nullptr, channelConfig, false);
        window->getPluginHolder()->getMuteInputValue() = false;
        const auto headless = juce::SystemStats::getEnvironmentVariable (
            "ARTEMIS_SPECTRUM_HEADLESS", "0").getIntValue() != 0;
        if (headless && window->getDeviceManager().getCurrentAudioDeviceType() != "JACK")
            window->getDeviceManager().setCurrentAudioDeviceType ("JACK", true);
        window->setVisible (! headless);
    }

    void shutdown() override
    {
        window = nullptr;
        properties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (window != nullptr && window->getPluginHolder() != nullptr)
            window->getPluginHolder()->savePluginState();
        quit();
    }

private:
    juce::ApplicationProperties properties;
    std::unique_ptr<juce::StandaloneFilterWindow> window;
};
}

JUCE_CREATE_APPLICATION_DEFINE (SpectrumStandaloneApp)

#endif
