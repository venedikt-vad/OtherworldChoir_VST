<p align="center">
  <img src="Docs/SVG/Logo-README.svg" alt="OtherworldChoir logo by VVAD" width="330" />
</p>

# OtherworldChoir

OtherworldChoir 2.1 is a sample-free choir synthesizer for 64-bit Windows DAWs (VST3 and CLAP). Play a note or chord and it builds a choir in real time, with 1–16 singers per note and up to 16 simultaneous notes. Hold the keys to sustain the choir indefinitely, sweep between AAH, OOH, and EEH, or add octave layers and shimmer to turn a simple chord into a moving vocal texture.

[Download on itch.io](https://venediktvad.itch.io/vst-otherworld-choir) · [Watch the showcase on YouTube](https://www.youtube.com/watch?v=KGM_KWK3aZ4)

<details>
<summary><strong>Screenshots</strong></summary>

![Choir tab with vowel morph, singer positions, envelope, and octave layers](screenshots/choir.png)

| Effects | Vowel motion |
| --- | --- |
| [![Effects tab with chorus, filter, reverb, and shimmer](screenshots/effects.png)](screenshots/effects.png) | [![Motion tab showing the vowel modulation curves](screenshots/motion.png)](screenshots/motion.png) |
| **Preset browser** | **Dark mode** |
| [![Preset browser with the built-in preset list](screenshots/preset-browser.png)](screenshots/preset-browser.png) | [![Choir tab in dark mode](screenshots/dark-mode.png)](screenshots/dark-mode.png) |

</details>

<details>
<summary><strong>How to install</strong></summary>

1. Close your DAW and run `OtherworldChoir-<version>-Windows-x64-Setup.exe`. Review the license and select **VST3**, **CLAP**, or both, depending on what your host supports. Keep the standard scan folders unless your DAW is configured to use different ones.
2. Open your DAW, rescan plug-ins, and load **OtherworldChoir** on an instrument track. In FL Studio, install **VST3**, then open **Options → Manage plugins**, turn on **Verify plugins**, and click **Find installed plugins**. When updating, also enable **Rescan previously verified plugins**. Add OtherworldChoir as a generator in the Channel Rack.

Uninstall through **Windows Settings → Apps**. Uninstall before changing formats or scan folders to avoid leaving duplicate plug-ins behind. For a local VST3-only install from an existing Release build, run `Install-OtherworldChoir.cmd`.

</details>

<details>
<summary><strong>How to use</strong></summary>

### Getting started

Hold a chord around MIDI notes 48–67 and move the **Vowel Morph** slider or your mod wheel (MIDI CC1). Use **Choir** to shape the voices, **Effects** to set the space, and **Motion** to animate the vowel over time.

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

</details>

<details>
<summary><strong>Build, test, and package</strong></summary>

Use Visual Studio 2022 with **Desktop development with C++** and a Windows SDK (MSVC x64 with C++20), CMake 3.21+, and Git. Set `IPLUG2_DIR` to a prepared checkout, or install the pinned dependencies in PowerShell:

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

On a fresh build, VST3 is enabled by default and is built to `build-release/out/OtherworldChoir.vst3`. To also build CLAP, install the dependencies below and configure with `-DOTHERWORLD_BUILD_CLAP=ON`; the CLAP module is `build-release/out/OtherworldChoir.clap`. For core-only builds without the plug-in framework or SDKs, configure a separate build directory with `-DOTHERWORLD_BUILD_PLUGIN=OFF`.

To refresh the screenshots, run the VST3 smoke host in a visible Windows desktop session:

```powershell
Push-Location screenshots
try {
    & ../build-release/Plugin/Release/OtherworldVst3Smoke.exe ../build-release/out/OtherworldChoir.vst3/Contents/x86_64-win/OtherworldChoir.vst3 --screens
} finally {
    Pop-Location
}
```

### Build the Windows installer

Prepare iPlug2 and the VST3 SDK as above. Install **Inno Setup 6.3 or later (6.x)** with `ISCC.exe` in its default location or on `PATH`. For a fresh iPlug2 checkout with placeholder CLAP folders, run:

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

The script builds both Release formats and creates `build-release/installer/OtherworldChoir-<version>-Windows-x64-Setup.exe`. If CMake already has the correct dependency path cached, run `.\Build-Installer.cmd` without arguments. The wizard displays the license and installs a copy alongside the third-party notices. Setup artwork is built from `Docs/SVG/Logo.svg` and the plug-in palette. In the format picker, a filled diamond means selected; use Tab and Space to change selections. Windows High Contrast uses the standard Inno Setup picker.

</details>

<details>
<summary><strong>Libraries and fonts</strong></summary>

| Component | Used for |
| --- | --- |
| [iPlug2](https://github.com/iPlug2/iPlug2) / IGraphics, including [Cockos WDL](https://www.cockos.com/wdl/) | Plug-in framework and editor controls |
| [NanoVG](https://github.com/memononen/nanovg) with OpenGL 2, and [NanoSVG](https://github.com/memononen/nanosvg) | Editor drawing and SVG support via IGraphics |
| [Steinberg VST3 SDK](https://github.com/steinbergmedia/vst3sdk), [CLAP SDK](https://github.com/free-audio/clap), [CLAP helpers](https://github.com/free-audio/clap-helpers) | DAW plug-in formats |
| Win32 and GDI+ | Windows UI integration, screenshot capture, and installer artwork rendering |
| [Inno Setup](https://jrsoftware.org/isinfo.php) | Windows setup wizard and uninstaller |

The editor loads **Segoe UI** (regular and bold), **Corbel Bold**, and **Jost Medium** from installed fonts. Segoe UI falls back to Arial; Corbel and Jost fall back to Segoe UI. Setup artwork uses Corbel. No font files are bundled.

</details>

---

## Credits and AI disclosure

The plug-in internals were vibe-coded with AI assistance. [VVAD (Kozlov Venedikt Vadimovich)](https://v-vad.ru/) designed the interface and UX and hand-made all visual materials. Click the plug-in logo to open the creator info.

## License

The [OtherworldChoir License](LICENSE.txt) allows use and modification, including use in commercial music. You may share original or modified copies free of charge and not for profit. Keep the original author's name and website link visible in the plug-in's creator info and include the license when redistributing. Third-party components retain their own licenses; see [third-party notices](THIRD-PARTY-NOTICES.txt).
