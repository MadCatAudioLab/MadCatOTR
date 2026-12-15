<p align="center"><img src="Resources/icon.png" width="96" alt="MadCatOTR"></p>

# MadCatOTR

🌐 **English** | [Português](README.pt-BR.md)

**OTR = On the Roof.** A native equalizer for **Windows** (system-wide audio through [Equalizer APO](https://sourceforge.net/projects/equalizerapo/)) and **Android** (all apps, through Android's own equalizer), with the Auto EQ, the targets and the look of [MadCatEQ](https://github.com/MadCatAudioLab/MadCatEQ).

> ⚠️ **Initial test version.** It works, but it may still have bugs and change a lot. If something goes wrong, open an [issue](../../issues) describing what you did (a screenshot helps a lot).

## Install

1. Download **`MadCatOTR-…-setup.exe`** from the [Releases](../../releases) page and run it. It is the only thing you need to install.
2. If Equalizer APO is not on your PC yet, the installer installs it too. A small window from it (*Device Selector*) appears: tick your headphones or audio output and click OK.
3. At the end, restart Windows (only needed the first time, when Equalizer APO was installed).
4. Open MadCatOTR and click **Activate in Equalizer APO**. That's it: every change in the app is heard right away.

The installer also unlocks the APO folder so the app never asks for administrator rights. If Equalizer APO was already installed, steps 2 and 3 are skipped. Prefer not to install? The portable `.zip` on the same page works when Equalizer APO is already installed.

To uninstall, use Windows *Add or remove programs*: the app removes itself from APO's `config.txt` and the lines it had disabled are active again. Equalizer APO stays installed (it has its own uninstaller).

## Install on Android

1. On the phone (Android 10 or newer), download **`MadCatOTR-…-android.apk`** from the [Releases](../../releases) page and open it. If asked, allow your browser to install apps.
2. Open MadCatOTR. The EQ is on: it goes into every player that announces itself to Android (Spotify, YouTube Music, Poweramp, Deezer…) and keeps working with the app closed (notification "EQ on"). If an app doesn't get the EQ, tap the **Global EQ** button and turn on **global mode**.
3. Use one equalizer at a time: turn off Wavelet and other EQs so they don't add up.

**Rooms on Android:** not available. On Android the app is the global EQ only; rooms and IRs are Windows only.

The IR tab is Windows only. Everything else (presets, FR, targets, Auto EQ, EasyEQ, import/export) is the same as on Windows.

## Features

- **Parametric EQ (PEQ)** with up to 31 bands: PK, shelves (LSC/HSC and LS/HS), LP/HP, notch, all-pass and band-pass. Interactive graph (drag, mouse wheel = Q, double-click, right-click).
- **Same curve as APO:** the graph uses exactly the same filter formulas as Equalizer APO (checked point by point against APO's code; difference < 0.000001 dB).
- **Wavelet (GraphicEQ) and PEQ files** from AutoEQ, Squiglink and APO: import and export.
- **Headphone FR + targets:** load your measurement (one or several files, L/R are averaged) and see the headphone, the target and the result with EQ.
- **MadCatEQ's Auto EQ:** presets for each brand's targets calculated automatically for your headphone, manual Auto EQ with constraints and normalization, with MadCatEQ's engine ported to C++, which gives identical results.
- **EasyEQ by region** (subs, bass, mids, vocals): styles are calculated when you load the FR; one tap turns a region on, another turns it off, and regions add up, using as many bands as needed. With **Add**, EasyEQ corrects on top of the preset or bands already on screen.
- **Microphone (Windows only):** voice noise suppression (RNNoise) and microphone volume. MadCatOTR opens your microphone, cleans the voice and sends it to a virtual audio cable ([VB-Cable](https://vb-audio.com/Cable/), free); in your calls and games you pick the cable's other end ("CABLE Output") as the microphone. Removes fans, keyboard and background noise. It runs on the CPU only (no special graphics card), adds about 30-50 ms of delay to your voice, and MadCatOTR has to stay open (it can be minimized). It does not use Equalizer APO.
- **IR (convolution):** load `.wav` impulse responses; the app converts them to your device's sample rate and sends them to APO.
- **Speaker simulation (Room tab):** hear your headphones as two speakers in a real room (small, medium or large), with a room amount control and a level-matched A/B (space key). The app lowers the preamp just enough so it does not clip, in both A and B, and APO crossfades every change, so there are no clicks.
- **Full headphone export/import** (`.madcatotr`: FR, image, target, calculated presets, Customs and EQ), **result curve CSV** (FR + EQ), headphone image, update check (every 7 days or manual) and reset, like MadCatEQ. The only difference: everything is saved in the app, not in a DAC.
- Saved presets, automatic preamp against clipping, light and dark themes, English and Portuguese (follows Windows; switch it in the gear menu).

## For developers

Everything you need to change, build and release is in **[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)**. In short:

- **Build on Windows:** Visual Studio 2022 (with *Desktop development with C++*) + CMake, then run `build.bat`.
- **One code base for both:** Windows and Android use the same C++/JUCE code (EQ, Auto EQ, screen); only the audio bridge changes (`ApoBridge` on Windows, `AndroidEq` + `android/java` on Android).
- **Every push** to GitHub builds both apps, runs the tests and produces the installer, the `.zip` and the APK (*Actions* tab).
- **Release a version:** Windows and Android are released separately. Windows: change the version in `CMakeLists.txt`; Android: change `android/VERSION`. Push to `main` and only that platform's Release is published (`v<version>-win` or `v<version>-android`).

## Credits and licenses

- Built with [JUCE](https://juce.com) (AGPLv3 or commercial license, including the free *Starter* tier).
- Auto EQ and smoothing engine from [squig.link / graphtool](https://github.com/squiglink) (BSD Zero Clause), via MadCatEQ.
- Rooms from [RealRoomBRIRs](https://github.com/IoSR-Surrey/RealRoomBRIRs), Institute of Sound Recording, University of Surrey (MIT). Timbre-compensated by `tools/prepare_rooms.py`.
- Microphone noise suppression: Xiph's [RNNoise](https://github.com/xiph/rnnoise) (BSD), with its model, built into MadCatOTR. The sources are taken from the `external/rnnoise` folder of [noise-suppression-for-voice](https://github.com/werman/noise-suppression-for-voice) (tag v1.22, fixed commit); its license goes in `licenses\`.
- Audio processing by [Equalizer APO](https://sourceforge.net/projects/equalizerapo/) by Jonas Thedering (GPL v2). The installer includes the official, unmodified Equalizer APO 1.4.2 installer; its license is installed in `licenses\` and its source code is on [SourceForge](https://sourceforge.net/projects/equalizerapo/files/).
