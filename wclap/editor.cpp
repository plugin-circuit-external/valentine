/*
    Valentine's editor as ui.wasm.

    The original editor runs on the original's processor, which never processes audio here. The kit's bridge carries the
    parameters and states. The rest is the glue in this file, see sync.h: the user's presets, the preset's name, the editor's
    width and the meters.

    The editor reads the presets and its width when it is constructed. So it is created once the module has sent them.

    The exports at the end are called from webclap-ui.js.
*/

#include <emscripten.h>

#include <wclap_juce/editor.h>
#include <wclap_juce/editor_bridge.h>

#include "PluginEditor.h"
#include "WebFonts.h"
#include "sync.h"

EM_JS (void, wclap_js_send, (const void* data, int size), {
    const host = Module["webclapHost"];
    if (host && host.send) host.send (HEAPU8.slice (data, data + size));
});

namespace
{
using namespace valentine_sync;

struct App
{
    std::unique_ptr<juce::ScopedJuceInitialiser_GUI> juce;
    std::unique_ptr<ValentineAudioProcessor> processor;
    std::unique_ptr<juce::webclap::ProcessorBridge> bridge;
    std::unique_ptr<juce::AudioProcessorEditor> editor;

    // what the module has
    juce::String presetName;
    std::map<juce::String, juce::MemoryBlock> presets;

    juce::AudioBuffer<float> levels { 2, 8192 }, silence { 1, 1 };
    bool viewReceived = false, userResized = false;
    int lastWidth = 0, lastHeight = 0;
    double pixelRatio = 1.0, startTime = -1.0, lastScan = 0.0;
};

App* app = nullptr;

void sendToHost (const void* data, size_t size) { wclap_js_send (data, (int) size); }

void createEditor()
{
    app->editor.reset (app->processor->createEditorIfNeeded());
    app->editor->setTopLeftPosition (0, 0);
    app->lastWidth = app->editor->getWidth();
    app->lastHeight = app->editor->getHeight();
    juce::webclap::setDesktop (app->lastWidth, app->lastHeight, app->pixelRatio);

    app->editor->addToDesktop (0);
    app->editor->setVisible (true);
    app->bridge->sendResize (app->lastWidth, app->lastHeight);
}

void followSize()
{
    const auto width = app->editor->getWidth(), height = app->editor->getHeight();

    if (width == app->lastWidth && height == app->lastHeight)
        return;

    app->lastWidth = width;
    app->lastHeight = height;
    app->userResized = true;
    app->bridge->sendResize (width, height);

    // The original stores it when the editor closes, which a page may never get to do
    const int32_t view = width;
    app->bridge->sendPluginFrame (kView, &view, sizeof (view));
}

//==============================================================================
/** Makes the source measure a signal with these levels, so that it holds and decays them as it does in the original. */
void measure (FFAU::LevelMeterSource& source, const Meters::Channel (&channels)[2])
{
    const auto length = app->levels.getNumSamples();

    for (int i = 0; i < 2; ++i)
    {
        const auto peak = std::max (channels[i].peak, 0.0f), rms = channels[i].rms;
        const auto rest = ((double) rms * rms * length - (double) peak * peak) / (length - 1);
        auto* samples = app->levels.getWritePointer (i);
        juce::FloatVectorOperations::fill (samples, (float) std::sqrt (std::max (rest, 0.0)), length);
        samples[0] = peak;
    }

    source.measureBlock (app->levels);
}

void receiveFrame (juce::uint8 type, const juce::uint8* payload, size_t size)
{
    auto& p = *app->processor;

    if (type == kPreset)
    {
        // One that was saved here meanwhile is newer
        juce::String name;
        if (juce::MemoryBlock contents; UserPresets::read (payload, size, name, contents) && app->presets.count (name) == 0)
        {
            app->presets[name] = contents;
            UserPresets().add (name, contents);
        }
    }
    else if (type == kView && ! app->viewReceived)
    {
        int32_t width = 0;
        app->viewReceived = read (payload, size, width);

        p.getPresetManager().updatePresetList();
        p.getPresetManager().setLastChosenPresetName (p.getPresetManager().getCurrentPresetName()); // finds its place in the list

        // It may come late, when the host starts the module
        const auto isOpen = app->editor != nullptr;
        if (isOpen)
        {
            p.editorBeingDeleted (app->editor.get()); // as a plugin wrapper does
            app->editor.reset(); // stores its width
        }
        if (width > 0 && ! app->userResized)
            p.saveGUIwidth (width);
        if (isOpen)
            createEditor();
    }
    else if (type == kMeters)
    {
        Meters meters {};
        if (! read (payload, size, meters))
            return;

        measure (p.getInputMeterSource(), meters.input);
        measure (p.getOutputMeterSource(), meters.output);
        p.getGrMeterSource().measureBlock (app->silence); // or it would go back to no reduction at once
        p.getGrMeterSource().setReductionLevel (0, meters.reduction);
    }
}

void sendEdits (double timeMs)
{
    auto& p = *app->processor;

    // It is in the state and no parameter
    if (const auto name = p.getPresetManager().getCurrentPresetName(); name != app->presetName)
    {
        app->presetName = name;
        p.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true));
    }

    // The editor writes saved and loaded ones into the folder
    if (timeMs - app->lastScan > 300.0)
    {
        app->lastScan = timeMs;
        for (const auto& [name, contents] : UserPresets().list())
        {
            if (const auto known = app->presets.find (name); known != app->presets.end() && known->second == contents)
                continue;
            app->presets[name] = contents;
            const auto preset = UserPresets::write (name, contents);
            app->bridge->sendPluginFrame (kPreset, preset.getData(), preset.getSize());
        }
    }
}
} // namespace

extern "C"
{
EMSCRIPTEN_KEEPALIVE void wclap_ui_set_screen (int width, int height)
{
    juce::webclap::setScreenSize (width, height);
}

EMSCRIPTEN_KEEPALIVE int wclap_ui_init (double pixelRatio)
{
    if (app != nullptr)
        return 1;

    app = new App();
    app->pixelRatio = pixelRatio;

    juce::webclap::registerFont (WebFonts::DejaVuSans_ttf, (size_t) WebFonts::DejaVuSans_ttfSize, true);
    juce::webclap::registerFont (WebFonts::DejaVuSansBold_ttf, (size_t) WebFonts::DejaVuSansBold_ttfSize);
    juce::webclap::setDesktop (16, 16, pixelRatio);

    app->juce = std::make_unique<juce::ScopedJuceInitialiser_GUI>();
    app->processor = std::make_unique<ValentineAudioProcessor>();
    app->processor->getInputMeterSource().resize (2, 1); // the module has already averaged
    app->processor->getOutputMeterSource().resize (2, 1);
    app->processor->getGrMeterSource().resize (1, 1);
    app->silence.clear();
    app->presetName = app->processor->getPresetManager().getCurrentPresetName();
    app->bridge = std::make_unique<juce::webclap::ProcessorBridge> (*app->processor, sendToHost);
    app->bridge->onRemoteState = [] { app->presetName = app->processor->getPresetManager().getCurrentPresetName(); };
    app->bridge->onPluginFrame = receiveFrame;
    app->bridge->sendHello();
    return 1;
}

/** Returns the number of dirty rectangles to copy to the canvas. */
EMSCRIPTEN_KEEPALIVE int wclap_ui_frame (double timeMs)
{
    if (app == nullptr)
        return 0;

    if (app->startTime < 0)
        app->startTime = timeMs;

    // Without an answer from the module after a second, it shows the defaults
    if (app->editor == nullptr
        && ((app->bridge->getSnapshotsReceived() > 0 && app->viewReceived) || timeMs - app->startTime > 1000.0))
        createEditor();

    // They fall back when no audio is processed, also while the plugin is bypassed
    for (auto* source : { &app->processor->getInputMeterSource(), &app->processor->getOutputMeterSource(), &app->processor->getGrMeterSource() })
        source->decayIfNeeded();

    const auto changed = juce::webclap::tick (timeMs);

    if (app->editor != nullptr)
    {
        followSize();
        sendEdits (timeMs);
    }

    app->bridge->flush();

    return changed ? (int) juce::webclap::getDirtyRects().size() : 0;
}

EMSCRIPTEN_KEEPALIVE void wclap_ui_set_desktop (int width, int height, double pixelRatio)
{
    if (app != nullptr)
        app->pixelRatio = pixelRatio;

    juce::webclap::setDesktop (width, height, pixelRatio);
}

EMSCRIPTEN_KEEPALIVE const uint8_t* wclap_ui_framebuffer() { return juce::webclap::getFramebuffer(); }
EMSCRIPTEN_KEEPALIVE int wclap_ui_framebuffer_width()      { return juce::webclap::getFramebufferWidth(); }
EMSCRIPTEN_KEEPALIVE int wclap_ui_framebuffer_height()     { return juce::webclap::getFramebufferHeight(); }

/** x, y, width, height per rectangle, physical pixels. */
EMSCRIPTEN_KEEPALIVE const int* wclap_ui_dirty_rects()
{
    return reinterpret_cast<const int*> (juce::webclap::getDirtyRects().data());
}

EMSCRIPTEN_KEEPALIVE void wclap_ui_mouse (int type, float x, float y, int buttons, int modifiers)
{
    juce::webclap::mouse ((juce::webclap::MouseEventType) type, x, y, buttons, modifiers);
}

EMSCRIPTEN_KEEPALIVE int wclap_ui_wheel (float x, float y, float deltaX, float deltaY, int isSmooth, int modifiers)
{
    return juce::webclap::wheel (x, y, deltaX, deltaY, isSmooth != 0, modifiers) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int wclap_ui_key (int isDown, int keyCode, int textCharacter, int modifiers)
{
    return juce::webclap::key (isDown != 0, keyCode, (juce::juce_wchar) textCharacter, modifiers) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE void wclap_ui_focus (int hasFocus) { juce::webclap::focus (hasFocus != 0); }

EMSCRIPTEN_KEEPALIVE void wclap_ui_clipboard (const char* utf8)
{
    juce::webclap::setClipboardText (juce::String::fromUTF8 (utf8));
}

/** A protocol frame from the DSP side (relayed by the host). */
EMSCRIPTEN_KEEPALIVE void wclap_ui_receive (const uint8_t* data, int size)
{
    if (app != nullptr)
        app->bridge->receive (data, (size_t) size);
}

/** Parameter list as JSON, for test hosts that have no DSP module to ask. Not part of the protocol. */
EMSCRIPTEN_KEEPALIVE const char* wclap_ui_describe()
{
    static std::string json;

    if (app == nullptr)
        return "[]";

    juce::Array<juce::var> list;

    for (auto* parameter : app->processor->getParameters())
    {
        auto* object = new juce::DynamicObject();
        object->setProperty ("id", (juce::int64) juce::webclap::ProcessorBridge::clapIdFor (*parameter));
        object->setProperty ("name", parameter->getName (64));
        object->setProperty ("value", parameter->getValue());
        object->setProperty ("text", parameter->getCurrentValueAsText());
        list.add (juce::var (object));
    }

    json = juce::JSON::toString (juce::var (list), true).toStdString();
    return json.c_str();
}

/** Display text for a normalised value, for the same test hosts. */
EMSCRIPTEN_KEEPALIVE const char* wclap_ui_value_text (uint32_t clapId, double value)
{
    static std::string text;

    if (app == nullptr)
        return "";

    if (auto* parameter = app->bridge->findParameter (clapId))
        text = parameter->getText ((float) value, 32).toStdString();
    else
        text.clear();

    return text.c_str();
}
}
