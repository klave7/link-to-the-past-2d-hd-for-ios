# Link to the Past 2D-HD for iOS

**iPhone Duo · iPhone · iPad · Metal via ANGLE (OpenGL ES 3.0) · controller-first**

An unofficial **iOS fork** of the [AYN Thor Android port](https://github.com/klave7/link-to-the-past-2d-hd-for-android) of the community HD-2D remaster of *The Legend of Zelda: A Link to the Past*. The same engine, HD-2D renderer and dual-screen companion UI now run on iOS, laid out for a **dual-screen iPhone Duo held in Open mode, portrait**: the game on the top screen and the companion on the bottom screen. It also runs on regular iPhones and iPads with the same half-and-half layout.

The Android sources are still here, untouched. The iOS app lives in [`ios/`](ios/).

<p align="center">
  <img src="docs/screenshots/ios-duo-controller-map.png" alt="iPhone Duo in open portrait mode: game on top, companion map filling the bottom screen" width="520"/>
</p>
<p align="center"><em>iPhone Duo simulator, open mode, portrait, with a controller connected.</em></p>

> **Status:** built and tested in the **iOS simulator** (iPhone Duo, iPhone 17, iPad Pro 11-inch). The unsigned IPA in the [releases](../../releases) is a device build that has **not yet been run on real hardware**. Real-controller input has not been tested. This repository contains no ROM and no game data.

## What's different in the iOS version

- **Renderer:** the HD-2D OpenGL ES renderer runs on Metal through [ANGLE](https://chromium.googlesource.com/angle/angle). ANGLE caps at ES 3.0, so the visibility pass that used a compute shader was rewritten as a fragment-shader reduction, and shaders use `#version 300 es`.
- **Controller first:** physical controllers (MFi, Xbox, PlayStation, Backbone…) work through SDL's game-controller layer. While one is connected the on-screen pad disappears and the companion fills the whole bottom screen.
- **Touch pad when there is no controller:** D-pad, ABXY, L/R, Select/Start laid out around a companion that keeps its original aspect ratio.
- **Original companion UI:** the Map / Items / Gear screens, Y/X item rings, hearts and counters, dungeon floor maps, pins and zoom are a Swift port of the Android `MinimapView`, drawn from the same pixel art generated out of your ROM.
- **In-app ROM import:** pick your own ROM in the Files app on first launch. The extractor (an embedded Python 3.13) builds `zelda3_assets.dat` on the device; the ROM copy is discarded afterwards.
- **Settings (cog button):** touch pad Auto/On/Off, hide the game's own HUD, scanlines, and a **16:9 widescreen** toggle.
- **App icon:** a gold triforce.

## Screenshots

| Touch pad (no controller) | Settings |
| :---: | :---: |
| <img src="docs/screenshots/ios-duo-touch-pad.png" width="380" alt="Touch pad layout on iPhone Duo"/> | <img src="docs/screenshots/ios-duo-settings.png" width="380" alt="Settings panel"/> |

## Install the unsigned IPA

Download `ZeldaHD2D-unsigned.ipa` from the latest [release](../../releases) and sideload it (AltStore, Sideloadly, TrollStore, or re-sign it with your own certificate in Xcode). Launch the app, choose **Select ROM**, and pick a legally obtained copy of the US ROM (`.sfc`, 1,048,576 bytes).

## Build from source

Requirements: macOS, Xcode 26+, [XcodeGen](https://github.com/yonaskolb/XcodeGen).

1. **ANGLE** (Metal backend): follow the [ANGLE build docs](https://chromium.googlesource.com/angle/angle/+/refs/heads/main/doc/DevSetup.md) with `target_os="ios"`, `target_cpu="arm64"`, `target_environment="device"` (or `"simulator"`), `angle_enable_metal=true`, `angle_enable_gl=false`, `angle_enable_vulkan=false`, `angle_has_astc_encoder=false`, `angle_enable_perfetto=false`, `is_component_build=false`, `use_custom_libcxx=false`, `ios_deployment_target="17.0"`, `treat_warnings_as_errors=false`. Build `libEGL` and `libGLESv2` and copy the two `.framework` bundles into `ios/Frameworks/`.
2. **SDL2:** build the `Static Library-iOS` target of `app/jni/SDL2/Xcode/SDL/SDL.xcodeproj` for `iphoneos` (or `iphonesimulator`) and copy `libSDL2.a` to `ios/Frameworks/SDL/`, with SDL's headers in `ios/Frameworks/SDL/include`.
3. **Python:** download [BeeWare Python-Apple-support](https://github.com/beeware/Python-Apple-support) (3.13, iOS) and place `Python.xcframework` in `ios/Frameworks/`. PyYAML (pure Python) goes in `ios/PythonApp/app_packages/`.
4. Copy the ANGLE headers to `ios/Frameworks/include/`, then:

```bash
cd ios
xcodegen generate
xcodebuild -project ZeldaHD2D.xcodeproj -scheme ZeldaHD2D -sdk iphoneos -configuration Release \
  CODE_SIGNING_ALLOWED=NO build
```

`ios/tools/run-simulator.sh` builds, installs and launches on a simulator.

## Not done yet

- Testing on physical iPhone Duo / iPhone / iPad hardware and with a real controller.
- Landscape, and layouts tuned to regular iPhone and iPad shapes (notch / Dynamic Island safe areas).
- The original's button remapping and save-state slots in settings.

## Credits

All credit for the remaster and the Android / Thor adaptation goes to **OoC** and the upstream projects listed in [CREDITS.md](CREDITS.md). The iOS port builds on [snesrev/zelda3](https://github.com/snesrev/zelda3), [ANGLE](https://chromium.googlesource.com/angle/angle), [SDL2](https://libsdl.org), [BeeWare Python-Apple-support](https://github.com/beeware/Python-Apple-support) and [PyYAML](https://pyyaml.org). *The Legend of Zelda* is a trademark of Nintendo; this is an unofficial fan project.

---

## Original Android port README

**Dual-screen Android handhelds · AYN Thor Pro · Native ARM64 / OpenGL ES 3.2**

An unofficial Android adaptation of the community HD-2D remaster of *The Legend of Zelda: A Link to the Past*, designed specifically for **dual-screen Android gaming handhelds like the AYN Thor**. The goal is to preserve the desktop remaster's dramatic 3D environments and original pixel-art gameplay while taking advantage of a dedicated second screen, rather than merely making the Windows project run on Android. Maintained by **OoC**.

<p align="center">
  <img src="docs/screenshots/thor-overworld-rain.png" alt="HD-2D overworld running on an AYN Thor" width="900"/>
</p>
<p align="center"><em>Actual in-game capture from the physical AYN Thor Pro's upper display.</em></p>

[Dual-screen design](#built-for-dual-screen-android-handhelds) · [Features](#features) · [Screenshots](#screenshots) · [Requirements](#requirements) · [Installation](#installation) · [Build](#build) · [Performance](#performance) · [Credits](#credits)

> **Development status:** The native ARM64 port runs on a physical AYN Thor Pro. Automated game-state and scene comparisons have passed. Full interactive acceptance, long-session thermal behavior, and compatibility with other Android devices are still being tested. This repository provides the Android app and source code, not the original game or extracted game data.

### Built for dual-screen Android handhelds

The AYN Thor Pro is the primary development and validation target. Its physical displays serve distinct roles:

- **Upper screen (1920 × 1080):** full-screen HD-2D gameplay, retaining the desktop renderer's lighting, shadows, camera and visual effects.
- **Lower screen:** a dedicated companion interface with a live map, gear and inventory tabs, and touch controls. The companion UI originates from the upstream dual-screen Android port.

This layout keeps the main play area focused on the game, with the companion interface on a separate display. Both displays and the companion tabs have been exercised on physical Thor hardware. Other dual-screen Android devices are potential targets, not confirmed compatible; display routing, GPU support, input and layouts may differ. Single-screen devices are not the primary design target.

### Features

- **Original HD-2D renderer:** textured 3D terrain, dynamic shadows and lighting, classic pixel-art characters, weather, visual effects, and configurable camera and sharpness.
- **Native ARM64 Android:** an OpenGL ES 3.2 adaptation of the desktop renderer, rather than a streamed or emulated Windows application.
- **Dual-screen AYN Thor layout:** full-screen gameplay on the upper display with a live map, gear, inventory, and touch controls on the lower display, inherited from the community dual-screen port.
- **Performance-oriented rendering:** native compiler optimizations and conservative geometry rejection skip work that cannot affect the image. Full-quality settings and the original effects remain available.
- **Separate game storage:** independent application identity, configuration and saves so the development build can coexist with other ports.
- **Original game required:** the app uses locally supplied, compatible game data; no ROM or original soundtrack is included.

### Screenshots

All screenshots below are actual captures made during physical Thor testing, not mockups.

### Upper display and companion map

| HD-2D gameplay | Live map |
| :---: | :---: |
| <img src="docs/screenshots/thor-hd2d-gameplay.png" width="640" alt="Overworld gameplay with HD-2D lighting"/> | <img src="docs/screenshots/thor-companion-map.png" width="420" alt="Live companion map with player position and status"/> |

### Gear and inventory

| Gear | Items |
| :---: | :---: |
| <img src="docs/screenshots/thor-companion-gear.png" width="500" alt="Companion gear screen"/> | <img src="docs/screenshots/thor-companion-items.png" width="500" alt="Companion items screen"/> |

The lower display tabs were exercised on actual Thor hardware. The companion interface originates in the existing dual-screen Android project.

### Interior scenes

<p align="center">
  <img src="docs/screenshots/thor-castle-scene.png" alt="Castle interior with layered pixel-art characters and 3D scenery" width="900"/>
</p>

### Requirements

- A compatible **ARM64 Android device** supporting OpenGL ES 3.2, floating-point color attachments and float blending. The tested AYN Thor Pro meets these requirements.
- Your own lawfully obtained, compatible original USA SNES ROM (.sfc or .smc). No additional extraction patch or game assets file is necessary.
- The signed ARM64 Android APK from GitHub Releases and a supported controller. The companion interface also supports touch.
- Optional for developers only: Java 21, Python 3.10, Android SDK 35 and Android NDK 27.2.12479018 for source builds (Gradle wrapper 8.9 / Android Gradle Plugin 8.5.2 / Chaquopy 17.2).

Dual-screen Android handhelds are the intended audience. The AYN Thor Pro is the verified hardware target; other devices have not yet been independently validated. No rooting, firmware modification or system performance changes are required.

### Installation

**[Download the signed ARM64 APK from GitHub Releases](https://github.com/ocarina-of-code/link-to-the-past-2d-hd-for-android/releases/latest).** This public preview now includes ROM-only setup and is intended for the AYN Thor Pro and similar ARM64 dual-screen Android handhelds. You do not need a PC, Android Studio, USB debugging, root, or custom firmware to install it.

### 1. Download and install

1. On your handheld, open the release page and download the Android APK (not the source-code ZIP).
2. Open the downloaded APK in your device's file manager. Android may ask you to allow installations from that app; grant permission only if you trust the download and then tap **Install**.
3. Open **Link to the Past 2D-HD** from your app drawer. You can turn the installer permission back off afterwards.

The app is signed with the dedicated OoC Android release certificate. Future releases will use the same application ID and signing identity so you can update without clearing your saves. Back up your saves before updating. SHA-256 checksums are provided alongside releases.

### 2. Select your original ROM once

1. On the welcome screen, tap **Select ROM**.
2. Choose your own compatible, unmodified USA-region SNES game file (.sfc or .smc).
3. Wait for the one-time preparation to finish. The embedded local extractor reads the ROM and generates the data needed by the engine. No separate patch, PC build, or pre-extracted asset download is required. The ROM itself is not retained; temporary working files are cleared when preparation completes.
4. On later launches the game starts directly. If you have an existing compatible game asset file from another installation, the optional **Import existing game assets** route remains available. Fan translations can be selected first, followed by the original USA ROM as prompted.

The APK includes extraction software, not any ROM, pre-extracted game assets or original soundtrack. Preparation works offline using only the local file you select.

### 3. Play

On the tested Thor configuration, the game opens on the upper screen and the companion map, gear, and inventory interface uses the lower screen. Press **START** to open inventory, then **SELECT** to reach the original Save & Quit screen. Press the left stick (L3) for the port settings and save states.

### Installation troubleshooting

| Symptom | What to check |
| --- | --- |
| Android refuses to install the APK | Confirm your device supports ARM64 and the APK came from this repository's Releases page. Allow installation from your file manager if prompted. If an earlier local build has a different signing certificate, back up its saves before removing it. |
| ROM setup stops or requests the USA ROM | Use the supported original, unmodified USA release. Leave enough free device storage for the one-time extraction. No patch is required. |
| Game asset import fails | Check that your file is a compatible game asset container, not a ROM, ZIP, or a differently formatted file. |
| ROM selection fails or asks for an original US ROM | Select your compatible, unmodified USA game file, not a ZIP archive or a ROM hack (unless following the translation setup). |
| The companion screen is absent | The AYN Thor Pro is the tested hardware target; check that both displays are enabled. Other dual-screen device configurations have not yet been validated. |

This preview remains open for compatibility and performance feedback. The public APK is a standalone app, not a copy of the game.

### Build

On a development computer, clone this repository:

```bash
git clone https://github.com/ocarina-of-code/link-to-the-past-2d-hd-for-android.git
cd link-to-the-past-2d-hd-for-android
```

Install Java 21, Python 3.10 and Android Studio or the equivalent command-line SDK. In Android Studio's SDK Manager, install Android SDK Platform 35 and NDK (Side by side) 27.2.12479018. Set the SDK location through Android Studio or your local environment. The Gradle wrapper is included.

The source contains code only, not any original game files. The first build resolves the embedded Chaquopy Python and PyYAML dependencies. ROM data is supplied via the local first-launch file picker; no pre-built game assets or extraction patch is needed.

From the project root:

```powershell
.\gradlew.bat :app:assembleDebug
```

On macOS or Linux use `./gradlew :app:assembleDebug`. The locally built APK is `app/build/outputs/apk/debug/app-debug.apk`.

Once the build succeeds, follow the [installation and first-launch instructions](#installation). Local debug builds have a different signature from official OoC releases; back up your saves before switching. The public APK is built with assembleRelease and signed separately.

Application ID: `com.ooc.zelda3hd2d`. Configuration is stored in the app-specific external files directory. Do not overwrite another port's files or saves.

For developers, an isolated x86_64 emulator variant is available using `-PthorEmulator`. It does not bypass the production GLES 3.2 requirements. ARM64 defaults to the tested native compiler optimization; `-PthorNativeUnoptimized` is a diagnostic comparison option. See [development notes](porting/README.md).

### Performance

OoC worked to improve frame pacing without silently scaling the image or disabling visual effects. These figures are actual **render-capacity** measurements on the physical Thor Pro, from fixed 120-frame benchmark runs. They are not a promise of displayed frame rates across the entire game.

| Benchmark | Initial Android port | Optimized port |
| --- | ---: | ---: |
| Demanding forest, native 1920 × 1080, 100% sharpness | 22 FPS | **44 FPS** |
| Forest at matched 960 × 720 | 29 FPS | **79 FPS** (uncapped render capacity) |
| Forest walking at matched 960 × 720 | 28 FPS | **79 FPS** (uncapped render capacity) |
| Indoor scene, native 1920 × 1080, 100% sharpness | 47 FPS | **50 FPS** |

### Native resolution and optional settings

| AYN Thor Pro forest benchmark (1920 × 1080 output) | Mean frame time | Approx. render capacity |
| --- | ---: | ---: |
| 100% sharpness (default) | 22.77 ms | 44 FPS |
| 75% sharpness | 16.33 ms | 61 FPS |
| 50% sharpness | 12.32 ms | 81 FPS |

The lower-sharpness measurements are single benchmark runs; the 100% figure is from repeated runs. The output resolution remains native, but reduced internal sharpness trades spatial detail for performance. The original **100% sharpness remains the default**. A 60 FPS target requires a frame time of approximately 16.7 ms; the actual presented FPS also depends on synchronization, system overhead and the display.

### Known slowdowns and remaining optimization work

- **Dense outdoor environments:** the demanding forest scene is the most expensive of the native-resolution sustained cases measured so far. The optimized build averages 22.77 ms (about 44 FPS of rendering capacity), nearly twice the initial 22 FPS. Terrain and shadow geometry were significant measured costs; conservative visibility rejection helps without changing the sampled rendered images.
- **Indoor scenes:** a representative native-resolution interior averages 19.93 ms (about 50 FPS). This is a measured scene, not a claim that every interior runs at that rate.
- **Mirror / world transitions:** a representative 960 × 720 test recorded a single frame of approximately 245 ms during a mirror transition, roughly a quarter-second hitch. That is an isolated frame-time spike, not sustained 4 FPS gameplay. The exact cause remains under investigation.
- **Further profiling:** scene-transition work, temporary framebuffer traffic and rendering overhead are potential optimization targets. Longer gameplay sessions, sustained temperatures, real-world frame pacing and additional areas still need validation.

OoC's priority is to improve the native experience without compromising the original visual presentation or silently disabling effects. A locked 60 FPS across the entire game is not yet a verified claim.

### Validation

- 13 gameplay chapter replays, 46,800 simulation frames, matched meaningful serialized game state against the Windows reference (one known unused-padding-only difference).
- 13/13 original software-rendered frame comparisons were pixel-identical.
- 23/23 representative HD-2D scene and effect cases matched expected runtime outcomes with zero GL errors.
- All 36 sampled comparison images were byte-for-byte identical between the latest lossless optimization and the preceding physical Thor build.
- The physical companion display was exercised with map, gear and items tabs.

The Windows and Android HD-2D renders exhibit minor GPU floating-point differences, not universal pixel identity. The test suite does not establish complete gameplay coverage or sustained 60 FPS. See [test details and limitations](porting/THOR_DEVICE_TEST.md).

### Credits

This is a derivative native port, not a new recreation by OoC. The project would not exist without the work of these developers and communities:

| Project | Contribution |
| --- | --- |
| [Nintendo](https://www.nintendo.com/) | The original *The Legend of Zelda: A Link to the Past* game and its intellectual property. |
| [snesrev/zelda3](https://github.com/snesrev/zelda3) | Native reverse-engineered Zelda3 engine and asset-extraction foundation. |
| [Waterdish/zelda3-android](https://github.com/Waterdish/zelda3-android) | Native Android port and SDL integration. |
| [samyost1/zelda3-android](https://github.com/samyost1/zelda3-android/tree/4c9aeb8d5568af134230662bd9c05912e151967a) | Android dual-screen foundation, companion UI, ROM setup and platform integration. |
| [promptnpray/zelda-a-link-to-the-past-3d-remaster](https://github.com/promptnpray/zelda-a-link-to-the-past-3d-remaster/tree/f568ee6e2657519d42d7e8d40b223e7bf1d5f34d) | The actual HD-2D remaster renderer, corresponding engine changes, 3D presentation and visual effects. |
| [SDL](https://www.libsdl.org/), [SDL_mixer](https://github.com/libsdl-org/SDL_mixer), and [Opus](https://opus-codec.org/) | Cross-platform runtime and audio dependencies. |
| [Chaquopy](https://chaquo.com/chaquopy/), [CPython](https://python.org/), and [PyYAML](https://github.com/yaml/pyyaml) / [LibYAML](https://github.com/yaml/libyaml) | Embedded offline runtime for the adapted upstream ROM extraction tools. |

OoC's work is Android ARM64 integration, compatibility adaptations between the existing projects, GLES 3.2 graphics equivalents, handheld performance optimization and validation. Thanks to all original contributors. [Complete credits and license notices](CREDITS.md) include pinned upstream references and the other community projects that inspired the documentation.

### License and disclaimer

The inherited MIT notices for the engine and HD-2D renderer are preserved, as are the licenses of SDL, SDL_mixer, Opus and other included dependencies. Original credits and license notices remain with their respective components.

This is an unofficial fan-developed project, not affiliated with or endorsed by Nintendo or AYN. The project does not distribute ROMs, extracted game data, original soundtracks, or game-save fixtures. Software licenses do not grant rights to original game content, art or music. All trademarks and underlying game intellectual property belong to their respective owners.
