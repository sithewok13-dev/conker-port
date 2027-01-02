// A test driver for the Linux build of CBFD-Recompiled (QA only, never built into the app). It
// builds ios/app/conker_ios_game.cpp in, so the iOS hooks (Skip Intro, tap to skip) run as on the
// phone, and feeds the same entry points the touch controls use from commands appended to a file
// ($CONKER_RIG_CMD), one a line:
//   hold <buttons hex> <ms>     press N64 buttons (A 8000, B 4000, Z 2000, Start 1000, D-pad
//                               up 0800 down 0400 left 0200 right 0100, L 0020, R 0010, C-up 0008
//                               C-down 0004 C-left 0002 C-right 0001) for that long
//   stick <x> <y> <ms>          hold the stick (-1 to 1, up positive)
//   both <buttons> <x> <y> <ms> hold the stick, and press the buttons from halfway through (the
//                               game's menus point with the stick: a choice holds only while it's held)
//   tap                         a tap on the open screen (conker::ios::request_skip)
//   state                       print the room, cutscene and game frame
//   peek <address hex> <bytes>  print bytes of the game's memory
//   poke <address hex> <byte>   write a byte
//   warp <room hex> [a2 a3]     ask for a room with the game's own call (func_1501C730(6, room, a2,
//                               a3, 1), as Skip Intro asks for the bar), at the next game frame
//   scenes_all                  set every scene's reached bit (the Chapters menu's list)
// Each line's result goes to stdout with a "[rig]" prefix.

#include "conker_ios_game.cpp"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

namespace {
    // A warp asked for, done by the game thread at its next frame (rig_frame). -1: none.
    std::atomic<int32_t> warp_room{ -1 };
    std::atomic<int32_t> warp_a2{ 0 }, warp_a3{ 0 };

    uint8_t* rig_byte(uint32_t address) {
        uint8_t* rdram = game_rdram.load();
        if (rdram == nullptr || address < 0x80000000u || address >= 0x80800000u) {
            return nullptr;
        }
        return rdram + ((address - 0x80000000u) ^ 3);
    }

    uint32_t rig_word(uint32_t address) {
        uint32_t value = 0;
        for (int i = 0; i < 4; i++) {
            uint8_t* byte = rig_byte(address + i);
            value = (value << 8) | (byte != nullptr ? *byte : 0);
        }
        return value;
    }

    void rig_state() {
        uint8_t* cutscene = rig_byte(0x800C35E8);
        std::printf("[rig] room %02X timer %d cutscene %02X playing %d skip %d frames %llu\n", rig_word(0x800BE9F0),
            (int32_t)rig_word(0x800E0A90), cutscene != nullptr ? *cutscene : 0xFF, conker::ios::cutscene_playing() ? 1 : 0,
            (int)skip_state.load(), (unsigned long long)conker_ios_game_frames());
    }

    void rig_run(const std::string& line) {
        std::istringstream in(line);
        std::string cmd;
        in >> cmd;
        if (cmd == "hold") {
            std::string mask;
            int ms = 100;
            in >> mask >> ms;
            conker::ios::set_touch_input((uint16_t)std::stoul(mask, nullptr, 16), 0.0f, 0.0f);
            std::this_thread::sleep_for(std::chrono::milliseconds(ms));
            conker::ios::set_touch_input(0, 0.0f, 0.0f);
        }
        else if (cmd == "stick") {
            float x = 0, y = 0;
            int ms = 100;
            in >> x >> y >> ms;
            conker::ios::set_touch_input(0, x, y);
            std::this_thread::sleep_for(std::chrono::milliseconds(ms));
            conker::ios::set_touch_input(0, 0.0f, 0.0f);
        }
        else if (cmd == "both") {
            std::string mask;
            float x = 0, y = 0;
            int ms = 400;
            in >> mask >> x >> y >> ms;
            conker::ios::set_touch_input(0, x, y);
            std::this_thread::sleep_for(std::chrono::milliseconds(ms / 2));
            conker::ios::set_touch_input((uint16_t)std::stoul(mask, nullptr, 16), x, y);
            std::this_thread::sleep_for(std::chrono::milliseconds(ms / 2));
            conker::ios::set_touch_input(0, 0.0f, 0.0f);
        }
        else if (cmd == "tap") {
            conker::ios::request_skip();
            std::printf("[rig] tap (cutscene playing: %d)\n", conker::ios::cutscene_playing() ? 1 : 0);
        }
        else if (cmd == "state") {
            rig_state();
        }
        else if (cmd == "peek") {
            std::string address;
            int count = 4;
            in >> address >> count;
            const uint32_t base = (uint32_t)std::stoul(address, nullptr, 16);
            std::printf("[rig] %08X:", base);
            for (int i = 0; i < count; i++) {
                uint8_t* byte = rig_byte(base + i);
                std::printf(" %02X", byte != nullptr ? *byte : 0);
            }
            std::printf("\n");
        }
        else if (cmd == "poke") {
            std::string address, value;
            in >> address >> value;
            if (uint8_t* byte = rig_byte((uint32_t)std::stoul(address, nullptr, 16))) {
                *byte = (uint8_t)std::stoul(value, nullptr, 16);
            }
            std::printf("[rig] poked %s = %s\n", address.c_str(), value.c_str());
        }
        else if (cmd == "warp") {
            std::string room, a2 = "0", a3 = "0";
            in >> room >> a2 >> a3;
            warp_a2 = (int32_t)std::stol(a2, nullptr, 16);
            warp_a3 = (int32_t)std::stol(a3, nullptr, 16);
            warp_room = (int32_t)std::stol(room, nullptr, 16);
        }
        else if (cmd == "scenes_all") {
            const uint32_t pointer = rig_word(0x800D2E4C);
            for (uint32_t i = 0; i < 0xCC / 8 + 1; i++) {
                if (uint8_t* byte = rig_byte(pointer + i)) {
                    *byte = 0xFF;
                }
            }
            std::printf("[rig] every scene's bit set, at %08X\n", pointer);
        }
        else if (!cmd.empty()) {
            std::printf("[rig] unknown: %s\n", line.c_str());
        }
    }

    // Follows the command file as it grows, from its start.
    const bool rig_started = [] {
        const char* path = std::getenv("CONKER_RIG_CMD");
        if (path == nullptr) {
            return false;
        }
        std::thread([file = std::string(path)] {
            std::streamoff done = 0;
            std::string pending;
            for (;;) {
                std::ifstream in(file);
                in.seekg(done);
                std::string line;
                while (std::getline(in, line)) {
                    if (in.eof()) {
                        break; // A line still being written.
                    }
                    done = in.tellg();
                    rig_run(line);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        }).detach();
        return true;
    }();
}

// The game thread, at the start of each frame's display list (the rig's build calls this from
// widescreen.cpp's conker_frame_dl_begin).
extern "C" void rig_frame(uint8_t* rdram, recomp_context* ctx) {
    game_rdram = rdram;
    const int32_t room = warp_room.exchange(-1);
    if (room < 0) {
        return;
    }
    std::printf("[rig] warp to room %02X (%X, %X)\n", room, warp_a2.load(), warp_a3.load());
    recomp_context saved = *ctx;
    const int32_t saved_arg = MEM_W(0x10, ctx->r29);
    ctx->r4 = 6;
    ctx->r5 = room;
    ctx->r6 = warp_a2.load();
    ctx->r7 = warp_a3.load();
    MEM_W(0x10, ctx->r29) = 1;
    func_1501C730(rdram, ctx);
    MEM_W(0x10, saved.r29) = saved_arg;
    *ctx = saved;
}
