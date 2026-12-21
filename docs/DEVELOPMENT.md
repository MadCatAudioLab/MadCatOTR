# MadCatOTR development

🌐 **English** | [Português](DESENVOLVIMENTO.md)

A guide to changing the app with confidence. If you are about to change something, start with the "Where to change" table.

## How the app works

MadCatOTR **does not process audio**. It builds Equalizer APO's configuration text and writes it to
`<APO config folder>\MadCatOTR.txt`. APO's `config.txt` gets one line, `Include: MadCatOTR.txt`
(with a backup of the original). APO notices the file changed and reloads it by itself, so every edit is heard immediately.

```
 UI (JUCE)  ──>  Preset (bands, preamp, GraphicEQ, IRs)  ──>  APO text  ──>  MadCatOTR.txt  ──>  Equalizer APO
     ▲                          │
     └──── graph: same filter formulas as APO (EqCore)
```

## Layout

| Folder / file | What it is |
|---|---|
| `Source/EqCore.*` | EQ core in plain C++ (no JUCE): filter types, formulas identical to APO's, reading and writing the APO/AutoEQ/Wavelet formats. |
| `Source/Squig.*` | Auto EQ, smoothing and normalization engine (line-by-line port of the squig.link code used in MadCatEQ). Plain C++. |
| `Source/EasyFit.*` | EasyEQ calculation per region, plain C++: ranges and crossfades, each region's goal and a fit with no band limit (repeats on what is left). |
| `Source/FrCurve.*` | Reading FR files (txt/csv), L/R averaging. |
| `Source/Targets.*` | Target list (from `Resources/targets.json`), brands, ready-made presets and the EasyEQ table. Also the hidden presets (`hidden()`): the `tjm` group of `targets.json` and the IEM FRs in `Resources/iems.bin` (MadCatEQ's `crv` block, copied as is). |
| `Source/PawEgg.*` | The paw next to the title (MadCatEQ's easter egg): lives, sounds (`Resources/paw/*.mp3`; JUCE on Windows, `MediaPlayer` on Android), dark screen and the unlock (`state.mad`), which shows the IEMs/HuiHiFi subtabs. Hidden presets are only calculated when tapped (`PresetCalculator::computeOne`). |
| `Source/AutoEqService.*` | Connects the engine to the UI: background calculation of target presets, manual Auto EQ, EasyEQ. |
| `Source/ApoBridge.*` | Everything that touches Equalizer APO: finding the folder, writing, Include, backup, disabling other lines, uninstall. Builds the file: only the EQ, in `Stage: post-mix` (outputs). The microphone no longer goes through APO. |
| `Source/MicInfo.h`, `Source/ApoElevate_win.cpp` | Windows microphones read from the registry: name, sample rate and whether APO is on them. |
| `Source/ApoElevate_win.cpp` | Asks for UAC once to unlock the APO folder (only if the installer did not already). |
| `Source/IrStore.*` | IRs: stores the `.wav` files, converts them to the device sample rate and builds the `Convolution:` lines. |
| `Source/RoomSim.*` | Speaker simulation (Room tab): loads the embedded rooms, mixes direct sound and room, level match, anti-clipping headroom, writes 4 mono `.wav` and the `Copy`/`Convolution` lines. |
| `Source/OutputBinds.*` | Per-output profile: current output, per-device APO text (`If: tolower(deviceGuid) == …`) and the curves for `EqService`. The screen logic is at the end of `MainComponent.cpp`. `state.outKey` = the output the screen was set for. Testing on Linux: `MADCATOTR_SIM_OUT=file` with key, name, speaker (0/1) and APO (0/1), one per line. |
| `Source/Updater.*` | Update check via GitHub Releases (downloads and runs the setup). |
| `Source/PhoneImage.*` | Headphone image (analysis, crop dialog, JPEG in base64). |
| `Source/PresetStore.*` | State saved in `%APPDATA%\MadCatOTR\state.json` (presets, FR, options, language). |
| `Source/MainComponent.*` | Main window: preset list, tabs, buttons, import/export. |
| `Source/EqGraph.*`, `BandList.*`, `Panels.*` | Graph, band table, Auto EQ / EasyEQ / IR tabs. |
| `Source/I18n.*` | Languages: Portuguese in the code, a dictionary for English. The language follows Windows and can be switched from the gear menu. |
| `Source/Theme.*` | Colors (light/dark), fonts, icons and control drawing. |
| `Resources/` | Cat (background), icon, targets, rooms (`Resources/rooms`, made by `tools/prepare_rooms.py`). Files here are embedded in the `.exe` via `juce_add_binary_data` in `CMakeLists.txt`. |
| `Tests/` | Core tests and checks against APO and against MadCatEQ. |
| `installer/MadCatOTR.iss` | Installer (Inno Setup). |
| `.github/workflows/build.yml` | Automatic Windows build, installer, `.zip` and Release. |

## Where to change

| I want to… | File |
|---|---|
| Add/update targets | `Resources/targets.json` (list of `{g: brand, n: name, v: 480 dB values}` on the `Squig::fValues()` grid). |
| Change brands, order or ready-made presets | `Source/Targets.cpp` (`brands()`, RAW presets). |
| Change default Auto EQ constraints | `Source/AutoEqService.cpp` (`presetsDefault`, `squigDefault`, `autoEqDefault`). |
| Change EasyEQ | Styles and targets: `Source/Targets.cpp` (`easyEq()`). Ranges and crossfades: `Source/EasyFit.*` (`edges`, `weight`). When the calculation changes, bump `ez1` in `EasyCalculator::makeSignature` to rebuild the cache. Each band it creates carries its region (`eq::Band::easy`). |
| Change colors or fonts | `Source/Theme.cpp` (`Palette::light/dark`). |
| Change UI text / translations | Texts are written in Portuguese in the code, always inside `u8 ("...")`. English lives in the dictionary in `Source/I18n.cpp` (Portuguese → English). New text: write it with `u8 ("...")` and add the line to the dictionary. Without `u8` the text is not translated and, if it has accents, JUCE asserts in Debug. |
| A new filter type | `EqCore.h` (`Type` enum), `EqCore.cpp` (`coefsFor`, names, read/write) and a test in `Tests/EqTests.cpp` + `Tests/check_apo.py`. |
| Something new in the text sent to APO | `MainComponent::applyToApo` builds the order: Preamp (EQ preamp minus the room headroom), IRs, filters, room. |
| Rooms (add or redo) | `tools/prepare_rooms.py` (needs `numpy` and `h5py` and a clone of RealRoomBRIRs), the list in `Source/RoomSim.cpp` (`list()`) and the files in `CMakeLists.txt` (`juce_add_binary_data`). |

## Android (same code, other audio bridge)

The Android app is the same JUCE app: same `Source/` files, same screen (below 760 px wide it switches to a
one-column phone layout, `MainComponent::layoutCompact`). Only the audio bridge changes:

```
 UI (JUCE) ──> Preset ──> AndroidEq (samples the curve in 96 bands) ──JNI──> android/java/MadCatEq ──> EqService
                                                                         DynamicsProcessing on each player session
                                                                         (and on session 0 in "global mode")
```

- `Source/AndroidEq.*`: curve → bands + JNI calls. `android/java/…`: foreground service, boot receiver.
- `Source/FilePick.*`: Android file pickers return `content://` addresses; this turns them into files so the rest of the code is the same.
- The IR tab is hidden on Android (`kMobile` in `MainComponent.cpp`). **Room on Android:** `android/java/RoomCapture` captures other apps (AudioPlaybackCapture, consent in `CaptureConsentActivity`), calls `Source/RoomEngine` (same EQ biquads and room IRs as on Windows, via `room::buildIr`) through JNI and plays the result; `EqService` mutes the original player sessions. Test the engine on a PC with `MadCatOTR --room-selftest`.
- **Build:** JUCE's CMake does not do Android, so CI runs `tools/make_jucer.py` (builds `android/MadCatOTR.jucer` from `CMakeLists.txt`: sources and resources; the version comes from `android/VERSION`), `Projucer --resave` and Gradle. Nothing to keep in sync by hand.
- **See the phone layout on the PC:** `cmake -B build-mobile -DMADCAT_PREVIEW_MOBILE=ON` (Linux or Windows).
- **Signing:** the APK is signed with the project key from the GitHub secrets `ANDROID_KEYSTORE_B64` and `ANDROID_KEYSTORE_PASS` (alias `madcatotr`). Keep that key: without it Android won't update the app in place. Without the secrets, CI makes an `-android-teste.apk` that does not go into the Release.

## Build

**Windows** (the app's target): Visual Studio 2022 with *Desktop development with C++* and CMake 3.22+.

```bat
build.bat
```

or by hand:

```bat
cmake -B build -A x64
cmake --build build --config Release
build\Release\eq_tests.exe
```

The `.exe` ends up in `build\MadCatOTR_artefacts\Release\MadCatOTR.exe`. The first time, CMake downloads JUCE 9.0.7 by itself
(or use a local copy with `-DMADCAT_JUCE_DIR=C:/path/JUCE`). The Visual C++ runtime is linked in: the `.exe` runs on its own.

**Linux** (handy for UI work): the app builds and runs; without APO it writes to a simulation folder
(`~/MadCatOTR-APO-sim`, or the folder in the `MADCATOTR_APO_DIR` variable). Ubuntu dependencies:
`libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev libfreetype-dev libfontconfig1-dev libasound2-dev libgl1-mesa-dev`.

## Tests

- `eq_tests`: filter formulas, reading the APO/AutoEQ/Wavelet formats, text round trip.
- `eq_tests --dump | python3 Tests/check_apo.py`: compares the app's curve with an independent reimplementation of APO (difference must be < 1e-6 dB).
- `Tests/squig_compare.js` + `Tests/SquigCli.cpp` + `Tests/squig_diff.py`: compare the C++ Auto EQ with MadCatEQ's JavaScript
  (`node Tests/squig_compare.js MadCatEQ.html Resources/targets.json out/`, then run `SquigCli` on each case and `squig_diff.py`). Use them when you change `Squig.cpp`.

The first two run on GitHub on every push.

## Releasing a version

Windows and Android have separate versions, tags and Releases. Releasing one does not touch the other.

| | Version in | Release / tag | Files |
|---|---|---|---|
| Windows | `project(MadCatOTR VERSION x.y.z)` in `CMakeLists.txt` | `vx.y.z-win` | `MadCatOTR-x.y.z-setup.exe`, `MadCatOTR-x.y.z-portatil.zip` |
| Android | `android/VERSION` | `vx.y.z-android` | `MadCatOTR-x.y.z-android.apk` |

1. Change the version of the platform you are releasing.
2. Commit and push to `main`.
3. If that version's Release does not exist yet, GitHub Actions publishes it and creates the tag (pre-release during the test phase; remove `--prerelease` in `build.yml` when it ends).

CI only builds the platform whose files changed: `android/`, `tools/make_jucer.py` → Android only; `installer/`, `build.bat`, `Source/*_win.cpp`, the version line in `CMakeLists.txt` → Windows only; the rest of `Source/`, `Resources/` and `CMakeLists.txt` → both (but only the platform whose version changed is published).

Each app looks for updates only in Releases that carry its own file (`-setup.exe` on Windows, `.apk` on Android). On publishing, older Releases **of the same platform** are deleted.

Without a tag, every push also produces the files: they are in the run, *Actions* tab, under *Artifacts*.

## Cautions

- **Never** write APO's `config.txt` directly: use `ApoBridge`, which makes a backup, keeps the file's encoding and writes atomically.
- The graph can only be trusted while `EqCore` matches APO. Any change there must pass `check_apo.py`.
- The sample rate chosen in the app must be the device's rate in Windows: APO calculates the filters at that rate and IRs are converted to it.

## Next phases (from the plan)

- Phase 2: done in 0.2.0 (Room tab).
- Android: `EqCore` and `Squig` are plain C++ and can be reused in the Android app's DSP.
