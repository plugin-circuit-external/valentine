/*
  ==============================================================================

    VPresetManager.cpp
    Created: 3 Jan 2020 1:11:35pm
    Author:  Jose Diaz

  ==============================================================================
*/

#include "ToteBagPresetManager.h"

#include <juce_audio_processors/juce_audio_processors.h>

#if !VALENTINE_HEADLESS
    #include <juce_gui_basics/juce_gui_basics.h>
#endif

ToteBagPresetManager::ToteBagPresetManager (juce::AudioProcessor* inProcessor)
    : processor (inProcessor)
{
    presetDirectory = juce::File (
        (juce::File::getSpecialLocation (juce::File::userDocumentsDirectory))
            .getFullPathName()
        + static_cast<std::string> (directorySeparator) + "Tote Bag"
        + static_cast<std::string> (directorySeparator) + processor->getName());

    // checks if preset directory is there—if not, it creates the directory
    if (!presetDirectory.exists())
        presetDirectory.createDirectory();

    updatePresetList();
}

#ifdef __EMSCRIPTEN__
namespace
{
/** The file's name for a preset, which is also the one that is displayed and saved in the state. */
juce::String getLegalPresetFileName (const juce::String& presetName)
{
    const juce::String extension (static_cast<std::string> (presetFileExtension));

    // juce::File takes a name that starts with ~ for an absolute path, and browsers
    // remove dots at the start of a download's name
    const auto name = juce::File::createLegalFileName (presetName)
                          .trimCharactersAtStart ("~. \t")
                          .trim();

    return juce::File::createLegalFileName ((name.isEmpty() ? "Untitled" : name)
                                            + extension);
}
} // namespace
#endif

#if !VALENTINE_HEADLESS
void ToteBagPresetManager::savePresetToFile()
{
    #ifdef __EMSCRIPTEN__
    // A browser's download asks for no name
    auto* window =
        new juce::AlertWindow ("Save preset", {}, juce::MessageBoxIconType::NoIcon);
    window->addTextEditor ("name", currentPresetName);
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (
        true,
        juce::ModalCallbackFunction::create ([this, window] (int result) {
            if (result == 1)
            {
                chooseFileAndSave (presetDirectory.getChildFile (
                    getLegalPresetFileName (window->getTextEditorContents ("name"))));
            }
        }),
        true);
    window->getTextEditor ("name")->grabKeyboardFocus();
    #else
    chooseFileAndSave (presetDirectory.getChildFile (currentPresetName));
    #endif
}

void ToteBagPresetManager::chooseFileAndSave (const juce::File& initialFile)
{
    fileChooser = std::make_shared<juce::FileChooser> (
        "Save a file: ",
        initialFile,
        static_cast<std::string> (presetFileExtensionWildcard));

    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                  | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& chooser) {
                                  const auto file = chooser.getResult();

                                  if (file != juce::File())
                                  {
                                      savePreset (file);
                                  }
                              });
}

void ToteBagPresetManager::loadPresetFromFile()
{
    fileChooser = std::make_shared<juce::FileChooser> (
        "Load a file: ",
        presetDirectory,
        static_cast<std::string> (presetFileExtensionWildcard));

    fileChooser->launchAsync (
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& chooser) {
            const auto file = chooser.getResult();

            if (file != juce::File())
            {
    #ifdef __EMSCRIPTEN__
                importPreset (file);
    #else
                loadPreset (file);
    #endif
            }
        });
}
#endif

#ifdef __EMSCRIPTEN__
juce::String ToteBagPresetManager::getExistingPresetName (const juce::String& name)
{
    // The host's file system may not tell upper from lower case
    updatePresetList();
    for (const auto& existing : presetList)
    {
        if (existing.equalsIgnoreCase (name))
        {
            return existing;
        }
    }

    return {};
}

void ToteBagPresetManager::importPreset (const juce::File& file)
{
    juce::MemoryBlock ownState, data;
    processor->getStateInformation (ownState);
    file.loadFileAsData (data);

    const auto getXml = [] (const juce::MemoryBlock& state) {
        return juce::AudioProcessor::getXmlFromBinary (
            state.getData(),
            static_cast<int> (state.getSize()));
    };
    const auto ownXml = getXml (ownState);
    const auto xml = getXml (data);

    if (ownXml == nullptr || xml == nullptr || !xml->hasTagName (ownXml->getTagName()))
    {
        return; // not one of our presets
    }

    const juce::String extension (static_cast<std::string> (presetFileExtension));
    auto name = file.getFileName();
    if (name.endsWithIgnoreCase (extension))
    {
        name = name.dropLastCharacters (extension.length());
    }

    // The user can't put files into the preset directory, so it gets a copy. It never
    // replaces another preset: it gets a free name, or if the same preset is already
    // there, that one is loaded.
    auto preset = presetDirectory.getChildFile (getLegalPresetFileName (name));
    const auto baseName = preset.getFileNameWithoutExtension();

    for (int number = 2;; ++number)
    {
        // The name in it has to be the file's, or the preset isn't found in the list
        xml->setAttribute ("PresetName", preset.getFileNameWithoutExtension());

        const auto existingName = getExistingPresetName (preset.getFileNameWithoutExtension());
        if (existingName.isEmpty())
        {
            juce::AudioProcessor::copyXmlToBinary (*xml, data);
            preset.replaceWithData (data.getData(), data.getSize());
            break;
        }

        const auto existing = presetDirectory.getChildFile (existingName + extension);
        juce::MemoryBlock existingData;
        existing.loadFileAsData (existingData);
        if (const auto existingXml = getXml (existingData))
        {
            existingXml->setAttribute ("PresetName", preset.getFileNameWithoutExtension());
            if (existingXml->isEquivalentTo (xml.get(), true))
            {
                preset = existing;
                break;
            }
        }

        // A name is cut after 124 characters, the number has to stay
        preset = presetDirectory.getChildFile (getLegalPresetFileName (
            baseName.substring (0, 112) + " " + juce::String (number)));
    }

    updatePresetList();
    loadPreset (preset);

    if (onPresetSaved)
    {
        onPresetSaved();
    }
}
#endif

void ToteBagPresetManager::loadPreset (juce::File presetToLoad)
{
    // if preset successfully loads, save its name and index
    juce::MemoryBlock presetBinary;
    if (presetToLoad.loadFileAsData (presetBinary))
    {
        currentPresetName = presetToLoad.getFileNameWithoutExtension();

        // current preset name is set my set State Info
        processor->setStateInformation (presetBinary.getData(),
                                        static_cast<int> (presetBinary.getSize()));
    }
}

void ToteBagPresetManager::loadPreset (int index)
{
    auto presetToLoad = juce::File (
        presetDirectory.getFullPathName() + static_cast<std::string> (directorySeparator)
        + getPresetName (index) + static_cast<std::string> (presetFileExtension));
    loadPreset (presetToLoad);
}

void ToteBagPresetManager::loadNextPreset()
{
    auto newPresetIndex = mCurrentPresetIndex + 1;
    if (newPresetIndex > presetList.size() - 1)
    {
        newPresetIndex = 0;
    }
    loadPreset (newPresetIndex);
}

void ToteBagPresetManager::loadPreviousPreset()
{
    auto newPresetIndex = mCurrentPresetIndex - 1;
    if (newPresetIndex < 0)
    {
        newPresetIndex = presetList.size() - 1;
    }
    loadPreset (newPresetIndex);
}

const juce::String ToteBagPresetManager::getPresetName (int inPresetIndex)
{
    return presetList[inPresetIndex];
}

const juce::String ToteBagPresetManager::getCurrentPresetName()
{
    return currentPresetName;
}

int ToteBagPresetManager::getCurrentPresetIndex()
{
    return mCurrentPresetIndex;
}

const int ToteBagPresetManager::getNumberOfPresets()
{
    return presetList.size();
}

void ToteBagPresetManager::setLastChosenPresetName (juce::String newPresetName)
{
    currentPresetName = newPresetName;
    mCurrentPresetIndex = findPresetIndex (currentPresetName);
}

void ToteBagPresetManager::createDefaultPreset()
{
    auto& parameters = processor->getParameters();

    for (int i = 0; i < parameters.size(); i++)
    {
        auto parameter =
            (juce::AudioProcessorParameterWithID*) parameters.getUnchecked (i);

        const float defaultValue = parameter->getDefaultValue();

        parameter->setValueNotifyingHost (defaultValue);
    }

    currentPresetName = "Untitled";
}

void ToteBagPresetManager::savePreset (juce::File presetFile)
{
    // check if the file passed in actually exists. if not, create it
    if (!presetFile.exists())
        presetFile.create();
    else
        presetFile.deleteFile();

    // update preset name for GUI display
    currentPresetName = presetFile.getFileNameWithoutExtension();

    // allocate memory on the stack, and fill it with our preset data
    juce::MemoryBlock destinationData;
    processor->getStateInformation (destinationData);

    // write the preset data to file
    presetFile.appendData (destinationData.getData(), destinationData.getSize());

#ifdef __EMSCRIPTEN__
    // The chooser's file goes to the user as a download, this one into the list
    presetFile.copyFileTo (presetDirectory.getChildFile (presetFile.getFileName()));
#endif

    updatePresetList();

    if (onPresetSaved)
    {
        onPresetSaved();
    }
}

void ToteBagPresetManager::updatePresetList()
{
    presetList.clear();

    auto directoryIterator = juce::RangedDirectoryIterator (
        juce::File (presetDirectory),
        false,
        static_cast<std::string> (presetFileExtensionWildcard),
        juce::File::TypesOfFileToFind::findFiles);

    for (auto entry : directoryIterator)
        presetList.add (entry.getFile().getFileNameWithoutExtension());
}

int ToteBagPresetManager::findPresetIndex (const juce::String& presetName)
{
    const auto foundPreset = std::find (presetList.begin(), presetList.end(), presetName);

    if (foundPreset != presetList.end())
    {
        return static_cast<int> (foundPreset - presetList.begin());
    }

    return 0;
}

void ToteBagPresetManager::setPresetSavedCallback (PresetSavedCallback callback)
{
    onPresetSaved = callback;
}
