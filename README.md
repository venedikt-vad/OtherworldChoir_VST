# OtherworldChoir

OtherworldChoir 2.1 is a 64-bit Windows instrument (VST3 and CLAP) built in C++20 with iPlug2. It synthesizes 1–16 singers per MIDI note, with up to 16 simultaneous notes. Hold a note or chord to sustain the vowel indefinitely; no samples are required.

## Install in FL Studio

1. Close FL Studio, run the setup EXE and select VST3. Keep the standard folder unless your host scans another location. For a local VST3-only install from an existing Release build, run **`Install-OtherworldChoir.cmd`** instead.
2. In FL Studio, open **Options → Manage plugins**, turn on **Verify plugins**, and click **Find installed plugins**. For an updated build, also enable **Rescan previously verified plugins**.
3. Add **OtherworldChoir** as a generator in the Channel Rack. Hold a chord around MIDI notes 48–67 and move your mod wheel (MIDI CC1) or the **Vowel Morph** slider to sweep from AAH through OOH to EEH.

Build output: `build-release/out/OtherworldChoir.vst3`.

## Build the Windows installer

Run `.\Build-Installer.cmd` from PowerShell in a prepared checkout. It builds both Release formats and creates `build-release/installer/OtherworldChoir-<version>-Windows-x64-Setup.exe`. Distribute just that EXE. Users can select VST3, CLAP or both, choose each scan folder independently, and uninstall through Windows Settings → Apps. To remove a previously installed format or move it without leaving a duplicate, uninstall before reinstalling.

The build generates the wizard artwork and setup icon from `Docs/SVG/Logo.svg` and the plug-in's color palette. In the format picker, a filled diamond means selected; use Tab and Space to change selections with the keyboard. Windows High Contrast uses the standard Inno Setup format picker.

On a fresh machine, prepare iPlug2 and VST3 as described under **Build and test** below. Install Inno Setup 6.3+ (6.x) with `ISCC.exe` in its default location or on PATH. For a fresh iPlug2 checkout with only placeholder CLAP folders, run:

```powershell
$deps = "$iplug/Dependencies/IPlug"
Move-Item "$deps/CLAP_SDK" "$deps/CLAP_SDK-placeholder"
Move-Item "$deps/CLAP_HELPERS" "$deps/CLAP_HELPERS-placeholder"
git clone https://github.com/free-audio/clap.git "$deps/CLAP_SDK"
git -C "$deps/CLAP_SDK" checkout --detach e0657772aac32bb40ab383d9bc2e342ee77aab6a
git clone https://github.com/free-audio/clap-helpers.git "$deps/CLAP_HELPERS"
git -C "$deps/CLAP_HELPERS" checkout --detach a380c978f429103e08afc1d17e9efbf3e3c96ee2
.\Build-Installer.cmd "-DIPLUG2_DIR=$iplug"
```

CMake remembers the dependency path. Ordinary fresh CMake builds remain VST3-only unless `-DOTHERWORLD_BUILD_CLAP=ON` is set.

## Getting started

Click the preset name at the top to open the **Preset Browser**. Choose a category on the left and click a preset on the right to load it. Double-click to load it and close the browser. The header arrows step through the library. Start with **Dark Monastery** for a lower register, **Fallen Angels** for descending shimmer or **Cosmic Prayer** for slowly evolving vowels.

Click the half-filled diamond at the bottom left, just before **Output**, to switch between light and dark mode. The plug-in remembers your choice across sessions.

- **Save Current** captures the current settings. **Import** copies an existing `.owc` file into your library; **Export** writes a copy of the selected preset. Save and import use the selected user category, or **User** if you're browsing All Presets, Favorites, or Factory.
- Click **+** at the bottom of the category list to add a category. Drag preset rows to reorder them. Right-click a user preset for **Rename**, **Change Category**, and **Delete**.
- Click the diamond beside a preset to toggle it in **Favorites**. A filled diamond marks a favorite. The plugin remembers presets, categories, ordering, and favorites across sessions in your local Windows user profile. Save your DAW project to recall unsaved edits to a sound.

### Choir

| Section | Controls |
| --- | --- |
| Vowel | **Vowel Morph** blends AAH → OOH → EEH. The dot follows the first singer's modulated position. **Formant** moves the vocal resonances down or up without retuning the note. |
| Singers | **Singers** sets the number of voices per note. **Ensemble** spreads tuning; **Humanize** varies entrances, expression and vocal color. **Drift** adds slow tuning changes. **Vibrato** develops after the onset. **Air** adds an exhalation; **Width** sets stereo separation. Dots show the newest note's singers by pan and pitch. |
| Envelope | **Attack**, **Decay**, **Sustain**, and **Release** shape each note independently. |
| Layers | Blend **Abyss** (−24), **Bass** (−12), **Main** and **Heaven** (+12 semitones). The lower registers have darker resonances. The bars under the faders indicate activity. Registers beyond MIDI 0–127 are omitted. |

### Effects

The signal passes through Character → Chorus → Reverb with shimmer → Output. **Mix** at zero bypasses the corresponding wet signal.

- **Character:** cutoff and resonance shape a low-pass filter. Darkness rolls off treble and emphasizes lows. Warmth applies soft saturation. The slate-gray line previews the filter over the live black output spectrum.
- **Chorus:** 1–8 modulated stereo delays. This count is independent of Singers. Rate, depth, feedback and stereo spread set their movement. The display shows a two-second window of the left delay paths.
- **Reverb:** size changes the internal delay lengths, pre-delay offsets the onset, diffusion scatters early reflections, and modulation moves the delay taps. Tone controls high-frequency damping; low cut filters the input. The preview illustrates early reflections and five seconds of decay. **Freeze** captures the current room tail. Engage it after playing a chord, then turn it off to let the room decay. The audio in the frozen buffer is not stored with a patch.
- **Shimmer:** feeds shifted room audio back into the reverb. Select Heaven (+12), Abyss (−12), Fifth (+7) or Dual (both octaves). Pitch trim adds ±12 semitones. The small knob beside **Reverb** mixes the entire wet signal, including shimmer. Feedback adds recirculation without cutting the fresh room signal, and damping softens it.

### Motion

**Amount** blends the base vowel with an evolving AAH–EEH sweep. Choose sine, triangle or smooth random; **Individuality** offsets each singer's movement. **Free** uses Rate in Hz. Sync divisions follow host tempo and playback position (one bar = four quarter notes). The vertical line marks the current position and dots show the singers' vowels. With Amount at zero the base vowel is stationary.

Sound controls are host parameters. The synth responds to note velocity, sustain pedal (CC64), and pitch bend (±2 semitones). V1 projects can restore the original 16 controls with defaults for new parameters. The synthesis and effects have changed, and normalized automation for chorus rate/depth and reverb decay now covers a wider range.

### Reading the displays

- The formant plot shows which frequencies the selected vowel emphasizes. The stereo scope shows the output common to both channels (black) and their difference (slate gray). The L/R bars display output peaks.
- The ADSR graph follows the envelope gain curve. Short segments are expanded for visibility and the sustain section is illustrative: its duration is controlled by the held key or pedal.
- Drag vertically from the number or rim of a knob. Hold Shift for fine adjustments and double-click to reset. For lower CPU use, reduce Singers or mute unused layers. Output controls final level before soft limiting.

## Build and test

Use Visual Studio 2022 with **Desktop development with C++** and a Windows SDK, CMake 3.21+, and Git. If KickBass already builds on this machine, use the same prepared `IPLUG2_DIR`. For a fresh dependency setup in PowerShell:

```powershell
$iplug = "$HOME/otherworld-iplug2"
git clone https://github.com/iPlug2/iPlug2.git $iplug
git -C $iplug checkout --detach 04619fa22e87946e4a01a95dff5b0c7fb4d91f2b
$sdk = "$iplug/Dependencies/IPlug/VST3_SDK"
Move-Item -LiteralPath $sdk -Destination "$sdk-placeholder"
git clone --branch v3.8.0_build_66 --single-branch https://github.com/steinbergmedia/vst3sdk.git $sdk
git -C $sdk checkout --detach 9fad9770f2ae8542ab1a548a68c1ad1ac690abe0
git -C $sdk submodule update --init base pluginterfaces public.sdk cmake
```

From this project folder:

```powershell
cmake -S . -B build-release -G 'Visual Studio 17 2022' -A x64 "-DIPLUG2_DIR=$iplug"
cmake --build build-release --config Release --parallel
ctest --test-dir build-release -C Release --output-on-failure
```

The tests cover vowel spectra, all factory patches, octave layers, envelope and sustain behavior, sync, freeze, full-load timing, VST3 loading, MIDI timing and state recall. To exercise the editor in the VST3 test host:

```powershell
& build-release/Plugin/Release/OtherworldVst3Smoke.exe build-release/out/OtherworldChoir.vst3/Contents/x86_64-win/OtherworldChoir.vst3 --editor
```

Use `--screens` instead of `--editor` to write `choir.png`, `effects.png`, `motion.png` and `dark-mode.png` in the working directory. For DSP-only builds without the framework or SDK, configure a separate build directory with `-DOTHERWORLD_BUILD_PLUGIN=OFF`.
