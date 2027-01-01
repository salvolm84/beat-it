# Beat It — variable-tempo mapper → MIDI tempo map

A native macOS (Apple Silicon) JUCE app. It loads a song, tracks every beat (including tempo drift,
ramps and sudden changes), lets you check and fix the grid by ear with a metronome, and exports a
MIDI file whose tempo map lines up the DAW grid with the recording. It is built for Reaper.

## Download

Get `BeatIt-<version>-macOS-arm64.zip` from the
[Releases page](https://github.com/salvolm84/beat-it/releases). It needs an Apple Silicon Mac with macOS 11 or later.

The app is signed ad hoc, not notarized by Apple, so macOS blocks it the first time you open it.
After unzipping and moving it to /Applications, either:

* right-click **Beat It** ▸ **Open** ▸ **Open**, or
* if macOS says the app "is damaged", run `xattr -dr com.apple.quarantine "/Applications/Beat It.app"` in Terminal.

## Build

Requirements: Xcode command line tools, CMake ≥ 3.22. Everything else (JUCE 8.0.15, BTrack,
libsamplerate) is downloaded by CMake on the first configure and linked statically.

```sh
./build.sh            # configure, build, run the self-test
./build.sh install    # ...and copy "Beat It.app" to /Applications
```

The app is at `build/BeatIt_artefacts/Release/Beat It.app`.

## Workflow

The side panel's sections (Analysis, Grid & Bars, Playback, Export) collapse when you click their headers. Hover the
waveform to see the time and bar.beat under the cursor. **View ▸ Theme** switches between *Studio* (dark blue, the
default) and *Classic*.

1. **Open** a WAV / MP3 / AIFF / FLAC / M4A file (or drop it on the window). Analysis runs
   automatically and takes about 1 s per 2 minutes of audio.
2. **Check**: play with the metronome on. Orange lines are bar starts and the curve below is
   BPM per beat.
3. **Fix** anything that's off:
   * Wrong tempo octave (twice or half the real tempo): use **/2** / **x2**, or narrow the BPM range.
   * Bars start on the wrong beat: use **Bar start < >** or **Auto**, or right-click a beat → *Set as bar start*.
   * Grid on the off-beats (beat lines between the kick and bass hits, common in reggae, ska and swing): click
     **½ beat** to move every beat by half a beat. The moved beats are snapped to transients again. Then check the bar start.
   * Individual beats: drag them (hold Cmd for fine moves), double-click to add, Option-click to delete.
     During playback, press **B** to add a beat at the playhead. Undo/redo with Cmd+Z / Cmd+Shift+Z or the arrows in the top bar.
   * Song played to a click? Tick **Constant tempo**.
4. **Export ▾ ▸ MIDI tempo map…** (Cmd+E). The Export menu in the top bar also holds the other exports.
   * **Reaper project (song + tempo map)…** creates a project folder with `<name>.RPP` and a copy of the song.
     The song sits on its own track, and the project's tempo envelope has one point per beat, so the grid matches
     the recording as soon as you open it. With a pre-count, the song simply starts after the count-in, so no
     padding is needed. The song's track uses the *Time* timebase, so tempo edits never stretch it.
   * **Metronome audio (WAV)…** (Cmd+Option+E) writes the click alone as a mono 24-bit WAV.
     It has the same sample rate and length as the song, so it lines up when placed at 0:00. It is
     normalised to a 0 dBFS peak. Bar starts are accented if *Accent* is on in the Playback panel.
5. **Optional pre-count (count-in).** Set **Pre-count** in the Export panel to 1–16 beats. All exports
   (MIDI, CSV, metronome WAV) then start with that many extra beats at the song's opening tempo. The panel
   shows the exact silence this adds (seconds and samples).
   * The editor shows it straight away: the song moves right by the silence, and a shaded *Pre-count* region holds the
     count-in beats. They're dimmed and follow the song's first beats, so they can't be edited directly. Playback
     includes the silence, and the metronome clicks the count-in.
   * The silence amount stays fixed while you edit beats. It is only recalculated when you change the pre-count,
     re-analyze, change the processing options or use x2 / /2, so files you have already padded stay in sync.
   * The audio has to be delayed by the same amount. **Pad audio folder with pre-count…** takes every audio
     file directly in a folder (sub-folders are skipped), puts that silence in front of each one, and writes WAV copies
     to a `Pre-count N beats` sub-folder. Originals are left alone. Sample rate, channel count and bit depth are kept.
   * In Reaper, drop the padded files, the metronome WAV and the MIDI tempo map at 0:00. They all line up.
     Don't pad a metronome WAV that was already exported with the pre-count.

### Importing into Reaper

The quickest way is **Export ▾ ▸ Reaper project…**: open the `.RPP` it writes and you're done. To add the tempo
map to a project you already have, use the MIDI file instead:

1. New project, then put the audio item at **0:00**. Set the audio track's timebase to *Time*
   (Track ▸ right-click ▸ Track timebase) so the new tempo map doesn't stretch it.
2. *Insert ▸ Media file…* ▸ choose the exported `.mid` ▸ answer **Yes** to *"Import tempo map
   from MIDI file?"*.
3. Every beat of the grid now sits on a beat of the recording. The optional "Click" track has a
   wood-block note on every beat, so you can check alignment directly in Reaper.

### How the MIDI file is laid out

* Format 1, 960 PPQ by default, with **one tempo event per beat**. Tick 0 = the very start of the audio file.
* Tempo values are rounded with error feedback, so no drift builds up; every beat lands within
  about 0.0005 ms of the detected audio beat.
* If the music doesn't start right away, evenly spaced *lead-in beats* fill the gap before the
  first detected beat.
* If the first downbeat isn't at the start of a bar, bar 1 becomes a short *pickup bar* (e.g. 2/4),
  so bar 2 starts exactly on the downbeat.
* Time signatures 1–16 over 2/4/8/16 are supported (e.g. 6/8: tempo stays in quarter notes, as the MIDI spec requires).

## How the detection works

* **[BTrack](https://github.com/adamstark/BTrack)** (Adam Stark, Queen Mary University of
  London, GPL-3) is the beat tracker. Audio is mixed to mono and resampled to 44.1 kHz with
  **[libsamplerate](https://github.com/libsndfile/libsamplerate)**, because BTrack's constants assume
  that rate.
* BTrack is a real-time (causal) tracker, so it lags behind tempo ramps and needs a few seconds to
  re-lock after a sudden change. Because the whole file is available, Beat It runs BTrack
  **forwards and backwards**. It then uses dynamic programming to choose, section by section, the beats
  that best fit the onsets with smooth tempo. On test songs with sudden tempo changes this raised
  accuracy (F-measure) from 0.92 to 0.99.
* In breaks and other sparse, quiet passages there is too little onset evidence to track, and both passes tend to
  drift (typically fitting one beat too few before the band comes back in). When the tempo before and after such a
  passage agrees and a whole number of beats at that tempo fills it, while the tracker's count does not, the passage
  is re-spaced at the steady tempo. That only happens if the new beats also sit on the passage's soft onsets at least
  as well, so a real ritardando is left alone.
* BTrack only reports tempos between 80 and 160 BPM. Slow songs are detected automatically when
  every other beat is much weaker, and then halved.
* If the song ends on a final hit that rings out, the beats the tracker keeps finding in the decay are dropped, so
  the map ends on the hit. A fade-out keeps its beats.
* Beats are then **snapped to transients** (high-resolution spectral flux with sub-sample
  interpolation) and smoothed with a local linear fit. Optional cleanups fill in missed beats and
  remove doubled ones.
* **Bar starts** are guessed from chord changes (a chromagram) and low-frequency (kick) energy.

## Using the analysis in another project

The analysis code (`src/core`) is also a CMake library, `beatit::core`. Fetch this repository with
`FetchContent` (or `add_subdirectory`) from a JUCE project and link `beatit::core`. Used this way, the
app and the test are not built, the parent project's JUCE is used, and BTrack and libsamplerate come
along (built position-independent, so plug-ins can link them). The core's sources are compiled into the
target that links it, which must also link `juce_audio_basics` and `juce_audio_formats`.

## App icon

The icon is generated by `tools/make_icon.py`, which writes `resources/icon.svg`, `resources/icon_1024.png` and
`resources/AppIcon.icns` (all sizes from 16 to 1024 px). It needs `rsvg-convert`, Pillow and `iconutil`. Rerun it after editing the design.

## Tests

`BeatItTest` builds synthetic songs with a known variable tempo: steady → ramp → sudden drop → ramp,
a drifting syncopated groove, and a 72 BPM ballad. It scores the detected beats against the ground
truth, then reads the exported MIDI back through JUCE's MIDI timing code to check that every MIDI
beat lands on its audio beat. It also covers pickup and time-signature edge cases and checks that
metronome clicks are sample-accurate when rendered offline.

```sh
./build/BeatItTest_artefacts/Release/BeatItTest [out-dir]         # out-dir: also writes the test WAVs + MIDI
./build/BeatItTest_artefacts/Release/BeatItTest --compare a.wav a.mp3   # decoder alignment + beat comparison
```

Current results: F-measure 0.99–1.0, mean timing error 2–3 ms. WAV and MP3 decode with 0 samples of offset.

## Licence

Beat It links JUCE (GPL-3 / commercial) and BTrack (GPL-3), so the app as built is GPL-3.
