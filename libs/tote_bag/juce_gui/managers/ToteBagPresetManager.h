/*
  ==============================================================================

    VPresetManager.h
    Created: 3 Jan 2020 1:11:35pm
    Author:  Jose Diaz

  ==============================================================================
*/

#pragma once

#include <juce_core/juce_core.h>

namespace
{
constexpr std::string_view presetFileExtension = ".tbp";
constexpr std::string_view presetFileExtensionWildcard = "*.tbp";
#if JUCE_WINDOWS
constexpr std::string_view directorySeparator = "\\";
#else
constexpr std::string_view directorySeparator = "/";
#endif
}

namespace juce
{
class AudioProcessor;
class FileChooser;
}

class ToteBagPresetManager
{
public:
    using PresetSavedCallback = std::function<void()>;

    ToteBagPresetManager (juce::AudioProcessor* inProcessor);

    /** Returns the number of presets loaded to the local presets array */
    const int getNumberOfPresets();

    /** Opens a window and saves preset to the selected location */
    void savePresetToFile();

    /** Opens a window and loads preset from the selected location */
    void loadPresetFromFile();

    void loadPreset (int presetIndex);

    void loadNextPreset();

    void loadPreviousPreset();

    /** Returns the present name for a given index of the preset directory */
    const juce::String getPresetName (int inPresetIndex);
    /** Returns the name of the currently loaded preset */
    const juce::String getCurrentPresetName();

    int getCurrentPresetIndex();

    /** Allows caller to set the name of the currently loaded preset. used to facilitate state restore */
    void setLastChosenPresetName (juce::String newPresetName);

    void setPresetSavedCallback (PresetSavedCallback callback);

    /** Iterates over the preset directory and adds the files to localPresets  */
    void updatePresetList();

private:
    /** Resets the processor to its default state, creating an "Untitled" preset */
    void createDefaultPreset();

    void savePreset (juce::File presetToSave);

    void loadPreset (juce::File presetToLoad);

    void chooseFileAndSave (const juce::File& initialFile);

#ifdef __EMSCRIPTEN__
    /** Loads a file the user has picked and adds it to the preset directory */
    void importPreset (const juce::File& file);

    /** The name of a preset in the directory, whatever its case, or an empty string */
    juce::String getExistingPresetName (const juce::String& name);
#endif

    int findPresetIndex (const juce::String& presetName);

    juce::File presetDirectory;
    juce::String currentPresetName {"Untitled"};
    int mCurrentPresetIndex {0};
    juce::Array<juce::String> presetList;

    juce::AudioProcessor* processor;

    PresetSavedCallback onPresetSaved;

    std::shared_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToteBagPresetManager)
};
