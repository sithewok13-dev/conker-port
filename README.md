# Conker's Bad Fur Day for iOS

An unofficial port of Conker's Bad Fur Day (N64) to iPhone and iPad, with
touch controls. It runs natively, not emulated: it is [CBFD-Recompiled], the
PC port, built for iPhone, on [N64Recomp], [N64ModernRuntime] and [RT64]
(Metal through plume).

## Download

**[Download the app (Conker-iOS .ipa)](https://github.com/sithewok13-dev/conker-port/releases/latest)**:
the newest build, rebuilt on every change.

1. Install it. It's unsigned: install it with Feather, SideStore, AltStore or
   Sideloadly, or add the SideStore / AltStore source
   `https://raw.githubusercontent.com/sithewok13-dev/conker-port/main/packaging/ios/altstore-source.json`
   (or tap [Add to SideStore](https://sithewok13-dev.github.io/conker/#add-sidestore)),
   then install Conker from it. Updates come the same way.
2. Copy your own Conker's Bad Fur Day ROM (USA) into Files > On My iPhone >
   Conker: a .z64, .v64 or .n64 file under any name, or a .zip with one
   inside.
3. Open Conker.

You need an iPhone or iPad with iOS 16 or later. No ROM or game data is in
the app: it holds the game's code recompiled for iPhone (as CBFD-Recompiled's
own PC release does), and reads the rest from your ROM.

**This repository holds no ROM, no ROM-derived code and no game data** (the
released app holds recompiled game code, but no ROM, music or art). You
supply your own USA ROM; the app reads it from your device. `.gitignore`
blocks ROM files and the recompiler's output.

## Thanks

This port exists because of [CBFD-Recompiled] by Sean Ciaschi and its
contributors: the PC port of Conker's Bad Fur Day, MIT-licensed and playable
to the end. Its game code, menus and settings are what this app runs. It is
built on the [mkst/conker] decompilation. Thanks also to the [N64Recomp],
[N64ModernRuntime] and [RT64] projects, to [ConkerBFDReloaded] (MIT), whose
built-in intro and cutscene skips this port follows, and to [SDL].

## What's in it

- **Native, not emulated:** the N64 game's own code turned into iPhone code,
  drawn with RT64 on Metal.
- **Touch controls:** a stick appears under your left thumb, drag anywhere
  else to look (or use the right stick that appears between the left stick
  and the buttons), A, B and the C buttons on the right, Z under L, L and R
  at the top. START at the bottom: tap for Start, hold it for the tray
  (gyro aiming, its sensitivity, the buttons' opacity, a D-pad, FPS).
- **The intro is skipped**, and a tap on the open screen skips a cutscene.
- **60 or 120 frames a second:** hold FPS in the tray to switch (120 needs a
  ProMotion screen). The game itself keeps its own pace; RT64 draws the
  frames in between, so it's smoother, not faster.
- **CBFD-Recompiled's own menus and settings** (graphics, controls, sound),
  by touch. Graphics start at 480p, 60 frames a second, for a cool phone;
  Settings > Graphics can raise them.
- **Controllers:** a game controller works too.

This is an unofficial fan project and the iPhone version is new, so please
expect bugs. Sorry about that. If something goes wrong, please
[open an issue](https://github.com/sithewok13-dev/conker-port/issues) here
(not at CBFD-Recompiled) and say what you were doing. The app writes a log,
`conker-log.txt`, in Files > On My iPhone > Conker.

## Layout

- `third_party/CBFD-Recompiled`: the PC port, pinned, with its own pinned
  N64Recomp, N64ModernRuntime, RT64 and RecompFrontend.
- `third_party/SDL` (2.32.10) and `third_party/freetype` (2.13.3), built
  statically for iOS.
- `ios/app/`: the app: `ConkerGame.mm` (start-up, the log, finding your
  ROM), `touch_controls.mm`, `conker_ios_game.cpp` (the intro and cutscene
  skips), and a ROM-free self-test (`ConkerApp.mm`).
- `ios/plume/`, `ios/host_tools/`, `ios/compat/`, `ios/game/`: the renderer's
  UIKit backend, RT64's shader tools for the build machine, and the build of
  the generated game code.
- `patches/`: changes to CBFD-Recompiled, RT64, plume and RecompFrontend for
  iOS, applied by `CMakeLists.txt` at configure time.
- `packaging/ios/`: the SideStore / AltStore source and the script that adds
  each build to it.

The builds are made from a private copy of this code, which also holds the
game build's ROM; this repository is updated from it after each build.

## Building it yourself

The game code is generated from the ROM, so it can't be here. On a Mac with
Xcode:

```sh
git submodule update --init third_party/SDL third_party/CBFD-Recompiled third_party/freetype
cd third_party/CBFD-Recompiled
git submodule update --init --recursive tools/N64Recomp tools/N64ModernRuntime tools/rt64 tools/RecompFrontend
git apply ../../patches/cbfd-recomp/*.patch
git -C tools/N64Recomp apply "$PWD/recomp/n64recomp.patch"
cmake -S tools/N64Recomp -B ../../build-recomp -DCMAKE_BUILD_TYPE=Release
cmake --build ../../build-recomp --target N64RecompCLI RSPRecomp
cp /path/to/your/rom.z64 conker/baserom.us.z64
python3 recomp/recompile.py --bin ../../build-recomp
cd ../..
cmake -S . -B build -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 \
  "-DCONKER_GENERATED_DIR=$PWD/third_party/CBFD-Recompiled/RecompiledFuncs"
open build/ConkeriOS.xcodeproj   # pick your team under Signing, then run on a device
```

Without `CONKER_GENERATED_DIR` it builds the self-test app instead (it
checks the memory layout and the Metal renderer, nothing more). Bundle id:
`io.github.sithewok13.conker` (override with `-DCONKER_BUNDLE_ID=...`).

## Licence

GPL-3.0 (see `LICENSE`), because N64ModernRuntime is GPL-3.0.
CBFD-Recompiled's own code, N64Recomp, RT64 and plume are MIT; the
texture-pack hashing that CBFD-Recompiled adds to RT64 is GPL-2.0-or-later,
which GPL-3.0 covers.

Conker's Bad Fur Day is © Rare Ltd. This is an unofficial fan port, not
affiliated with or endorsed by Rare, Microsoft or Nintendo.

[CBFD-Recompiled]: https://github.com/sciaschi/CBFD-Recompiled
[ConkerBFDReloaded]: https://github.com/DahSidiAbdallah/ConkerBFDReloaded
[mkst/conker]: https://github.com/mkst/conker
[N64Recomp]: https://github.com/N64Recomp/N64Recomp
[N64ModernRuntime]: https://github.com/N64Recomp/N64ModernRuntime
[RT64]: https://github.com/rt64/rt64
[SDL]: https://www.libsdl.org
