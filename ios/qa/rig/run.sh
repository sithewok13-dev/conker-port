#!/bin/sh
# Runs the rig's game (ios/qa/rig/README.md):
#   ios/qa/rig/run.sh [--asan|--vk] [--window] [--script FILE] [--memlog FILE] [--seconds N] [--out DIR]
# --asan (the default) runs host/build-asan headless: no renderer, no sound, for memory and long runs.
# --window runs with RT64 on lavapipe (software Vulkan) in Xvfb, for rendering and screenshots
# (--screenshot-every N puts a PNG of the screen in the out folder every N seconds).
set -e
RIG_DIR=${RIG_DIR:-$HOME/conker-rig}
BUILD=asan
WINDOW=
SCRIPT=
MEMLOG=
SECONDS_=0
OUT=$RIG_DIR/out
SHOT_EVERY=0
INTERVAL=${CONKER_RIG_MEM_INTERVAL_MS:-1000}
while [ $# -gt 0 ]; do
    case "$1" in
        --asan) BUILD=asan ;;
        --vk) BUILD=vk ;;
        --window) WINDOW=1 ;;
        --script) SCRIPT=$(realpath "$2"); shift ;;
        --memlog) MEMLOG=$2; shift ;;
        --seconds) SECONDS_=$2; shift ;;
        --out) OUT=$2; shift ;;
        --screenshot-every) SHOT_EVERY=$2; shift ;;
        --interval-ms) INTERVAL=$2; shift ;;
        *) echo "unknown argument $1" >&2; exit 2 ;;
    esac
    shift
done
mkdir -p "$OUT"
OUT=$(realpath "$OUT")
[ -n "$MEMLOG" ] || MEMLOG=$OUT/memlog.csv
EXE_DIR=$RIG_DIR/cbfd/host/build-$BUILD
[ -x "$EXE_DIR/ConkerRecomp" ] || { echo "no $EXE_DIR/ConkerRecomp: run ios/qa/rig/setup.sh" >&2; exit 1; }

# LeakSanitizer's report at exit, beside the log; the runtime's threads are still running as the
# program quits, so what they hold shows too (compare two runs of different length, not one).
ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=1:log_path=$OUT/asan:halt_on_error=0:detect_stack_use_after_return=0:allocator_may_return_null=1}
export ASAN_OPTIONS
export CONKER_RIG_SCRIPT="$SCRIPT" CONKER_RIG_MEMLOG="$MEMLOG" CONKER_RIG_MEM_INTERVAL_MS="$INTERVAL"
args=
[ "$SECONDS_" -gt 0 ] && args="--seconds $SECONDS_"

cd "$EXE_DIR"
if [ -z "$WINDOW" ]; then
    exec ./ConkerRecomp --headless $args > "$OUT/game.log" 2>&1
fi

# The window build, on lavapipe in a virtual screen.
export VK_ICD_FILENAMES=$(ls /usr/share/vulkan/icd.d/lvp_icd*.json | head -1)
export SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy}
DISPLAY_NUM=${DISPLAY_NUM:-99}
Xvfb :$DISPLAY_NUM -screen 0 1280x720x24 >/dev/null 2>&1 &
XVFB=$!
trap 'kill $XVFB 2>/dev/null' EXIT
export DISPLAY=:$DISPLAY_NUM
sleep 1
[ "$SECONDS_" -gt 0 ] || args="--seconds 600"
./ConkerRecomp $args --window 1280x720 > "$OUT/game.log" 2>&1 &
GAME=$!
if [ "$SHOT_EVERY" -gt 0 ]; then
    n=0
    while kill -0 $GAME 2>/dev/null; do
        sleep "$SHOT_EVERY"
        n=$((n + 1))
        import -window root "$OUT/shot_$(printf %04d $n).png" 2>/dev/null || true
    done
fi
wait $GAME
