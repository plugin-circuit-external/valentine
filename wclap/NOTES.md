# Valentine

A WCLAP port of [Valentine](https://github.com/tote-bag-labs/valentine) by Jose Diaz Rohena, Tote Bag Labs (GPL-3.0, release
v1.0.1). It is not an official build.

Build: `scripts/build-port.sh ../valentine` in `circuit-forge`. It needs the submodule `libs/ff_meters`.

## What works

Tried by script in the kit's test page, in Chromium, WebKit and Firefox:

- every knob and button, typing a value, double click for the default, and that the host's changes are shown
- the meters for input, output and gain reduction, the info page
- saving a preset, loading one from a file, the arrows and the menu, also after reopening the editor
- loading a state with the editor open, resizing, and the size after reopening
- in Chromium and WebKit: editing before the host runs any audio

The editor was compared with `docs/valentine_screenshot.png` and with pictures that the unchanged original drew natively.

The sound was compared natively with the unchanged original: 108 renders, the parameters and the states are identical to the
bit. The built module was compared with it as well, see the numbers in "Sound".

The latency is reported to the host, 6 samples at 48 kHz. An impulse comes out of the built module after 6 samples.

## Sound

The module against the native original, 3 s each, nine settings and bypass: bypass is identical, without saturation it differs by
-139 dB or less, with it by -87 dB or less. That comes from the maths library and denormals: with musl's functions, `pow` instead of
Apple's `exp10` and denormals kept in the native build, all of them are identical to the bit.

## What doesn't

- Saved and loaded presets are only kept between sessions if the host gives the plugin a folder (not tested). The original keeps
  them in "Documents/Tote Bag/Valentine".
- There is no way to delete a preset, as in the original, where one deletes the file.
- Saving a preset under a name that is in the list replaces that preset without asking. Loading a file replaces none: if another
  preset has its name, it becomes "MyPreset 2".
- Names lose the characters a file can't have, such as `#`, `,` and `/`, and every `~` and `.` at the start, and are cut after 124.
  Without any left the preset is called "Untitled".
- The link to GitHub on the info page opens a new tab. A native host may ignore it.
- The meters are updated about 30 times a second.

Not tested: the page in a native host, long sessions.

## What was changed

- `createEditor()` returns nothing with `VALENTINE_HEADLESS`: `module.wasm` plays and has no editor, `ui.wasm` holds a second
  processor that is only edited and shown.
- `ToteBagPresetManager` opens its file dialogs asynchronously, as pages have no others. In the web editor saving asks for a
  name, downloads the file and adds it to the list. A loaded file is added too, if it is a preset, and gets its file's name.
  `updatePresetList()` is public, because the presets arrive from the module after the manager was made.
- A value that is "nan" in a preset or state becomes the parameter's default.
- `PresetPanel` clears its callback when it is deleted, as a file dialog can now outlive it.

The engine is unchanged. When no audio is processed, or in bypass, this editor lets the meters fall to zero (`editor.cpp`).

## Licences in the source tree

- ff_meters is under the BSD 3-clause licence, Roboto and Roboto Mono under Apache 2.0.
- The logo and the pictures of Totie count as the author's own, the original names no other source.
