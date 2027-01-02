// A Linux test rig for conker-ios's game side (QA only, never built into the app).
//
// It builds ios/app/conker_ios_game.cpp into CBFD-Recompiled's Linux host, so the
// phone's Skip Intro and tap-to-skip hooks (patches/cbfd-recomp) link and run as on
// iOS, and drives it from a script named by CONKER_RIG_SCRIPT. Each line of the
// script is "<milliseconds after start> <action> [arguments]":
//   tap                  a tap on the open screen (conker::ios::request_skip)
//   tap_if_cutscene      the same, only while a cutscene plays
//   buttons <hex> <ms>   hold N64 buttons (e.g. 8000 is A) for a time
//   stick <x> <y> <ms>   hold the stick (-1 to 1) for a time
//   pause_audio          stop SDL's audio device pulling from its queue, as an iOS
//                        interruption (a call, Siri, an alarm) does
//   resume_audio         let it pull again
//   poke8 <hex addr> <hex value>   write a byte of the game's memory
//   poke32 <hex addr> <hex value>  write a word
//   warp <hex room>      change room, as Skip Intro asks for the bar (func_1501C730(6, room,
//                        0, 0, 1)), from the game's frame (CBFD-Recompiled's conker_frame_dl_begin)
//   warp_entry <hex room> <r6> <r7>  the same with the call's third and fourth arguments
//                        (which of the room's entrances, it seems)
//   unlock_chapters      set every bit of the save's scenes reached (the Chapters menu's)
//   dump_scenes          list the game's scene table (D_80087430): index, room, name
//   dump_ram <file>      write the game's 8 MB of RAM (big-endian words) to a file, from the game's frame
//   pokef <hex addr> <float>       write a float
//   hold8 <hex addr> <hex value>   write a byte every game frame from now on (e.g. health)
//   log <text>           a marker in the log
// It also logs, every 100 ms: cutscenes starting and ending (by the skip hook's
// calls), the room, and the SDL audio queue's length and the process's memory.

// The skip hook is wrapped, to log each call of the game's skip check.
#define conker_skip_cutscene_result conker_skip_cutscene_result_ios
#include "conker_ios_game.cpp"
#undef conker_skip_cutscene_result

namespace {
    std::atomic<int64_t> skip_check_last{ 0 };
    std::atomic<int64_t> skip_check_max_gap{ 0 };
    std::atomic<uint32_t> skip_check_calls{ 0 };
}

extern "C" void conker_skip_cutscene_result(uint8_t* rdram, recomp_context* ctx) {
    const int64_t t = now_ms();
    const int64_t last = skip_check_last.exchange(t);
    if (last != 0 && t - last < 2000) {
        skip_check_max_gap = std::max(skip_check_max_gap.load(), t - last);
    }
    skip_check_calls++;
    if (std::getenv("CONKER_RIG_LOG_SKIP_CHECKS")) {
        std::fprintf(stderr, "[rig] skip check: slot %d, v0 %d, %lld ms since the last\n", (int)ctx->r4,
            (int)ctx->r2, (long long)(last ? t - last : -1));
    }
    conker_skip_cutscene_result_ios(rdram, ctx);
}

#include <SDL.h>

#include <cstdlib>
#include <cstring>
#include <mutex>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

uint64_t conker_ios_game_frames() {
    return 0;
}

namespace {
    struct Step {
        int64_t at_ms;
        std::string action;
        std::vector<std::string> args;
    };

    long resident_kib() {
        std::ifstream status("/proc/self/status");
        std::string line;
        while (std::getline(status, line)) {
            if (line.rfind("VmRSS:", 0) == 0) {
                return std::atol(line.c_str() + 6);
            }
        }
        return -1;
    }

    // SDL numbers opened devices from 2 (1 is SDL_OpenAudio's); the host opens one at a time.
    void set_audio_paused(bool paused) {
        for (SDL_AudioDeviceID id = 1; id < 16; id++) {
            if (SDL_GetAudioDeviceStatus(id) != SDL_AUDIO_STOPPED) {
                SDL_PauseAudioDevice(id, paused ? 1 : 0);
            }
        }
    }

    uint32_t queued_frames() {
        uint32_t frames = 0;
        for (SDL_AudioDeviceID id = 1; id < 16; id++) {
            if (SDL_GetAudioDeviceStatus(id) != SDL_AUDIO_STOPPED) {
                frames += SDL_GetQueuedAudioSize(id) / (2 * sizeof(float));
            }
        }
        return frames;
    }

    std::atomic<int32_t> pending_warp{ -1 };
    std::atomic<int32_t> pending_warp_r6{ 0 }, pending_warp_r7{ 0 };
    std::atomic<bool> pending_unlock{ false };
    std::atomic<bool> pending_dump{ false };
    std::mutex rig_mutex;
    std::string pending_ram_dump;
    std::vector<std::pair<int32_t, int8_t>> held_bytes;

    std::string read_string(uint8_t* rdram, uint32_t address) {
        std::string text;
        if (address < 0x80000000 || address >= 0x80800000) {
            return text;
        }
        for (int i = 0; i < 48; i++) {
            const char c = (char)MEM_BU(0, (int32_t)(address + i));
            if (c == 0) {
                break;
            }
            text += c;
        }
        return text;
    }

    void run_script() {
        std::vector<Step> steps;
        if (const char* path = std::getenv("CONKER_RIG_SCRIPT")) {
            std::ifstream file(path);
            std::string line;
            while (std::getline(file, line)) {
                if (line.empty() || line[0] == '#') {
                    continue;
                }
                std::istringstream words(line);
                Step step;
                words >> step.at_ms >> step.action;
                std::string word;
                while (words >> word) {
                    step.args.push_back(word);
                }
                steps.push_back(step);
            }
        }
        const int64_t start = now_ms();
        size_t next = 0;
        int64_t release_buttons_at = 0, release_stick_at = 0;
        uint16_t held = 0;
        float stick_x = 0.0f, stick_y = 0.0f;
        bool was_cutscene = false;
        int64_t last_status = 0;
        uint32_t max_queued = 0;
        while (true) {
            const int64_t t = now_ms() - start;
            while (next < steps.size() && steps[next].at_ms <= t) {
                const Step& s = steps[next++];
                const auto arg = [&](size_t i) { return i < s.args.size() ? s.args[i] : std::string("0"); };
                if (s.action == "tap") {
                    conker::ios::request_skip();
                } else if (s.action == "tap_if_cutscene") {
                    if (conker::ios::cutscene_playing()) {
                        conker::ios::request_skip();
                    }
                } else if (s.action == "buttons") {
                    held = (uint16_t)std::stoul(arg(0), nullptr, 16);
                    release_buttons_at = t + std::stol(arg(1));
                } else if (s.action == "stick") {
                    stick_x = std::stof(arg(0));
                    stick_y = std::stof(arg(1));
                    release_stick_at = t + std::stol(arg(2));
                } else if (s.action == "pause_audio") {
                    set_audio_paused(true);
                } else if (s.action == "resume_audio") {
                    set_audio_paused(false);
                } else if (s.action == "warp") {
                    pending_warp_r6 = 0;
                    pending_warp_r7 = 0;
                    pending_warp = (int32_t)std::stoul(arg(0), nullptr, 16);
                } else if (s.action == "warp_entry") {
                    pending_warp_r6 = (int32_t)std::stol(arg(1), nullptr, 0);
                    pending_warp_r7 = (int32_t)std::stol(arg(2), nullptr, 0);
                    pending_warp = (int32_t)std::stoul(arg(0), nullptr, 16);
                } else if (s.action == "unlock_chapters") {
                    pending_unlock = true;
                } else if (s.action == "dump_scenes") {
                    pending_dump = true;
                } else if (s.action == "dump_ram") {
                    std::lock_guard lock{ rig_mutex };
                    pending_ram_dump = arg(0);
                } else if (s.action == "hold8") {
                    std::lock_guard lock{ rig_mutex };
                    held_bytes.emplace_back((int32_t)std::stoul(arg(0), nullptr, 16), (int8_t)std::stoul(arg(1), nullptr, 16));
                } else if (s.action == "pokef") {
                    if (uint8_t* rdram = game_rdram.load()) {
                        const float value = std::stof(arg(1));
                        int32_t bits;
                        std::memcpy(&bits, &value, sizeof(bits));
                        MEM_W(0, (int32_t)std::stoul(arg(0), nullptr, 16)) = bits;
                    }
                } else if (s.action == "poke8" || s.action == "poke32") {
                    if (uint8_t* rdram = game_rdram.load()) {
                        const int32_t address = (int32_t)std::stoul(arg(0), nullptr, 16);
                        const uint32_t value = (uint32_t)std::stoul(arg(1), nullptr, 16);
                        if (s.action == "poke8") {
                            MEM_B(0, address) = (int8_t)value;
                        } else {
                            MEM_W(0, address) = (int32_t)value;
                        }
                    }
                }
                std::fprintf(stderr, "[rig] %lld ms: %s", (long long)t, s.action.c_str());
                for (const std::string& a : s.args) {
                    std::fprintf(stderr, " %s", a.c_str());
                }
                std::fprintf(stderr, "\n");
            }
            if (release_buttons_at != 0 && t >= release_buttons_at) {
                held = 0;
                release_buttons_at = 0;
            }
            if (release_stick_at != 0 && t >= release_stick_at) {
                stick_x = stick_y = 0.0f;
                release_stick_at = 0;
            }
            conker::ios::set_touch_input(held, stick_x, stick_y);

            uint8_t* rdram = game_rdram.load();
            const uint32_t room = rdram ? (uint32_t)MEM_W(0, current_room) : 0xFFFFFFFF;
            const bool cutscene = conker::ios::cutscene_playing();
            if (cutscene != was_cutscene) {
                std::fprintf(stderr, "[rig] %lld ms: cutscene %s (room %02X, cutscene id %02X)\n", (long long)t,
                    cutscene ? "playing" : "over", room, rdram ? (uint32_t)(uint8_t)MEM_BU(0, (int32_t)0x800C35E8) : 0);
                was_cutscene = cutscene;
            }
            static int64_t last_position = 0;
            if (rdram != nullptr && std::getenv("CONKER_RIG_LOG_POSITION") && t - last_position >= 250) {
                // Conker's position (x, y, z), found by diffing RAM while he walked in the Great Mighty Poo's room.
                float p[3];
                for (int i = 0; i < 3; i++) {
                    const int32_t bits = MEM_W(i * 4, (int32_t)0x800CC2E4);
                    std::memcpy(&p[i], &bits, sizeof(float));
                }
                std::fprintf(stderr, "[rig] %lld ms: position %.0f %.0f %.0f\n", (long long)t, p[0], p[1], p[2]);
                last_position = t;
            }
            const uint32_t queued = queued_frames();
            max_queued = std::max(max_queued, queued);
            if (t - last_status >= 1000) {
                std::fprintf(stderr, "[rig] %lld ms: room %02X, audio queue %u frames (max %u), rss %ld KiB, skip checks %u (max gap %lld ms)\n",
                    (long long)t, room, queued, max_queued, resident_kib(), skip_check_calls.exchange(0),
                    (long long)skip_check_max_gap.exchange(0));
                max_queued = 0;
                last_status = t;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }

    }

// From CBFD-Recompiled's conker_frame_dl_begin (widescreen.cpp), once per game frame.
extern "C" void conker_rig_frame(uint8_t* rdram, recomp_context* ctx) {
    if (game_rdram.load() == nullptr) {
        game_rdram = rdram;
    }
    {
        std::lock_guard lock{ rig_mutex };
        for (const auto& [address, value] : held_bytes) {
            MEM_B(0, address) = value;
        }
        if (!pending_ram_dump.empty()) {
            std::ofstream out(pending_ram_dump, std::ios::binary);
            for (int32_t offset = 0; offset < 0x800000; offset += 4) {
                const uint32_t word = (uint32_t)MEM_W(offset, (int32_t)0x80000000);
                const uint8_t bytes[4] = { (uint8_t)(word >> 24), (uint8_t)(word >> 16), (uint8_t)(word >> 8), (uint8_t)word };
                out.write((const char*)bytes, 4);
            }
            std::fprintf(stderr, "[rig] RAM written to %s\n", pending_ram_dump.c_str());
            pending_ram_dump.clear();
        }
    }
    if (pending_dump.exchange(false)) {
        for (uint32_t i = 0; i < 0xCC; i++) {
            const int32_t entry = (int32_t)(0x80087430 + i * 20);
            const uint32_t name = (uint32_t)MEM_W(0, entry);
            const uint32_t room = ((uint32_t)MEM_W(8, entry)) >> 24;
            std::fprintf(stderr, "[rig] scene %02X: room %02X, words %08X %08X %08X %08X, %s\n", i, room,
                (uint32_t)MEM_W(4, entry), (uint32_t)MEM_W(8, entry), (uint32_t)MEM_W(12, entry),
                (uint32_t)MEM_W(16, entry), read_string(rdram, name).c_str());
        }
    }
    if (pending_unlock.exchange(false)) {
        const uint32_t bits = (uint32_t)MEM_W(0, (int32_t)0x800D2E4C);
        if (bits >= 0x80000000 && bits < 0x807FFFE0) {
            for (uint32_t i = 0; i < 0xCC / 8 + 1; i++) {
                MEM_B((int32_t)i, (int32_t)bits) = (int8_t)0xFF;
            }
            std::fprintf(stderr, "[rig] scenes reached: all set at %08X\n", bits);
        }
    }
    const int32_t warp = pending_warp.exchange(-1);
    if (warp >= 0) {
        recomp_context saved = *ctx;
        const int32_t saved_arg = MEM_W(0x10, ctx->r29);
        ctx->r4 = 6;
        ctx->r5 = warp;
        ctx->r6 = pending_warp_r6.load();
        ctx->r7 = pending_warp_r7.load();
        MEM_W(0x10, ctx->r29) = 1;
        func_1501C730(rdram, ctx);
        MEM_W(0x10, saved.r29) = saved_arg;
        *ctx = saved;
        std::fprintf(stderr, "[rig] warp to room %02X asked (entry %d %d)\n", warp, pending_warp_r6.load(), pending_warp_r7.load());
    }
}

namespace {
    struct Start {
        Start() {
            std::thread(run_script).detach();
        }
    } start_rig;
}
