# Architecture

The product is Headcase; the working folder on the original machine is `surround`.

## Commands

```sh
cmake -B build -DHEADCASE_JUCE_PATH=<JUCE checkout>   # or leave it off to fetch 8.0.9
cmake --build build -j8                               # builds all formats and installs to ~/Library
cmake --build build -j8 --target headcase_plugin_tests   # quickest check of a UI or processor change
ctest --test-dir build --output-on-failure            # both suites; -R engine or -R plugin for one
clang++ -std=c++17 -O3 -Icore tests/engine_tests.cpp -o /tmp/et && /tmp/et   # engine only, no CMake
<headcase_plugin_tests> --snapshots <folder>          # PNGs of the real editor in seven states
uv run --with numpy --with pillow tools/render_head.py   # redraw the head
uv run --with pillow tools/make_icon.py                  # then the icon
auval -v aufx Fhdc Fntl
```

## Shape

- `core/` is header-only C++17 with no JUCE. `Motion.h` holds map space and `motionPosition()`; `Engine.h` is the audio.
- `plugin/` is the JUCE wrapper: parameters, presets and state in `Processor.cpp`, the whole UI in `Editor.cpp`.
- `assets/head-*.png` and `ear-*.png` are ray-marched by `tools/render_head.py`. The ear images are white with alpha, and the editor fades them by level.

## Things that span files

- **The picture and the sound share `motionPosition()`.** The editor does not ask the engine where a source is; it calls the same function with the processor's `beat`. Change motion there and both follow. A new motion goes at the end of the enum, because sessions save its index.
- **Map space is not metres.** -1..1 on each axis, skull radius `kSkull`, distance stretched by `mapToMetres()`. The head image is scaled from `kSkull`, so changing it moves the drawing too, and shifts loudness: rerun the engine tests.
- **Control rate is 32 samples.** `control()` sets targets, and everything audible ramps to them. Use `slide()` for delays, `ease()` for gains that depend on position and `set()` for plain knobs. Using `set()` for a position gain clicks when a source crosses the skull wall, and the test "jumping sides..." catches it.
- **Bass travels through its own delay line**, matched to the sources' average travel time. Without it the crossover notches.
- **`kTrim`** is the loudness match between default settings and bypass, checked by the engine tests.
- **Drawn paths are not parameters.** They live in the processor behind a spin lock (the audio thread only tries it) and are saved as `Path` children of the state.
- **Hosts re-send the current program after loading a session.** `setCurrentProgram()` ignores a repeat so it cannot wipe edits; the UI calls `loadPreset()` directly.
- **Transport:** with the host playing, phase comes from its song position, so renders repeat. Stopped, it free-runs from there. Bars are taken as 4 beats.
