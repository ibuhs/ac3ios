# AC3 for iOS · unsigned IPA

**[Open the color-coded phone guide →](https://ibuhs.github.io/xex-extractor/guide.html)**

Follow the five steps yourself or copy prompts for Codex or Claude Code. [Extract the campaign XEX](https://ibuhs.github.io/xex-extractor/) locally on your phone.

> Use this repository as a template. [Create a private copy](https://github.com/ibuhs/ac3ios/generate) before attaching any files. Never post game files in a public repository, issue or chat.

Build Assassin’s Creed III from your own Xbox 360 Disc 1 in a browser. GitHub provides the Mac. You need a GitHub account with Actions enabled and enough macOS build minutes. A private build may incur charges depending on your account.

## Build your copy

1. Choose **Use this template → Create a new repository**. Set visibility to **Private**. Keep the default branch named `main`. Anyone with access to your copy can download its release files and build artifacts.
2. Extract **scimitar_final.xex** from your own Disc 1 using an Xbox 360 disc extraction tool. Use media ID `45F25A2A`, version `0.0.0.18`. The workflow checks its SHA-256 against the [disc manifest](port/disc-manifest.json). The small `default.xex` launcher won't work.
3. In **your private copy**, open **Releases → Create a new release**. Create the tag **game-input** on main, attach **scimitar_final.xex** with its original filename and publish the release. Keep the ISO on your device. Never put the executable in Git.
4. Open **Actions → Build unsigned IPA → Run workflow**. Select main, leave **Check the Mac toolchain only** unchecked and click **Run workflow**.
5. Open the finished run. Under **Artifacts**, download **unsigned-ipa** within three days. Unzip the download once to get `ac3-unsigned.ipa`. You can delete your private release after building. Future builds need the release again.

The IPA needs signing before installation. The game still reads data from your own Disc 1 image. See [installation, controls and known issues](port/README.md). The Metal driver requires iOS 26 or later. This build omits private shader recordings and custom artwork.

## Adapt the template to another port

Create a separate private repository from this template and clone it. These steps are for port maintainers with a prepared Mac build. Players only need the browser steps above.

```sh
python3 ci/import_port.py /path/to/other-port
python3 ci/entry.py
export PORT_INPUTS=/path/to/other-port/local
ci/build.sh
ci/prepare.sh "$PORT_INPUTS"
git status --short
```

The importer takes HEAD from a standalone Git repository, or copies selected source files from a plain folder. It replaces a clean `port/` directory. Review the result for missing files and private data. Use a clean checkout for each game. Commit the reviewed port, refreshed toolchain and updated instructions together. Use the filename printed by `ci/entry.py` for that game's private release.

The scripts expect one ReXGlue manifest with an entry under `input/`, a Disc 1 hash, `generated/default`, and matching CMake settings ending in `_GENERATED_DIR` and `_METAL_DRIVER`. Adapt the scripts for ports with different layouts or extra staging steps.

## Toolchain and local verification

`toolchain.tar.gz` contains headers used by the Ninja build, patched iOS runtime libraries, Metal driver and license files. The workflow downloads the [official Mac SDK](https://github.com/rexglue/rexglue-sdk/releases/tag/v0.13.1) and checks its SHA-256 before use. See [ReXGlue source](https://github.com/rexglue/rexglue-sdk/tree/v0.13.1), [XeniOS](https://github.com/ibuhs/XeniOS), [patches and build steps](port/README.md) and [notices](port/third-party). The AC3 port snapshot comes from [AssassinsCreed3iOS](https://github.com/ibuhs/AssassinsCreed3iOS/tree/f2409d21ac85373b249c96619d0a1d410fdecc52).

To reproduce the hosted build on Apple Silicon with Xcode, Ninja, CMake and Python 3 installed, start in a fresh checkout.

```sh
mkdir -p inputs/input
tar -xzf toolchain.tar.gz -C inputs
ci/sdk.sh
cp /path/to/scimitar_final.xex inputs/input/
ci/generate.sh
PORT_INPUTS=inputs ci/build.sh
```

The output is in `dist/`. The workflow only uploads the IPA. A toolchain-only run checks the hosted Mac and compiler without accessing a game.

### Runtime source and relinking

The prebuilt iOS libraries in `toolchain.tar.gz` include two statically linked LGPL components. The archive contains their notices and license texts under `licenses/FFmpeg/` and `licenses/libmspack/`. See also the [ReXGlue and XeniOS notices](port/third-party).

| iOS library | Component and pinned source | How it is built |
| --- | --- | --- |
| `librexkernel.dylib` | [FFmpeg libavcodec and libavutil](https://github.com/wmarti/FFmpeg/tree/0604b464c7cb4ebc94940cf1f324a3b26b87717c) | [Kernel target](https://github.com/rexglue/rexglue-sdk/blob/0834472ee354e10b90555019c89a921dc14369f0/src/kernel/CMakeLists.txt) |
| `librexfilesystem.dylib` | [libmspack LZX decoder](https://github.com/kyz/libmspack/tree/305907723a4e7ab2018e58040059ffb5e77db837) | [Filesystem target](https://github.com/rexglue/rexglue-sdk/blob/0834472ee354e10b90555019c89a921dc14369f0/src/filesystem/CMakeLists.txt) |

To rebuild or relink these libraries with your own changes, follow [Build the iOS runtime](port/README.md#2-build-the-ios-runtime) from the `port/` directory. The recursive clone of [ReXGlue v0.13.1](https://github.com/rexglue/rexglue-sdk/tree/0834472ee354e10b90555019c89a921dc14369f0) checks out the two commits above. Apply the [runtime patches](port/runtime-patches) in filename order. Before the CMake build, make your changes in `local/rexglue-source/thirdparty/FFmpeg` or `local/rexglue-source/thirdparty/libmspack`. The [third-party build rules](https://github.com/rexglue/rexglue-sdk/blob/0834472ee354e10b90555019c89a921dc14369f0/thirdparty/CMakeLists.txt) define the static libraries.

Once configured, rebuild the affected targets from `port/` with the command below. No game files are needed to rebuild these two libraries.

```sh
cmake --build local/rexglue-source/out/build/ios-arm64 --target rexkernel rexfilesystem
```

To use the replacements in your private build, unpack the toolchain as described above. From the repository root, copy the rebuilt libraries into the staging directory before running `ci/build.sh`.

```sh
cp port/local/rexglue-source/out/ios-arm64/librexkernel.dylib \
   port/local/rexglue-source/out/ios-arm64/librexfilesystem.dylib \
   inputs/rexglue-source/out/ios-arm64/
```
