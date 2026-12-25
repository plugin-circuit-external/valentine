/*
    What the editor (ui.wasm) and the engine (module.wasm) exchange beside parameters and states. Both sides hold a complete
    ValentineAudioProcessor. The editor's never plays: it is what the editor edits and shows.

        file     both           a preset of the user, see wclap_juce/file_sync.h. To the module when one is saved or loaded from a
                                file; back when a page opens
        view     both           i32 width of the editor. Back once, when a page opens, after the files
        meters   module -> UI   Meters, while audio is processed

    Everything here runs on the main thread.
*/

#pragma once

#include "PluginProcessor.h"

#include <wclap_juce/file_sync.h>
#include <wclap_juce/protocol.h>

#include <cstring>

namespace valentine_sync
{
enum Frame : uint8_t
{
    kFile = juce::webclap::protocol::firstPluginType,
    kView,
    kMeters
};

/** False if the frame is damaged. */
template <typename T>
bool read (const void* data, size_t size, T& value)
{
    static_assert (std::is_trivially_copyable_v<T>);
    if (size != sizeof (T))
        return false;
    std::memcpy (&value, data, sizeof (T));
    return true;
}

//==============================================================================
/** The highest level since the last frame and what the original's meter shows as RMS, per channel. */
struct Meters
{
    struct Channel
    {
        float peak, rms;
    };

    Channel input[2], output[2];
    float reduction, unused;
};

//==============================================================================
/** The folder of the preset menu, the original's: see ToteBagPresetManager. */
inline juce::File getPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Tote Bag").getChildFile (JucePlugin_Name);
}
} // namespace valentine_sync
