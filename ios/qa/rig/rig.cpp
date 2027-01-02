// The QA rig's hooks into CBFD-Recompiled's host, for Linux only (ios/qa/rig/README.md): an input
// script read from CONKER_RIG_SCRIPT and run one step per game frame, room warps, save state requests,
// and a memory log (CONKER_RIG_MEMLOG) sampled on a thread of its own. Nothing here is in the iOS app.

#include <atomic>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <malloc.h>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

#include "recomp.h"
#include "ultramodern/ultramodern.hpp"

#include "conker_ios_game.h"

extern "C" void func_1501C730(uint8_t* rdram, recomp_context* ctx);
// save_states.cpp (the rig's patch): asks for a save or a load of a slot, as F5 or F7 would.
void conker_rig_state_request(bool save, int slot);
// fps_counter.cpp (patches/cbfd/0001): game frames so far.
uint64_t conker_ios_game_frames();

// ASan's own count of the heap in use, when the rig is built with it.
extern "C" size_t __sanitizer_get_current_allocated_bytes() __attribute__((weak));
extern "C" size_t __sanitizer_get_heap_size() __attribute__((weak));
// LeakSanitizer's check, now: reports memory nothing points to any more (the ASan build only).
extern "C" int __lsan_do_recoverable_leak_check() __attribute__((weak));

namespace {
    using clock = std::chrono::steady_clock;
    const clock::time_point started = clock::now();

    constexpr int32_t current_room = (int32_t)0x800BE9F0;
    constexpr int32_t room_timer = (int32_t)0x800E0A90;

    double elapsed() {
        return std::chrono::duration<double>(clock::now() - started).count();
    }

    struct Step {
        std::string op;
        std::vector<std::string> args;
        int line = 0;
    };

    std::vector<Step> steps;
    size_t pc = 0;
    // The step in progress: frames left of a wait or a press.
    int64_t frames_left = -1;
    double wait_until = 0.0;
    // repeat: where each loop starts and how many times it has left.
    std::vector<std::pair<size_t, int64_t>> loops;

    std::atomic<uint32_t> room{ 0xFFFFFFFF };
    std::atomic<uint64_t> frames{ 0 };
    std::mutex mark_mutex;
    std::string pending_mark;

    uint16_t buttons_from(const std::string& text) {
        static const std::pair<const char*, uint16_t> names[] = {
            { "A", 0x8000 }, { "B", 0x4000 }, { "Z", 0x2000 }, { "START", 0x1000 },
            { "DU", 0x0800 }, { "DD", 0x0400 }, { "DL", 0x0200 }, { "DR", 0x0100 },
            { "L", 0x0020 }, { "R", 0x0010 }, { "CU", 0x0008 }, { "CD", 0x0004 }, { "CL", 0x0002 }, { "CR", 0x0001 },
        };
        uint16_t buttons = 0;
        std::stringstream parts(text);
        std::string part;
        while (std::getline(parts, part, '+')) {
            for (const auto& [name, bit] : names) {
                if (part == name) {
                    buttons |= bit;
                }
            }
        }
        return buttons;
    }

    void load_script() {
        const char* path = std::getenv("CONKER_RIG_SCRIPT");
        if (path == nullptr || *path == '\0') {
            return;
        }
        std::ifstream file(path);
        if (!file) {
            std::fprintf(stderr, "[rig] can't open the script %s\n", path);
            return;
        }
        std::string text;
        int line = 0;
        while (std::getline(file, text)) {
            line++;
            const size_t hash = text.find('#');
            if (hash != std::string::npos) {
                text.resize(hash);
            }
            std::stringstream words(text);
            Step step;
            step.line = line;
            if (!(words >> step.op)) {
                continue;
            }
            std::string arg;
            while (words >> arg) {
                step.args.push_back(arg);
            }
            steps.push_back(step);
        }
        std::fprintf(stderr, "[rig] script %s: %zu steps\n", path, steps.size());
    }

    long arg_int(const Step& step, size_t i, long fallback) {
        return i < step.args.size() ? std::strtol(step.args[i].c_str(), nullptr, 0) : fallback;
    }

    void mark(const std::string& text) {
        std::fprintf(stderr, "[rig] %.1fs frame %llu room %02X: %s\n", elapsed(), (unsigned long long)frames.load(),
            room.load(), text.c_str());
        std::lock_guard lock{mark_mutex};
        pending_mark += pending_mark.empty() ? text : "; " + text;
    }

    // func_1501C730(6, scene, 0, 0, 1): the game's own request for a scene, as Skip Intro makes it
    // (ios/app/conker_ios_game.cpp), from a hook with the registers saved and put back.
    void warp(uint8_t* rdram, recomp_context* ctx, uint32_t scene) {
        recomp_context saved = *ctx;
        const int32_t saved_arg = MEM_W(0x10, ctx->r29);
        ctx->r4 = 6;
        ctx->r5 = (int32_t)scene;
        ctx->r6 = 0;
        ctx->r7 = 0;
        MEM_W(0x10, ctx->r29) = 1;
        func_1501C730(rdram, ctx);
        MEM_W(0x10, saved.r29) = saved_arg;
        *ctx = saved;
    }

    // One game frame of the script: runs steps until one has to wait.
    void run_script(uint8_t* rdram, recomp_context* ctx) {
        for (int budget = 0; budget < 64 && pc < steps.size(); budget++) {
            const Step& step = steps[pc];
            const std::string& op = step.op;
            if (op == "wait" || op == "press" || op == "stick" || op == "hold") {
                if (frames_left < 0) {
                    frames_left = arg_int(step, op == "wait" ? 0 : op == "stick" ? 2 : 1, 1);
                    if (op == "press") {
                        conker::ios::set_touch_input(buttons_from(step.args.empty() ? "" : step.args[0]), 0.0f, 0.0f);
                    }
                    else if (op == "stick") {
                        conker::ios::set_touch_input(0, std::strtof(step.args[0].c_str(), nullptr),
                            std::strtof(step.args[1].c_str(), nullptr));
                    }
                    else if (op == "hold") {
                        // hold BUTTONS FRAMES X Y: buttons and the stick together.
                        conker::ios::set_touch_input(buttons_from(step.args[0]),
                            step.args.size() > 2 ? std::strtof(step.args[2].c_str(), nullptr) : 0.0f,
                            step.args.size() > 3 ? std::strtof(step.args[3].c_str(), nullptr) : 0.0f);
                    }
                }
                if (frames_left-- > 0) {
                    return;
                }
                frames_left = -1;
                if (op != "wait") {
                    conker::ios::set_touch_input(0, 0.0f, 0.0f);
                }
            }
            else if (op == "sleep") {
                // sleep SECONDS: wall time, for waits that don't depend on the game's pace.
                if (wait_until == 0.0) {
                    wait_until = elapsed() + std::strtod(step.args.at(0).c_str(), nullptr);
                }
                if (elapsed() < wait_until) {
                    return;
                }
                wait_until = 0.0;
            }
            else if (op == "wait_room") {
                // wait_room SCENE [FRAMES]: until that scene is in play and has run a few frames, or gives up.
                if (frames_left < 0) {
                    frames_left = arg_int(step, 1, 3600);
                }
                const bool there = (uint32_t)MEM_W(0, current_room) == (uint32_t)arg_int(step, 0, 0) &&
                    MEM_W(0, room_timer) > 2;
                if (!there && frames_left-- > 0) {
                    return;
                }
                if (!there) {
                    mark("wait_room " + step.args[0] + " gave up (line " + std::to_string(step.line) + ")");
                }
                frames_left = -1;
            }
            else if (op == "warp") {
                warp(rdram, ctx, (uint32_t)arg_int(step, 0, 0));
                mark("warp " + step.args.at(0));
            }
            else if (op == "save_state" || op == "load_state") {
                conker_rig_state_request(op == "save_state", (int)arg_int(step, 0, 1));
                mark(op + " " + std::to_string(arg_int(step, 0, 1)));
            }
            else if (op == "poke8" || op == "poke32") {
                const int32_t address = (int32_t)(uint32_t)std::strtoul(step.args.at(0).c_str(), nullptr, 0);
                const uint32_t value = (uint32_t)std::strtoul(step.args.at(1).c_str(), nullptr, 0);
                if (op == "poke8") {
                    MEM_B(0, address) = (int8_t)value;
                }
                else {
                    MEM_W(0, address) = (int32_t)value;
                }
            }
            else if (op == "unlock_chapters") {
                // Every scene's bit in the save's bitfield (the pointer at D_800D2E4C, a bit per entry of the
                // scene table D_80087430, local_achievements.cpp): the Chapters menu then lists them all. The
                // game keeps it when it next saves.
                const int32_t bits = MEM_W(0, (int32_t)0x800D2E4C);
                if (bits != 0) {
                    for (int32_t i = 0; i < (0xCC + 7) / 8; i++) {
                        MEM_B(i, bits) = (int8_t)0xFF;
                    }
                    mark("unlock_chapters");
                }
                else {
                    mark("unlock_chapters: no save loaded yet");
                }
            }
            else if (op == "dump_scenes") {
                // The scene table (D_80087430, 204 entries of 20 bytes): index, its four words after the name's
                // pointer, and its name, to stderr only.
                for (int32_t i = 0; i < 0xCC; i++) {
                    const int32_t entry = (int32_t)0x80087430 + i * 20;
                    const int32_t name = MEM_W(0, entry);
                    std::string text;
                    for (int32_t c = 0; name != 0 && c < 48; c++) {
                        const char ch = (char)MEM_BU(c, name);
                        if (ch == '\0') {
                            break;
                        }
                        text += ch;
                    }
                    std::fprintf(stderr, "[rig] scene %02X: %08X %08X %08X %08X, %s\n", i, (uint32_t)MEM_W(4, entry),
                        (uint32_t)MEM_W(8, entry), (uint32_t)MEM_W(12, entry), (uint32_t)MEM_W(16, entry), text.c_str());
                }
            }
            else if (op == "skip") {
                // A tap on the screen: the app's tap to skip the playing cutscene.
                conker::ios::request_skip();
            }
            else if (op == "poke8ptr") {
                // poke8ptr POINTER OFFSET V: a byte at OFFSET from the address stored at POINTER, if it's set.
                const int32_t pointer = MEM_W(0, (int32_t)(uint32_t)std::strtoul(step.args.at(0).c_str(), nullptr, 0));
                if (pointer != 0) {
                    MEM_B((int32_t)arg_int(step, 1, 0), pointer) = (int8_t)arg_int(step, 2, 0);
                }
            }
            else if (op == "leak_check") {
                if (__lsan_do_recoverable_leak_check != nullptr) {
                    const int leaks = __lsan_do_recoverable_leak_check();
                    mark(std::string("leak_check: ") + (leaks ? "leaks (see the asan log)" : "none"));
                }
                else {
                    mark("leak_check: not an ASan build");
                }
            }
            else if (op == "mark") {
                std::string text;
                for (const std::string& word : step.args) {
                    text += (text.empty() ? "" : " ") + word;
                }
                mark(text);
            }
            else if (op == "repeat") {
                loops.push_back({ pc + 1, arg_int(step, 0, 1) });
            }
            else if (op == "end") {
                if (!loops.empty() && --loops.back().second > 0) {
                    pc = loops.back().first;
                    continue;
                }
                if (!loops.empty()) {
                    loops.pop_back();
                }
            }
            else if (op == "quit") {
                mark("quit");
                // Not from the game's thread, which the quit waits for.
                std::thread([] { ultramodern::quit(); }).detach();
                pc = steps.size();
                return;
            }
            else {
                std::fprintf(stderr, "[rig] line %d: unknown step %s\n", step.line, op.c_str());
            }
            pc++;
        }
    }

    // --- The memory log ---

    long proc_status_kb(const char* key) {
        std::ifstream status("/proc/self/status");
        std::string line;
        const size_t length = std::strlen(key);
        while (std::getline(status, line)) {
            if (line.compare(0, length, key) == 0) {
                return std::strtol(line.c_str() + length, nullptr, 10);
            }
        }
        return -1;
    }

    std::atomic<uintptr_t> rdram_base{ 0 };

    // The resident part of the game's RDRAM (librecomp reserves 4 GiB for it), whose pages count in the
    // resident set as the game first touches them: every mapping within 4 GiB of its start.
    long rdram_rss_kb() {
        const uintptr_t base = rdram_base.load();
        if (base == 0) {
            return 0;
        }
        const uintptr_t end = base + (uintptr_t(1) << 32);
        std::ifstream smaps("/proc/self/smaps");
        std::string line;
        long total = 0;
        bool inside = false;
        while (std::getline(smaps, line)) {
            if (!line.empty() && std::isxdigit((unsigned char)line[0]) && line.find('-') != std::string::npos &&
                line.find(':') > line.find('-')) {
                const uintptr_t from = std::strtoull(line.c_str(), nullptr, 16);
                const uintptr_t to = std::strtoull(line.c_str() + line.find('-') + 1, nullptr, 16);
                inside = from < end && to > base;
            }
            else if (inside && line.compare(0, 4, "Rss:") == 0) {
                total += std::strtol(line.c_str() + 4, nullptr, 10);
            }
        }
        return total;
    }

    int open_fds() {
        int count = 0;
        if (DIR* dir = opendir("/proc/self/fd")) {
            while (readdir(dir) != nullptr) {
                count++;
            }
            closedir(dir);
        }
        return count - 2;
    }

    void memory_log(std::string path, int interval_ms) {
        FILE* file = std::fopen(path.c_str(), "w");
        if (file == nullptr) {
            std::fprintf(stderr, "[rig] can't write the memory log %s\n", path.c_str());
            return;
        }
        std::fprintf(file, "seconds,game_frames,room,rss_kb,rss_anon_kb,rdram_rss_kb,heap_in_use_kb,heap_mapped_kb,threads,fds,mark\n");
        while (true) {
            size_t in_use = 0, mapped = 0;
            if (__sanitizer_get_current_allocated_bytes != nullptr) {
                in_use = __sanitizer_get_current_allocated_bytes();
                mapped = __sanitizer_get_heap_size();
            }
            else {
                struct mallinfo2 info = mallinfo2();
                in_use = info.uordblks + info.hblkhd;
                mapped = info.arena + info.hblkhd;
            }
            std::string text;
            {
                std::lock_guard lock{mark_mutex};
                text.swap(pending_mark);
            }
            std::fprintf(file, "%.1f,%llu,%02X,%ld,%ld,%ld,%zu,%zu,%ld,%d,%s\n", elapsed(),
                (unsigned long long)frames.load(), room.load(), proc_status_kb("VmRSS:"), proc_status_kb("RssAnon:"),
                rdram_rss_kb(),
                in_use / 1024, mapped / 1024, proc_status_kb("Threads:"), open_fds(), text.c_str());
            std::fflush(file);
            std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
        }
    }

    struct Start {
        Start() {
            load_script();
            if (const char* path = std::getenv("CONKER_RIG_MEMLOG"); path != nullptr && *path != '\0') {
                const char* interval = std::getenv("CONKER_RIG_MEM_INTERVAL_MS");
                std::thread(memory_log, std::string(path), interval != nullptr ? std::atoi(interval) : 1000).detach();
            }
        }
    } start;
}

// widescreen.cpp's conker_frame_dl_begin (the rig's patch), on the game's thread as it starts a frame.
extern "C" void conker_rig_frame(uint8_t* rdram, recomp_context* ctx) {
    frames++;
    rdram_base = (uintptr_t)rdram;
    const uint32_t scene = (uint32_t)MEM_W(0, current_room);
    if (scene != room.load()) {
        room = scene;
        char text[64];
        std::snprintf(text, sizeof(text), "room %02X rss %ld MB", scene, proc_status_kb("VmRSS:") / 1024);
        mark(text);
    }
    run_script(rdram, ctx);
}

// main.cpp's headless input callback (the rig's patch): the script's buttons and stick for player 1.
bool conker_rig_get_input(int controller, uint16_t* buttons, float* x, float* y) {
    if (controller != 0) {
        return false;
    }
    return conker::ios::touch_input(buttons, x, y);
}
