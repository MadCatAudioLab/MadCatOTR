<p align="center"><img src="Resources/icon.png" width="96" alt="MadCatOTR"></p>

# MadCatOTR

🌐 **English** | [Português](README.pt-BR.md)

**OTR = On the Roof.** A native equalizer for Windows that uses [Equalizer APO](https://sourceforge.net/projects/equalizerapo/) to process system-wide audio, with the Auto EQ, the targets and the look of [MadCatEQ](https://github.com/MadCatAudioLab/MadCatEQ).

> ⚠️ **Initial test version (0.1.0).** It works, but it may still have bugs and change a lot. If something goes wrong, open an [issue](../../issues) describing what you did (a screenshot helps a lot).

## Install

1. Install **Equalizer APO** and, in the *Configurator* that opens at the end, tick your headphones or audio output. Restart the PC.
2. Download **`MadCatOTR-…-setup.exe`** from the [Releases](../../releases) page and run it.
3. Open MadCatOTR and click **Activate in Equalizer APO**. That's it: every change in the app is heard right away.

The installer warns you if Equalizer APO is missing and already unlocks the APO folder so the app can write to it without asking for administrator rights. Prefer not to install? Download the portable `.zip` from the same page, extract it and open `MadCatOTR.exe`.

To uninstall, use Windows *Add or remove programs*: the app removes itself from APO's `config.txt` and the lines it had disabled are active again.

## Features

- **Parametric EQ (PEQ)** with up to 31 bands: PK, shelves (LSC/HSC and LS/HS), LP/HP, notch, all-pass and band-pass. Interactive graph (drag, mouse wheel = Q, double-click, right-click).
- **Same curve as APO:** the graph uses exactly the same filter formulas as Equalizer APO (checked point by point against APO's code; difference < 0.000001 dB).
- **Wavelet (GraphicEQ) and PEQ files** from AutoEQ, Squiglink and APO: import and export.
- **Headphone FR + targets:** load your measurement (one or several files, L/R are averaged) and see the headphone, the target and the result with EQ.
- **MadCatEQ's Auto EQ:** presets for each brand's targets calculated automatically for your headphone, manual Auto EQ with constraints and normalization, and EasyEQ by region (subs, bass, mids, vocals). The engine is MadCatEQ's, ported to C++, and gives identical results.
- **IR (convolution):** load `.wav` impulse responses; the app converts them to your device's sample rate and sends them to APO.
- Saved presets, automatic preamp against clipping, light and dark themes, English and Portuguese (follows Windows; switch it in the gear menu).

## For developers

Everything you need to change, build and release is in **[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)**. In short:

- **Build on Windows:** Visual Studio 2022 (with *Desktop development with C++*) + CMake, then run `build.bat`.
- **Every push** to GitHub builds the app on Windows, runs the tests and produces the installer and the `.zip` (*Actions* tab).
- **Release a version:** change the version in `CMakeLists.txt`, create the `vX.Y.Z` tag and push it. The Release is published automatically with the files.

## Credits and licenses

- Built with [JUCE](https://juce.com) (AGPLv3 or commercial license, including the free *Starter* tier).
- Auto EQ and smoothing engine from [squig.link / graphtool](https://github.com/squiglink) (BSD Zero Clause), via MadCatEQ.
- Audio processing by [Equalizer APO](https://sourceforge.net/projects/equalizerapo/) (GPL), installed separately.
