# Headcase

An 8D audio effect with a head in it. Drag a sound around the head, over it, behind it, or straight through the skull. VST3, AU, CLAP and a standalone app on macOS; VST3 and CLAP on Windows. A FintonLabs project, for headphones.

![Four parts of one sound circling the head](docs/four-way.png)

## Quick start

1. Install it with [Audio by Fintonlabs](https://github.com/justynroberts/audio-by-fintonlabs/releases/latest) (Mac and Windows), or take the disk image from this repo's releases. Then quit and reopen your music software so it sees the plug-in.
2. Headcase is an effect, not an instrument. Put it on an audio or instrument track, after anything that makes the sound, and put your headphones on.
3. It opens on the preset Slow orbit. Play the track: the sound circles your head once every 4 bars. Headcase makes no sound of its own, so something has to be playing through it.
4. Drag the coloured dot in either picture to place the sound. "From above" moves it left, right, forward and back; "From the right" moves it forward, back, up and down. Drag it into the head and it sits between your ears.
5. Motion picks how it moves, One cycle takes sets how long one lap lasts (1 beat to 16 bars), and Amount sets how far it travels. Or press Draw a path and drag a loop around the head.
6. Split into divides the sound into Lows and highs or Four bands, each with its own dot. Click a part's name to choose which one the controls move.
7. Room adds space around the sound. Leave Mix at 100%: settings in between colour the sound.
8. For a stronger effect, pick In one ear, out the other from the preset menu at the top. If it all sounds flat, check you are on headphones: on loudspeakers most of the effect is lost.

The rest of this README covers what else it does, how to build it and its limits.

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
