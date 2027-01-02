# Sloprano and Uga Buga test rig (Linux, QA only)

Not part of the app: nothing here is built for iOS, and `CMakeLists.txt` never
applies `host-rig.patch` (it isn't under `patches/`). It holds no game data.

What it is: CBFD-Recompiled built natively on Linux with conker-ios's
`patches/cbfd-recomp` hooks and `patches/cbfd` applied, so the game code and the
skip logic match the phone's, plus `conker_rig.cpp`, which builds
`ios/app/conker_ios_game.cpp` in and drives it from a script (taps, buttons,
the stick, simulated audio interruptions, room warps, RAM pokes), logging
cutscenes, the room, SDL's audio queue and memory. See the top of
`conker_rig.cpp` for the script's actions.

Steps (in a scratch copy of the ROM, never in the repository):

1. In `third_party/CBFD-Recompiled`: apply `patches/cbfd-recomp/*.patch`, copy
   the ROM to `conker/baserom.us.z64` (ignored by git), run `./build.sh`. Its
   link fails on the skip hooks' symbols; that's expected.
2. Apply `patches/cbfd/*.patch`, then this folder's `host-rig.patch`.
3. `cmake -S host -B host/build -DCONKER_RIG_DIR=<this folder> -DCONKER_IOS_APP_DIR=<conker-ios>/ios/app`
   and `cmake --build host/build`.
4. Sound: a PulseAudio null sink keeps real time (SDL's disk driver doesn't: it
   sleeps whole milliseconds per 256-frame chunk and drains about 5% fast,
   which makes gaps of its own). `pulseaudio -n --exit-idle-time=-1 -D
   --load="module-null-sink sink_name=rig rate=48000" --load=module-native-protocol-unix`,
   record with `parec --device=rig.monitor --format=float32le --rate=48000 --channels=2 --raw`.
5. Picture: `Xvfb :91 -screen 0 1280x720x24` and Mesa's lavapipe.
6. Run: `DISPLAY=:91 SDL_AUDIODRIVER=pulseaudio CONKER_RIG_SCRIPT=script.txt ./ConkerRecomp --rom <rom> --seconds N`.

Rig-only switches (host-rig.patch): `CONKER_RIG_LEAVE_OUT=<frames>` changes how
much of SDL's queue `get_frames_remaining` leaves out (736 on the phone);
`CONKER_RIG_NO_CAP=1` turns off patches/cbfd/0002's queue cap, to see the bug.

A script that reaches the Great Mighty Poo's room from boot (Skip Intro, a new
game, tap through the opening, warp):

    34000 buttons 8000 150
    36000 buttons 8000 150
    38000 buttons 8000 150
    40000 buttons 8000 150
    42000 buttons 8000 150
    44000 buttons 8000 150
    46000 tap_if_cutscene
    48000 tap_if_cutscene
    50000 tap_if_cutscene
    52000 tap_if_cutscene
    60000 warp 35

Rooms, from the game's scene table (D_80087430, the third word's second byte):
Poo Cabin 0x2C, the Great Mighty Poo 0x35, Rock Rollin' Cavern 0x02, Rock Solid
0x31, Buga the Knut 0x14, the training yard 0x29, the bar 0x1D, the throne room 0x18.
