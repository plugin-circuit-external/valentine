/*
    Valentine as module.wasm: the original's processor, wrapped by the kit's plugin.cpp. VALENTINE_HEADLESS leaves out the
    editor, which is ui.wasm (editor.cpp). sync.h lists what the two exchange beside parameters and states.
*/

#include "sync.h"

#include <wclap_juce/plugin.h>

#include <clap/plugin-features.h>

namespace
{
using namespace valentine_sync;

/** Runs on the main thread, while the audio thread may be processing. */
struct Page final : wclap_juce::PageExtension
{
    void receive (juce::AudioProcessor& processor, std::uint8_t type, const void* payload, std::size_t size) override
    {
        if (type == kPreset)
        {
            juce::String name;
            if (juce::MemoryBlock contents; UserPresets::read (payload, size, name, contents))
                presets.add (name, contents);
        }
        else if (type == kView)
        {
            if (int32_t width = 0; read (payload, size, width))
                static_cast<ValentineAudioProcessor&> (processor).saveGUIwidth (juce::jlimit (0, 10000, (int) width));
        }
    }

    void opened() override { justOpened = true; }

    void update (juce::AudioProcessor& processor, const Sender& send) override
    {
        auto& p = static_cast<ValentineAudioProcessor&> (processor);

        Meters meters {};
        const auto isNew = take (p.getInputMeterSource(), meters.input) | take (p.getOutputMeterSource(), meters.output);
        meters.reduction = p.getGrMeterSource().getReductionLevel (0);

        if (std::exchange (justOpened, false))
        {
            for (const auto& [name, contents] : presets.list())
            {
                const auto preset = UserPresets::write (name, contents);
                send (kPreset, preset.getData(), preset.getSize());
            }

            const int32_t width = p.getSavedGUIwidth();
            send (kView, &width, sizeof (width));
        }
        else if (isNew)
        {
            send (kMeters, &meters, sizeof (meters));
        }
    }

private:
    /** False if nothing was measured since the last call. The source's highest level is only used here: the numbers that stand
        until the user clicks them are those of the page. */
    static bool take (FFAU::LevelMeterSource& source, Meters::Channel (&channels)[2])
    {
        auto isNew = false;
        for (int i = 0; i < juce::jmin (2, source.getNumChannels()); ++i)
        {
            channels[i] = { source.getMaxOverallLevel (i), source.getRMSLevel (i) };
            isNew |= channels[i].peak >= 0.0f;
        }
        source.clearAllMaxNums(); // below 0
        return isNew;
    }

    UserPresets presets;
    bool justOpened = false;
};
} // namespace

std::unique_ptr<wclap_juce::PageExtension> wclap_juce::createPageExtension() { return std::make_unique<Page>(); }

const wclap_juce::PluginInfo& wclap_juce::getPluginInfo()
{
    static const char* const features[] = { CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_COMPRESSOR,
                                            CLAP_PLUGIN_FEATURE_DISTORTION, nullptr };

    static const PluginInfo info {
        "com.ToteBagLabs.Valentine", // the original's bundle id, it has no CLAP
        "Valentine",
        "Tote Bag Labs",
        "https://github.com/tote-bag-labs/valentine",
        JucePlugin_VersionString,
        "Compressor and distortion meant to pump and breathe",
        features,
        "/ui/index.html",
        1000,
        562
    };

    return info;
}
