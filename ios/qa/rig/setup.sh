#!/bin/sh
# Builds the QA rig: CBFD-Recompiled as the iOS app has it (conker-ios's patches, the app's game
# hooks), for Linux, plus the rig's hooks (ios/qa/rig/README.md).
#   ios/qa/rig/setup.sh [--asan] [--vulkan] [--passphrase-file FILE]
# The rig lives in $RIG_DIR (default ~/conker-rig), outside the repository: the decrypted ROM, the
# generated game code and the builds never come near conker-ios. --asan builds host/build-asan
# (AddressSanitizer and LeakSanitizer), --vulkan host/build-vk (RelWithDebInfo, for lavapipe and
# long runs without ASan's overhead). Neither: both.
set -e
IOS=$(cd "$(dirname "$0")/../../.." && pwd)
RIG_DIR=${RIG_DIR:-$HOME/conker-rig}
PASSFILE=
BUILDS=
while [ $# -gt 0 ]; do
    case "$1" in
        --asan) BUILDS="$BUILDS asan" ;;
        --vulkan) BUILDS="$BUILDS vk" ;;
        --passphrase-file) PASSFILE=$2; shift ;;
        *) echo "unknown argument $1" >&2; exit 2 ;;
    esac
    shift
done
[ -n "$BUILDS" ] || BUILDS="asan vk"
step() { printf '\n==> %s\n' "$*"; }

step "Packages"
if ! pkg-config --exists sdl2 dbus-1 freetype2 gtk+-3.0 || ! command -v Xvfb >/dev/null || [ ! -d /usr/share/vulkan/icd.d ]; then
    sudo_() { if [ "$(id -u)" = 0 ]; then "$@"; else sudo "$@"; fi; }
    sudo_ apt-get update -qq
    DEBIAN_FRONTEND=noninteractive sudo_ apt-get install -y -qq clang cmake ninja-build pkg-config \
        libsdl2-dev libdbus-1-dev libfreetype-dev libgtk-3-dev mesa-vulkan-drivers vulkan-tools libvulkan-dev \
        libclang-rt-18-dev xvfb xdotool imagemagick
fi

mkdir -p "$RIG_DIR/rom"
chmod 700 "$RIG_DIR"
ROM=$RIG_DIR/rom/conker.z64
if [ ! -f "$ROM" ]; then
    step "Decrypting the ROM into $RIG_DIR/rom"
    [ -n "$PASSFILE" ] || { echo "the ROM isn't decrypted yet: pass --passphrase-file FILE" >&2; exit 2; }
    gpg --batch --quiet --pinentry-mode loopback --passphrase-file "$PASSFILE" -d -o "$ROM" "$IOS/rom/conker.z64.gpg"
fi
echo "32e6a8b970ec12ac5f782344945aa0c98a193832eefb687529d03bab6948714b  $ROM" | sha256sum -c -

CBFD=$RIG_DIR/cbfd
if [ ! -d "$CBFD/.git" ]; then
    step "CBFD-Recompiled at conker-ios's pinned commit"
    want=$(git -C "$IOS" ls-tree HEAD third_party/CBFD-Recompiled | awk '{print $3}')
    git clone -q https://github.com/sciaschi/CBFD-Recompiled.git "$CBFD"
    git -C "$CBFD" checkout -q "$want"
    git -C "$CBFD" submodule update --init --recursive
    cd "$CBFD"
    ap() { git -C "$1" apply "$2" || { echo "couldn't apply $2 to $1" >&2; exit 1; }; echo "  applied $(basename "$2") to $1"; }
    # Conker's own patches, then conker-ios's on top, as ios.yml and CMakeLists.txt apply them.
    ap . "$IOS/patches/cbfd-recomp/0001-ios-skip-hooks.patch"
    for p in "$IOS"/patches/cbfd/*.patch; do ap . "$p"; done
    ap . "$IOS/ios/qa/rig/cbfd-rig.patch"
    ap tools/N64Recomp "$CBFD/recomp/n64recomp.patch"
    ap tools/N64ModernRuntime "$CBFD/recomp/n64modernruntime.patch"
    for p in "$IOS"/patches/n64modernruntime/*.patch; do ap tools/N64ModernRuntime "$p"; done
    ap tools/rt64 "$CBFD/recomp/rt64.patch"
    for p in "$IOS"/patches/rt64/*.patch; do ap tools/rt64 "$p"; done
    ap tools/RecompFrontend "$CBFD/recomp/recompfrontend.patch"
    for p in "$IOS"/patches/recompfrontend/*.patch; do ap tools/RecompFrontend "$p"; done
    ap tools/RecompFrontend/recompui/lib/RmlUi "$CBFD/recomp/rmlui.patch"
    # plume's patches are Metal only; RT64 renders with Vulkan here.
fi
cd "$CBFD"

step "The recompiler and the game code"
[ -f tools/N64Recomp/build/build.ninja ] || cmake -S tools/N64Recomp -B tools/N64Recomp/build -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build tools/N64Recomp/build --target N64RecompCLI RSPRecomp RecompModTool
cmp -s "$ROM" conker/baserom.us.z64 || cp "$ROM" conker/baserom.us.z64
[ -f RecompiledFuncs/inputs.sha256 ] || python3 recomp/recompile.py

for b in $BUILDS; do
    step "The host: host/build-$b"
    if [ "$b" = asan ]; then
        # Everything but the recompiled game code (cbfd-rig.patch leaves that out), before any target is made.
        set -- -DCONKER_RIG_ASAN=ON "-DCMAKE_C_FLAGS=-fsanitize=address -fno-omit-frame-pointer" \
            "-DCMAKE_CXX_FLAGS=-fsanitize=address -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address
    else
        set --
    fi
    [ -f host/build-$b/build.ninja ] || cmake -S host -B host/build-$b -G Ninja -DCMAKE_C_COMPILER=clang \
        -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCONKER_IOS_DIR="$IOS" "$@"
    cmake --build host/build-$b
    # The ROM is stored with the game's data once (a headless run keeps it in conker_data/ beside the exe).
    [ -f host/build-$b/conker_data/roms/conker.z64 ] || [ -n "$(ls host/build-$b/conker_data/roms 2>/dev/null)" ] ||
        (cd host/build-$b && ASAN_OPTIONS=detect_leaks=0 ./ConkerRecomp --headless --seconds 2 --rom "$ROM" >/dev/null 2>&1 || true)
done
printf '\nRig ready in %s. See ios/qa/rig/README.md for run.sh.\n' "$CBFD"
