# QA checklist: Sloprano and Uga Buga

Area: the chapters Sloprano and Uga Buga, the Great Mighty Poo (its sung audio,
music sync and lip sync), Uga Buga's cavemen, Rock Solid, the raptor, Buga the
Knut, and tap-to-skip on every cutscene. Audio glitches come first here.

Each item is marked **tested-on-Linux**, **code-review**, **needs-phone** or
**not-reached**, with what happened. Linux results come from CBFD-Recompiled
built natively (RT64 on lavapipe under Xvfb, SDL's disk audio driver for the
sound output), with conker-ios's `patches/cbfd-recomp` hooks and
`ios/app/conker_ios_game.cpp` built in, so the game code and the skip logic
match the phone's. Touch, Metal, the iOS audio session and memory limits need
the phone.

## Audio path (all chapters, worst in Sloprano)

| Item | State | Notes |
| --- | --- | --- |
| SDL queue-mode output (host/src/audio_output.cpp) | tested-on-Linux | Queue holds 200-1800 frames in play. Its target (leave one 736-frame buffer out of what's reported) measured best: 15 short gaps in 65 s at the boss, against 24 leaving 368 out and 46 leaving none out (finding 2). |
| Audio microcode (RSPRecomp, recomp/audio_ucode.toml, overlay B) | tested-on-Linux (output only) | Measured on the recorded output (finding 4): no NaN or infinite samples in 261 s over seven rooms. Whether overlay B ran wasn't checked. |
| iOS audio session: interruptions (call, Siri, alarm) | tested-on-Linux (simulated), needs-phone | Bug, fixed: finding 1. |
| iOS audio session: background and back | code-review, needs-phone | The Info.plist has no background audio mode, so iOS suspends the app, game included. After a suspension ultramodern's VI thread (events.cpp) skips ahead rather than replaying missed VIs, so no burst of sound gets queued on return. SDL's CoreAudio code has no resign-active pause (Control Center, a banner), so the sound keeps playing then. |
| Ring/silent switch (SDL_HINT_AUDIO_CATEGORY playback) | code-review, needs-phone | Category playback; SDL adds DuckOthers to it (SDL_coreaudio.m), so another app's music should be turned down while the game plays. |
| Bluetooth / headphones route change mid-song | needs-phone | |

## Sloprano

| Item | State | Notes |
| --- | --- | --- |
| Entering Sloprano (poo cabin, room 0x2C) | tested-on-Linux (warp) | Warped in from the training yard and from the boss's room; renders (screenshot). |
| Dung beetles and poo balls | not-reached | No Sloprano scene in the table starts at them (0x75, 0x78, 0x7A, 0x7B, 0x7C and 0x7E were started). |
| The Great Mighty Poo: intro cutscene, the song | tested-on-Linux | Started as the Chapters menu does (scene 0x7B, finding 5). Its cutscene (54 s) plays and then the fight, with the boss drawn (screenshot). Sound in finding 5: clean apart from the game's own clipping on the song's loudest peaks. |
| GMP: music sync and lip sync over the fight | needs-phone | Not judged: the rig has no way to compare mouth and sound. The queue over the song held at most 2288 frames (about 100 ms at 22 kHz); iOS's output latency comes on top of that. |
| GMP: flush and the after cutscene (scene 0x7C) | tested-on-Linux (start only) | Scene 0x7C starts at the room's checkpoint with no cutscene; the flush itself needs the fight won. |
| Saves in Sloprano | tested-on-Linux | The warp to the boss's room left a save there; Play on it loads into that room. |

## Uga Buga

| Item | State | Notes |
| --- | --- | --- |
| Rock Rollin' Cavern (room 0x02) | tested-on-Linux (warp) | Loads and renders (screenshot); sound in finding 4; a second visit added 3 MB. |
| Cavemen, Worship Me (scene 0x60) | tested-on-Linux (start) | Starts in the cavern (0x02) with a cutscene, skipped by a tap. Scenes 0x57, 0x59, 0x5E and 0x62 also start there, in play, no cutscene. |
| Rock Solid club (room 0x31) | tested-on-Linux (warp; scenes 0x6B, 0x6C, 0x6E start there in play, and 0x70 with a cutscene) | Loads and renders (screenshot); sound in finding 4 (4 click-like samples). |
| The raptor | tested-on-Linux (start) | Scenes 0x66-0x69 (the egg, the baby dino, the hat, the nest) start in room 0x43; 0x68 opens with a cutscene, skipped by a tap. The raptor is in Buga's arena after 0x72's skip (screenshot). |
| Buga the Knut (room 0x14) | tested-on-Linux (start) | Scene 0x72 opens with a cutscene, skipped by a tap, then the arena with Buga and the raptor (screenshot). 0x71 and 0x73 also start there, 0x71 with a cutscene (skipped). The fight wasn't driven. |
| Lava race (scenes 0x82, 0x83) | tested-on-Linux (start) | Both start in room 0x32; 0x82 opens with a cutscene, skipped by a tap. The race wasn't driven. |
| Saves and loads in the chapter | not-reached | |

## Tap-to-skip

| Item | State | Notes |
| --- | --- | --- |
| Skip hook (func_1501E05C at 0x1501E1A4) | tested-on-Linux | The game asks every game frame while a cutscene plays (30 a second in the opening, gaps of 34-42 ms), so `cutscene_playing()` (250 ms) holds. In the bar's menu it asks only now and then. A tap skips: the opening, the training yard's. |
| Every cutscene in both chapters skipped by a tap | tested-on-Linux | Every scene that opens with a cutscene (11 of 25; finding 5) was skipped by the first tap, and play followed; 0x70 and 0x7B chain two cutscenes and took a tap each. Taps every 0.3 s through boot and the bar's save menu: the menu kept working; one skip was taken in room 0x1D at 3 s (the logos), and Skip Intro still finished. |
| A tap just before a cutscene starts | tested-on-Linux | Bug, fixed: finding 3. |

## Findings

### 1. After an audio interruption, every sound plays as far behind as the interruption lasted (fixed)

`audio_output.cpp` queues the game's sound in SDL's queue and never bounds it.
On iOS an interruption (a call, Siri, an alarm, another app taking the audio
session) makes SDL pause its AudioQueue (`interruption_begin` in SDL's
`SDL_coreaudio.m`), but the game keeps running and mixing, so the queue grows
until the interruption ends, and then plays back at normal speed: the backlog
never drains. On Linux, pausing SDL's device for 60 s at the Great Mighty Poo
(the rig's `pause_audio`, what SDL does on an interruption) grew the queue
from ~1100 frames to 1 214 848 (55 s of sound at 22 kHz), and 25 s after
resuming it was still 1 172 968: every sound, the opera's song included, 55 s
behind the picture. The game's own pacing (short buffers while a lot is
queued) drains it at only ~1 750 frames a second, so a one-minute call leaves
the sound out of step for about 12 minutes. Memory grew ~12 MB a minute.

The same happens, smaller, at every boot: without the cap the queue reached
38 000 frames (1.7 s behind) during the logos and took ~25 s to settle. With
it, the cap drops that once during the logos (up to a quarter of a second of
their sound) and the queue is under 2500 frames 6 s after launch (26 s without it).

Fix: `patches/cbfd/0003-audio-bounded-queue.patch`: past a quarter of a second
queued (4 buffers at the least), the queue is dropped before the next buffer.
Same test with it: the queue stays at or under 6072 frames while paused and
is back to 1000-1500 frames within a second of resuming. In play it never
triggers (the queue peaks at ~1850 frames); only at boot, as above.

Needs the phone: take a call (or ask Siri) in the Great Mighty Poo's song and
check the sound comes back in time with his mouth.

### 2. Short gaps in the output on Linux: the rig, not the port (no change)

The Linux rig shows silences of 3-23 ms, about one every 4-5 s, with a
real-time sink (PulseAudio's null sink). SDL's disk driver shows far more, but
it drains about 5% fast (it sleeps whole milliseconds per chunk), so it isn't a
fair test. An A/B of the queue target (above) shows the port's choice is the
best of the three, so the remaining gaps look like the rig's CPU (software
Vulkan on 4 cores) starving the game's audio thread. Needs the phone: listen
for crackle in the Great Mighty Poo's song and the Rock Solid music.

### 3. A tap in play skipped the next cutscene before it was seen (fixed)

A tap on the open screen (the look area, the stick's) called
`conker::ios::request_skip()` whether or not a cutscene was playing, and that
armed a skip for 600 ms. So a tap to look around just before walking into a
cutscene's trigger skipped it at its first frame, unwatched. On Linux, with a
new game: a tap 0.4 s before the opening began (at 37.2 s; the opening's first
frame at 37.6 s) logged `[ios] cutscene skipped (room 18)` with the cutscene
over 250 ms later.

Fix (`ios/app/conker_ios_game.cpp`): `request_skip()` does nothing unless a
cutscene is playing (the game asked within the last 250 ms). Same test with it:
the early tap is ignored and the opening plays; a tap during it at 44 s still
skips it.

Needs the phone: tap the look area just before the Great Mighty Poo's
"Poovarotti Sings" trigger; the cutscene must play.

### 4. Sound per room on Linux (measurements, no change)

From a 261 s recording of a warp tour at the PulseAudio null sink (48 kHz),
about 30 s a room. Gaps are silences of 139+ samples with sound on both sides;
click-like samples are jumps over 0.25 and 12 times the local level; full
scale is |sample| >= 0.999.

| Room | Peak | Gaps | Click-like | Full scale |
| --- | --- | --- | --- | --- |
| Training yard 0x29 | 0.703 | 5 | 1 | 0 |
| Cavern 0x02 | 0.395 | 15 | 0 | 0 |
| Rock Solid 0x31 | 0.951 | 9 | 4 | 0 |
| Buga's arena 0x14 | 1.000 | 12 | 0 | 5 |
| Great Mighty Poo 0x35 | 0.472 | 17 | 0 | 0 |
| Poo Cabin 0x2C | 1.000 | 17 | 0 | 3 |
| Cavern again | 0.504 | 13 | 0 | 0 |

No NaN or infinite samples. The gaps come at the rate finding 2 puts down to
the rig. The full-scale samples are the game's own 16-bit mix at its limit
(the host scales by 1/32768); whether the N64 clips there too wasn't
compared. The click-like samples weren't listened to. Rock Solid's and the
training yard's are worth an ear on the phone.

### Getting to the Great Mighty Poo by walking (superseded by finding 5)

What was tried, for whoever goes on from here:

- Conker's position is three floats at 0x800CC2E4 (x, y, z), found by diffing
  RAM while he walked; a copy of it sits at 0x800CC2FC. Health is held with
  `hold8 800CC49A 6` (CBFD-Recompiled's cheats mod's address). The rig logs
  the position with `CONKER_RIG_LOG_POSITION=1`.
- From the checkpoint (-1340, 497, 4668), half stick forward follows the bridge
  down to about (-600, 400, 3500), where it ends at a gap. Walking on, bearing
  left, jumping at 53.5 or 54 s, and a running jump at 53.3 or 53.6 s all
  ended in the poo (y 0 to 60, the iris-wipe death view).
- Teleporting along the bridge's line at y 497 dropped him into the poo too.
- The warp call's third argument looks like the room's entrance: 1 put him
  at (-1084, 486, 4278) on the bridge, 2 and 3 in the poo further on, and 4
  and 5 at the checkpoint.

- Entrances 1 and 2 of the cabin (0x2C), the cavern (0x02), Rock Solid
  (0x31) and Buga's arena (0x14), and entrance 1 of the boss's room, with a
  tap offered every 2 s: none of them started a cutscene, so warps don't
  reach the chapters' cutscenes either.

So the gap needs a player, or the landing's coordinates (a RAM dump at the far
side, taken on the phone or another build, would give them).

### 5. Every Sloprano and Uga Buga scene, started as the Chapters menu does

The spooky-war member's way (func_151E30C4's chapter path, from the bar's
menu): D_8008FDB4 = 1, the scene's index in the halfword D_8008FDAC,
D_800E0B94 = 7, D_8008FD74 = 3, then 0x151E30C4 in the deferred call
D_800E0A88. One boot per scene, a new save each time, health held, a tap
offered every 2 s from 44 s while a cutscene plays, 84 s in all.

| Scene | Name (the game's table) | Room | Opening cutscene | Tap skipped it |
| --- | --- | --- | --- | --- |
| 0x57 | Rock Rollin' Cavern | 0x02 | none | - |
| 0x59 | Sacrifice a Baby | 0x02 | none | - |
| 0x5E | Bronto Snot Head | 0x02 | none | - |
| 0x60 | Worship Me | 0x02 | yes | yes |
| 0x62 | BLOW UP THE CAVERN | 0x02 | none | - |
| 0x66 | HATCH THE EGG | 0x43 | none | - |
| 0x67 | GET BABY DINO TO CAVERN | 0x43 | none | - |
| 0x68 | FIND UGGA HAT | 0x43 | yes | yes |
| 0x69 | THROW BOMB IN NEST | 0x43 | none | - |
| 0x6B | Rock Solid | 0x31 | none | - |
| 0x6C | Rock Solid Roll Rock | 0x31 | none | - |
| 0x6E | Rock Solid Cash | 0x31 | none | - |
| 0x70 | MEET WEASEL BOSS | 0x31, then 0x38 | two | yes, both |
| 0x71 | Dining Dino | 0x14 | yes | yes |
| 0x72 | Bugga the Knut | 0x14 | yes | yes |
| 0x73 | Meet The Ugga Babe | 0x14 | none | - |
| 0x75 | Enter Poo Cabin | 0x2C | yes | yes |
| 0x78 | Leave Poo Cabin | 0x2C | none | - |
| 0x7A | Poo Sweetcorn Teeth | 0x35 | yes | yes |
| 0x7B | Poovarotti Sings | 0x35 | two | yes, both |
| 0x7C | Poovarotti Flush | 0x35 | none | - |
| 0x7E | WEASEL POO SCAM | 0x37 | none | - |
| 0x82 | Ugga Lava Race Start | 0x32 | yes | yes |
| 0x83 | Ugga Lava Race | 0x32 | none | - |
| 0x84 | Bull Shitters | 0x00 | yes | yes |

No crash in any. The audio queue's peak after each start was 1792-1912 frames.
Each cutscene ended within 0.3 s of its tap. After the skip each scene went
on in play, with no input driven after it.

The Great Mighty Poo's song (0x7B, watched without a tap, 37.5 s to 91.9 s):
no NaNs; 138 samples at full scale in 35 short runs (8 samples at most) on the
song's loudest peaks, the game's own 16-bit mix at its limit; 32 gaps, all of
them the rig's (a control run in a 320x240 window had none, with the same
cutscene); the click-like samples sat on those gaps, or were a smooth loud bass
swing the detector misreads (checked by eye in the samples). Whether the N64
clips on the same peaks wasn't compared.

### Memory over the chapters (Linux)

The same tour (training yard, cavern, Rock Solid, Buga's arena, the boss's
room, the cabin, the cavern again) took the process from 676 MB to 978 MB,
nearly all of it on first visits; going back to the cavern added 3 MB.

## Checks only the phone can do

1. Take a call, or ask Siri, during the Great Mighty Poo's song: the sound must
   come back in step with the picture (finding 1).
2. Listen to the Great Mighty Poo's song, Rock Solid and the training yard for
   crackle or clicks (findings 2 and 4).
3. Tap the look area just before a cutscene's trigger: it must play; a tap
   during it must skip it (finding 3).
4. Background the app mid-song and come back; pull down Control Center
   mid-song.
5. Unplug headphones or switch Bluetooth mid-song; silent switch on.
6. Play through what Linux didn't reach: the Great Mighty Poo's fight and
   flush, the beetles, the cavemen, the raptor, Buga's fight, the lava race,
   with tap-to-skip on each cutscene.
