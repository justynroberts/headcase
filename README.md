# Headcase

An 8D audio effect with a head in it. Drag a sound around the head, over it, behind it, or straight through the skull. VST3, AU and a standalone app. A FintonLabs project, for headphones.

![Four parts of one sound circling the head](docs/four-way.png)

## What it does

- **Two views of one head.** Drag sources from above and from the right-hand side. The ears light up with what each one hears.
- **Inside the skull.** Bring a source into the head and the room vanishes, the top end goes and it sits between your ears. *Skull* sets how muffled that is.
- **One track, up to four sources.** Split the sound into lows and highs, or bass, body, bite and air, and move each by itself.
- **Motion in time with the song.** Orbit, swing, through the head, figure of eight, wander, or draw your own loop. How you draw it is how it plays. One cycle takes from 1 beat to 16 bars (of 4 beats).
- **Bass stays in the middle.** Everything below 110 Hz is left centred by default, so the low end does not swim.
- **Every setting can be automated**, including each source's position.

![In one ear, out the other](docs/through.png)

## Install

[Audio by Fintonlabs](https://github.com/justynroberts/audio-by-fintonlabs) installs Headcase on Mac and Windows and keeps it up to date. For a Mac there is also a [disk image](https://github.com/justynroberts/headcase/releases/latest) with the VST3, the AU and a standalone app. You need macOS 11 or newer, or 64-bit Windows 10 or newer.

## Build on a Mac

You need Xcode's command line tools and CMake 3.22 or newer (`brew install cmake`).

```sh
cmake -B build
cmake --build build -j8
```

The first configure downloads JUCE 8.0.9. To use a copy you already have, add `-DHEADCASE_JUCE_PATH=/path/to/JUCE`. The build copies the plugins into `~/Library/Audio/Plug-Ins` (`-DHEADCASE_INSTALL=OFF` stops that). Rescan plugins in your DAW afterwards.

## Test

```sh
ctest --test-dir build --output-on-failure
auval -v aufx Fhdc Fntl
```

## Limits

This is a prototype. The direction cues come from a model of an average head, not from measurements, so front/back and height are less certain than left/right, and vary from person to person. On loudspeakers most of the effect is lost. Mix settings between 0 and 100% colour the sound, because the dry and moving signals overlap.

## Licence

Headcase's own code is MIT. It is built on [JUCE](https://juce.com), which has its own licence (AGPLv3 or commercial) that applies to anything you distribute. Barlow is under the SIL Open Font License (`assets/OFL-Barlow.txt`).
