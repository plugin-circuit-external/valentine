/*
    What the editor (ui.wasm) and the engine (module.wasm) exchange beside parameters and states. Both sides hold a complete
    ValentineAudioProcessor. The editor's never plays: it is what the editor edits and shows.

        preset   both           a preset of the user: u32 length of the file's name, the name, the file. To the module when one is
                                saved or loaded from a file; back when a page opens
        view     both           i32 width of the editor. Back once, when a page opens, after the presets
        meters   module -> UI   Meters, while audio is processed

    Everything here runs on the main thread.
*/

#pragma once

#include "PluginProcessor.h"

#include <wclap_juce/protocol.h>

#include <cstring>
#include <map>

namespace valentine_sync
{
enum Frame : uint8_t
{
    kPreset = juce::webclap::protocol::firstPluginType,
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
/** The files of the preset menu. Where the file system doesn't take them they are kept in memory. */
class UserPresets
{
public:
    std::map<juce::String, juce::MemoryBlock> list() const
    {
        auto presets = kept;
        for (const auto& file : folder.findChildFiles (juce::File::findFiles, false, "*.tbp"))
            if (juce::MemoryBlock contents; file.loadFileAsData (contents))
                presets[file.getFileName()] = contents;
        return presets;
    }

    void add (const juce::String& name, const juce::MemoryBlock& contents)
    {
        if (! folder.getChildFile (name).replaceWithData (contents.getData(), contents.getSize()))
            kept[name] = contents;
    }

    static juce::MemoryBlock write (const juce::String& name, const juce::MemoryBlock& contents)
    {
        juce::MemoryOutputStream out;
        out.writeInt ((int) name.getNumBytesAsUTF8());
        out.write (name.toRawUTF8(), name.getNumBytesAsUTF8());
        out.write (contents.getData(), contents.getSize());
        return out.getMemoryBlock();
    }

    static bool read (const void* data, size_t size, juce::String& name, juce::MemoryBlock& contents)
    {
        juce::MemoryInputStream in (data, size, false);
        const auto length = in.readInt();
        if (length <= 0 || length > in.getNumBytesRemaining())
            return false;
        const auto* bytes = static_cast<const char*> (data) + 4;
        name = juce::String::fromUTF8 (bytes, length);
        contents.replaceAll (bytes + length, size - 4 - (size_t) length);
        return name.endsWith (".tbp") && name == juce::File::createLegalFileName (name);
    }

private:
    // the original's, see ToteBagPresetManager
    const juce::File folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                  .getChildFile ("Tote Bag")
                                  .getChildFile (JucePlugin_Name);
    std::map<juce::String, juce::MemoryBlock> kept;
};
} // namespace valentine_sync
