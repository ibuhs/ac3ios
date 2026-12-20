# AssassinsCreed3iOS

**Assassin's Creed III for Xbox 360, statically recompiled to native ARM64 for iOS with direct Metal rendering.**

ReXGlue translates the campaign executable. The app reads levels, movies and sound from the player's own disc image. This repository contains the build scripts, host code and patches. Keep the image, generated sources, compiled app, signing material and shader recordings private.

The game is also in [Xenith](https://github.com/ibuhs/Xenith), one app for all of these ports.

## Contents

[Status](#status) · [How it works](#how-it-works) · [What you need](#what-you-need) · [Build](#build) · [Install and run](#install-and-run) · [Controls](#controls-hud-and-settings) · [Performance](#performance) · [Technical notes](#technical-notes) · [Repository layout](#repository-layout) · [License](#license)

## Status

| Area | Observed behavior |
| --- | --- |
| macOS | Title, menus, a new game, the opening movies and the jungle at the temple entrance. The save loaded after a restart. The renderer paused and resumed |
| iPhone Duo | Title, menus, a new game and the three minutes of opening movies at 60 FPS. Twice returned from Settings to 60 FPS. Build 1 crashed as the movies handed over to play (see Known issues); build 2 played 8.6 minutes past that point without a crash, at 52.7 FPS on average on a hot phone |
| Xenith on macOS | Started twice in one process with GTA V in between. Each start returned to the library |
| Disc | Both discs' launcher hashes and the campaign executable's hash verified |

### Known issues

The app plays the single-player campaign, which is entirely on Disc 1. `default.xex` is only a disc launcher, and the app starts the campaign executable `scimitar_final.xex` directly. Multiplayer (`ac3mp_e_360_f.xex`, with its data on Disc 2) and the Uplay browser are separate title executables at the same image base and are not translated. Choosing them from the main menu is unsupported.

On the Duo, build 1 crashed as the opening movies handed over to play: two job threads switched the state of the same object at once, and one of them then called through a state number past the end of the game's table. Build 2 lets only one thread switch an object at a time (see [Switching states](#switching-states)). On the Mac the two threads never met in that place, so the fix is shown there only to leave normal play unchanged. On the Duo, build 2 then played 8.6 minutes of the opening past that hand-over without a crash. Its log has no `State switch:` line, so the threads did not meet there in that session either: the fix is not yet proven against the crash it is for.

The campaign has been played up to the jungle outside the temple on the Mac and through the first 8.6 minutes after the opening movies on the Duo. Later sequences have not been reached.

## How it works

```mermaid
flowchart LR
  ISO[Disc 1 image] --> V[Verify and stage]
  V --> X[scimitar_final.xex]
  X --> R[ReXGlue] --> C[C++] --> A[ARM64 app]
  ISO --> A
  A --> M[XeniOS Metal renderer]
```

| Component | Role |
| --- | --- |
| CPU | ReXGlue 0.13.1 translates PowerPC functions ahead of time |
| GPU | The Metal driver translates Xbox 360 shaders and records pipelines |
| System | The patched runtime handles guest memory, files and input. RemoteIO plays sound on iOS |

## What you need

Use an Apple Silicon Mac with Xcode, the iPhoneOS SDK, CMake 3.25 or later, Ninja, Python 3, the ReXGlue 0.13.1 ARM64 SDK, MoltenVK and a Release Ninja build of XeniOS. The Metal driver requires iOS 26 or later. Use your own development signing identity and provisioning profile.

### Verified disc revision

| Title ID | Media ID | Version | Disc |
| --- | --- | --- | --- |
| 555308AE | 45F25A2A | 0.0.0.18 | 1 of 2 (single player) |
| 555308AE | 155C3F86 | 0.0.0.18 | 2 of 2 (multiplayer, not needed) |

[disc-manifest.json](disc-manifest.json) pins the executable hashes.

## Build

Run from the project root. Use a private working directory under `local/`.

### 1. Translate the game code

```sh
rexglue_sdk='/path/to/extracted/rexglue-sdk'
iso="/path/to/Assassin's Creed III.iso"
python3 stage.py "$iso"
(cd local && "$rexglue_sdk/bin/rexglue" codegen ac3_manifest.toml)
```

`stage.py` verifies Disc 1 and extracts `default.xex` and `scimitar_final.xex`. Codegen translates `scimitar_final.xex`: 121,990 functions.

### 2. Build the iOS runtime

The released ReXGlue 0.13.1 libraries target macOS, so the runtime is built from source with the [runtime patches](runtime-patches) applied. Set `moltenvk_ios` to the full path of `static/MoltenVK.xcframework/ios-arm64/libMoltenVK.a` in the MoltenVK package.

```sh
git clone --branch v0.13.1 --recurse-submodules \
  https://github.com/rexglue/rexglue-sdk.git local/rexglue-source
for patch in runtime-patches/*.patch; do
  git -C local/rexglue-source apply "$PWD/$patch" || exit 1
done
moltenvk_ios='/path/to/ios-arm64/libMoltenVK.a'
ios_sdk=$(xcrun --sdk iphoneos --show-sdk-path)
cmake -S local/rexglue-source -B local/rexglue-source/out/build/ios-arm64 -G Ninja \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
  -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_MACOSX_BUNDLE=OFF \
  -DCMAKE_BUILD_TYPE=Release -DREXGLUE_BUILD_TESTS=OFF -DREXGLUE_ENABLE_TRACY=OFF \
  -DIconv_IS_BUILT_IN=OFF -DIconv_LIBRARY="$ios_sdk/usr/lib/libiconv.tbd" \
  -DREXGLUE_IOS_MOLTENVK_LIBRARY="$moltenvk_ios"
cmake --build local/rexglue-source/out/build/ios-arm64 --parallel 8 --target \
  rexapp rexxam rexxbdm rexfilesystem rexapu rexhid rexui rexgpu-xenos-vulkan \
  rexapu-sdl3 rexhid-sdl3 rexui-sdl3
```

The app expects the finished `.dylib` files in `local/rexglue-source/out/ios-arm64`.

### 3. Build the Metal driver

Build XeniOS for iOS first. The driver applies the [renderer patches](metal-driver/patches) to local copies of the affected source files. When Xcode has replaced the SDK version the XeniOS build was configured with, the scripts use the installed SDK.

```sh
XENIOS_SOURCE='/path/to/XeniOS' \
XENIOS_BUILD='/path/to/XeniOS/ios-release-build' \
REXGLUE_SDK="$rexglue_sdk" \
  metal-driver/build-ios.sh
```

The result is `local/xenios-gpu/ios/librexgpu-xenos-metal.dylib`.

### 4. Build the app

```sh
cmake -S ios-app -B local/build-ios -G Ninja \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
  -DCMAKE_BUILD_TYPE=Release -DREXGLUE_RECOMP_OPTIMIZATION=O1 \
  -DREXGLUE_SDK="$rexglue_sdk" -DREXGLUE_IOS_SOURCE="$PWD/local/rexglue-source" \
  -DAC3_METAL_DRIVER="$PWD/local/xenios-gpu/ios/librexgpu-xenos-metal.dylib"
cmake --build local/build-ios --parallel 8
```

Place your own recorded `555308AE.xsh` and `555308AE.metal.xpso` in `local/shader-store/` before configuring to bundle them. Without recordings the app builds each pipeline on first use. See [Shader compilation](#shader-compilation).

### Windowed macOS build for testing

Build XeniOS for macOS with Ninja and LTO disabled. Set `XENIOS_SOURCE` and `XENIOS_BUILD` to the source and Mac build directories, respectively.

```sh
REXGLUE_SDK="$rexglue_sdk" sh metal-driver/build-mac.sh
cmake -S local -B local/build-mac -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DREXGLUE_RECOMP_OPTIMIZATION=O1 \
  -Drexglue_DIR="$rexglue_sdk/lib/cmake/rexglue"
cmake --build local/build-mac --parallel 8
cp local/xenios-gpu/librexgpu-xenos-metal.dylib local/build-mac/
local/build-mac/ac3 --app.root="$PWD/local/mac-run" --title.game_root="$iso" \
  --gpu.driver=metal --apu.mute=true --ui.fullscreen=false --hid.shared_pads=true --kernel.headless=true
```

The Mac host adds `--title.entry=scimitar_final.xex` itself. `AC3_INPUT=<file>` attaches a scripted gamepad that plays the commands written to that file ([input_script.cpp](mac-app/input_script.cpp)).

## Install and run

Sign the libraries in `local/build-ios/ac3.app/Frameworks` first. Embed a development profile for `org.ac3recomp.ios` and sign the app with matching entitlements. Install the signed app on the provisioned device. Use Finder file sharing to put Disc 1 in the app's Documents folder as `Assassin's Creed III.iso`. Preserve the apostrophe and spaces. Disc 2 is not needed.

## Controls, HUD and settings

Use a gamepad or the touch controls. Press Start at the title, then choose Single Player and a save slot. Cutscenes at the start are movies that play to their end. The overlay includes a movable control layout, Fit and Fill modes, frame rate, memory and thermal status.

In Settings, **Background shader compilation** takes effect after fully closing and reopening the game. It defaults to off. Turning it on can reduce pauses when new effects appear, but some draws still have to wait and effects can briefly look wrong. Both modes prebuild recorded pipelines at launch.

## Performance

On the iPhone Duo, build 1, the first launch with the disc built the 625 bundled pipelines in 7.8 seconds. The title, menus and the three minutes of opening movies ran at 59.7 to 60.1 FPS in every window of 300 frames outside two trips to Settings, with the longest frame at 37 ms or less and the GPU 3–4% busy, at heat 0 rising to 2. After 1.9 s and 2.0 s in Settings the renderer resumed, and the next full windows measured 56.4 and 60.0 FPS. Gameplay was not reached on the phone in that build.

Build 2, on 2026-12-19, ran one session of 12.5 minutes on the Duo, which was already at heat 2 when the game started and stayed there. The second launch built the stored pipelines in 111 ms. The opening movies ran at 59.4 to 60.0 FPS. The 8.6 minutes of play after them, 91 windows of 300 frames, averaged 52.7 FPS (37.6 to 60.1; 54.1 in the 52 windows without a new shader). The GPU was 9–93% busy. The bundled store covers only the opening, so 317 new shaders were built during play, and the longest frame took 1.06 s. The fast cores were held at 1.44 GHz, and renderer memory peaked at 1,330 MB with 2,052 MB left. There was no crash and no `State switch:` line.

On an Apple Silicon Mac, muted, the game presents at 60 frames per second. In the jungle at the temple entrance, eight minutes after loading a save (about four of them in scripted play, the rest standing while another build ran), 90 of 96 windows of 300 frames measured 59.9 to 60.1 FPS. The lowest measured 58.8 FPS, the longest frame took 47 ms and the GPU was 22–44% busy at heat 0 and 1. The title, menus and opening movies held 59.8 to 60.0 FPS.

## Technical notes

The [manifest](ac3_manifest.toml) selects `scimitar_final.xex`, maps the register save and restore routines (`setjmp` at `0x83BCA100`, `longjmp` at `0x83BC9CC0`) and translates `vexptefp` exactly. [game_fixes.cpp](game_fixes.cpp) holds the one hook into the game's code.

### Starting the campaign

`default.xex` on both discs is a 262 KB launcher (`x360disclauncher_final`) that replaces itself with the campaign or with multiplayer through `XamLoaderLaunchTitle`. The runtime only records such a request, so both hosts pass `--title.entry=scimitar_final.xex` and start the campaign directly.

### Switching states

`sub_8245BE08` switches one of the engine's state machines: it calls the leave function of the object's current state (offset 96) and the enter function of the state asked for (offset 132, where 9 means none) from two tables. Job threads ask for a state and switch without a lock, and an enter function can switch the same object again. On the Duo two job threads switched the same object in the same moment: one stored the "none" value as the current state, and both then called address `0x591567F2`, read past the end of the leave table. The hook takes a lock per object, which the same thread may take again inside its own callbacks, gives up waiting after 100 ms rather than hang, logs a `State switch:` line whenever another thread had to wait, and logs and skips a state out of range instead of calling through it.

### Visibility queries

[Renderer options](renderer_options.h) select strict occlusion queries. With the fast mode the iOS renderer uses by default, the engine culled by guessed counts: at the temple entrance, whole frames lost the rock and ground and showed the sky through them. In 35 captures of the same view with the camera still, scaled to 256 × 144 grayscale, the number of pixels changing by more than 30 gray levels between frames reached 27,827 of 36,864 with fast queries (median 305) and at most 982 with strict queries (median 221 to 232; leaves move in the wind). The earlier Assassin's Creed games needed the same setting.

### Shader compilation

The app merges bundled recordings into its cache and displays **Preparing shaders** while Metal builds stored pipelines. A previously unseen shader can pause the game on first use. On macOS the store is under `~/Library/Caches/rexgpu-xenos-metal/shaders/shareable/`. Use [the merge tool](tools/merge_shader_store.py) with only this title's recordings. Keep the files private because they contain game code.

### Leaving the app

On iOS the app asks the Metal driver to finish its work and stop (`RexMetalSetPaused`) when it loses the foreground, and resumes it on return. On the Mac the scripted gamepad makes the same call: pauses of 5 s, 0.2 s, 0.1 s and 45 s each reported the GPU idle, and play went on at 60.0 FPS afterwards.

### Runtime patches

| Patch | Purpose |
| --- | --- |
| [0001](runtime-patches/0001-darwin-vm-region.patch) | Memory region queries on Darwin |
| [0002](runtime-patches/0002-ios-runtime-build.patch) | Build the runtime libraries for iPhoneOS |
| [0003](runtime-patches/0003-ios-metal-presentation.patch) | Present through the UIKit window's Metal layer |
| [0004](runtime-patches/0004-ios-guest-memory.patch) | Guest memory backing on iOS |
| [0005](runtime-patches/0005-stream-large-disc-images.patch) | Read large disc images in chunks when a whole-file mapping fails |
| [0006](runtime-patches/0006-ios-gpu-timing.patch) | GPU timing for the HUD |
| [0007](runtime-patches/0007-sdl-display-pixel-density.patch) | Selectable output pixel density |
| [0008](runtime-patches/0008-integer-resolve-destinations.patch) | Correct integer-format render-target copies |
| [0009](runtime-patches/0009-readback-size-limit.patch) | `gpu.xenos.readback_resolve_max_kb` |
| [0010](runtime-patches/0010-idle-yield-sleep.patch) | Idle workers sleep instead of spinning |
| [0011](runtime-patches/0011-guest-memory-uploads-at-submission-start.patch) | `gpu.vulkan.upload_guest_memory_at_submission_start` |
| [0012](runtime-patches/0012-pause-gpu-while-inactive.patch) | Stop GPU work while the app is not active |
| [0013](runtime-patches/0013-resolve-to-texture.patch) | `gpu.xenos.resolve_to_texture` |
| [0014](runtime-patches/0014-no-placeholder-pipelines.patch) | No render-thread stalls for shader compilation |
| [0015](runtime-patches/0015-reset-gpu-ring-on-initialization.patch) | Reset both GPU ring positions when a ring is initialized again |
| [0016](runtime-patches/0016-memexport-readback-changed-words.patch) | Copy back only the words a shader export changed |
| [0017](runtime-patches/0017-stream-large-packages.patch) | Read large STFS packages in chunks when a whole-file mapping fails |

Patches 0008, 0009 and 0011–0016 apply to the Vulkan fallback. On Metal, the app calls `RexMetalSetPaused` when it loses foreground access.

## Repository layout

| Path | Contents |
| --- | --- |
| `ios-app/`, `ios-cpu/` | UIKit host, controls, audio and CPU build |
| `mac-app/` | Windowed test host and scripted SDL gamepad |
| `metal-driver/` | Renderer adapter, patches and build scripts |
| `tools/`, `templates/` | Disc verification, shader merging and registration template |
| `local/` | Ignored private build files |

## License

The runtime patches and registration template retain the [ReXGlue license](third-party/ReXGlue-LICENSE). The driver headers mirror XeniOS and Xenia interfaces and retain their [license notice](third-party/XeniOS-LICENSE). The game and its assets belong to their respective owners.
