#include "bladeball.h"
#include <settings.h>
#include <game/game.h>
#include <cache/cache.h>
#include <sdk/sdk.h>
#include <sdk/math/math.h>
#include <Offsets/Offsets.hpp>
#include <memory/memory.h>
#include <imgui/imgui.h>
#include <Windows.h>
#include <chrono>
#include <string>
#include <algorithm>
#include <cctype>
#include <thread>
#include <cmath>

namespace bladeball
{
    static std::thread s_thread;
    static bool        s_run = false;
    static bool        s_ball_in = false;
    static bool        s_just_now = false;

    static auto s_last_time = std::chrono::steady_clock::now();
    static auto s_last_done = std::chrono::steady_clock::now();

    static rbx::instance_t get_workspace()
    {
        if (game::workspace.address)
            return game::workspace;
        return game::datamodel.find_first_child_by_class("Workspace");
    }

    static math::vector3 get_hrp_pos()
    {
        try {
            std::uint64_t part_addr = 0;
            {
                std::lock_guard<std::mutex> lock(cache::mtx);
                auto it = cache::cached_local_player.parts.find("HumanoidRootPart");
                if (it == cache::cached_local_player.parts.end()) return {};
                part_addr = it->second.address;
            }
            if (!part_addr) return {};
            rbx::part_t part{ part_addr };
            return part.get_primitive().get_position();
        }
        catch (...) { return {}; }
    }

    static std::uint64_t get_char_addr()
    {
        try {
            std::lock_guard<std::mutex> lock(cache::mtx);
            if (!cache::cached_local_player.instance.address) return 0;
            rbx::player_t lp{ cache::cached_local_player.instance.address };
            return lp.get_model_instance().address;
        }
        catch (...) { return 0; }
    }

    static std::vector<rbx::instance_t> get_balls()
    {
        std::vector<rbx::instance_t> out;
        try {
            rbx::instance_t ws = get_workspace();
            if (!ws.address) return out;

            auto bf = ws.find_first_child("Balls");
            if (bf.address) {
                out = bf.get_children();
                if (!out.empty()) return out;
            }

            for (auto& ch : ws.get_children()) {
                if (!ch.address) continue;
                std::string nm = ch.get_name();
                if (nm.empty()) continue;
                if (std::all_of(nm.begin(), nm.end(), ::isdigit)) {
                    try {
                        int n = std::stoi(nm);
                        if (n >= 1 && n <= 99999) out.push_back(ch);
                    }
                    catch (...) {}
                }
            }
        }
        catch (...) {}
        return out;
    }

    static bool is_targeting(rbx::instance_t& ball, std::uint64_t char_addr)
    {
        if (!char_addr) return true;
        try {
            auto tgt = ball.find_first_child("Target");
            if (!tgt.address) return true;
            std::uint64_t ref = memory->read<std::uint64_t>(tgt.address + Offsets::Misc::Value);
            return (ref == char_addr);
        }
        catch (...) { return true; }
    }

    static void do_click()
    {
        INPUT i{};
        i.type = INPUT_MOUSE;
        i.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        SendInput(1, &i, sizeof(INPUT));
        i.mi.dwFlags = MOUSEEVENTF_LEFTUP;
        SendInput(1, &i, sizeof(INPUT));
    }

    static void press_f()
    {
        INPUT i{};
        i.type = INPUT_KEYBOARD;
        i.ki.wVk = 0x46;
        i.ki.dwFlags = 0;
        SendInput(1, &i, sizeof(INPUT));
        i.ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(1, &i, sizeof(INPUT));
    }

    static void rapid(int cnt)
    {
        for (int i = 0; i < cnt; i++) {
            do_click();
            press_f();
            if (i < cnt - 1)
                std::this_thread::sleep_for(std::chrono::microseconds(500));
        }
        auto t = std::chrono::steady_clock::now();
        s_last_time = s_last_done = t;
        s_just_now = false;
    }

    static float closest_ball_dist(const math::vector3& ppos, float base, std::uint64_t char_addr)
    {
        float close = -1.f;
        for (auto& b : get_balls()) {
            if (!b.address) continue;
            try {
                rbx::part_t part{ b.address };
                math::vector3 bpos = part.get_primitive().get_position();
                if (!bpos.x && !bpos.y && !bpos.z) continue;

                float td = ppos.distance(bpos);

                if (td <= base && is_targeting(b, char_addr)) {
                    if (close < 0.f || td < close)
                        close = td;
                }
            }
            catch (...) {}
        }
        return close;
    }

    static void worker()
    {
        while (s_run) {
            if (!settings::bladeball::autoparry) {
                s_ball_in = false; s_just_now = false;
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                continue;
            }

            math::vector3 ppos = get_hrp_pos();
            if (!ppos.x && !ppos.y && !ppos.z) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                continue;
            }

            float base = settings::bladeball::test_mode ? 80.f : settings::bladeball::parry_distance;
            std::uint64_t char_addr = get_char_addr();
            float dst = closest_ball_dist(ppos, base, char_addr);
            bool  in = (dst >= 0.f);
            bool  very = (dst >= 0.f && dst <= 8.f);
            bool  intense = (dst >= 0.f && dst <= 5.f);

            auto  t = std::chrono::steady_clock::now();
            auto  since_last = std::chrono::duration_cast<std::chrono::milliseconds>(t - s_last_done).count();

            if (settings::bladeball::clash_mode) {
                s_just_now = false;
                if (in && !s_ball_in) {
                    if (intense) { rapid(4); }
                    else { do_click(); press_f(); s_last_done = t; }
                }
                if (in && intense && since_last >= 3) rapid(2);
            }
            else {
                if (s_just_now && since_last >= 80) s_just_now = false;

                if (!s_just_now && in) {

                    do_click();
                    s_last_done = t;
                    s_just_now = true;
                }
            }

            s_ball_in = in;
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
    }

    void start()
    {
        if (!s_run) {
            s_run = true;
            s_thread = std::thread(worker);
        }
    }

    void stop()
    {
        if (s_run) {
            s_run = false;
            if (s_thread.joinable()) s_thread.join();
        }
    }

    void update()
    {
        if (settings::bladeball::autoparry && !s_run)      start();
        else if (!settings::bladeball::autoparry && s_run) stop();
    }

    void render_esp()
    {
        try {
            math::vector3 ppos = get_hrp_pos();
            if (!ppos.x && !ppos.y && !ppos.z) return;
            if (!game::visengine.address) return;

            math::vector2 dims = game::visengine.get_dimensions();
            math::matrix4 vm = game::visengine.get_viewmatrix();

            float base = settings::bladeball::test_mode ? 80.f : settings::bladeball::parry_distance;
            ImDrawList* dl = ImGui::GetBackgroundDrawList();

            if (settings::bladeball::draw_parry_dist) {
                constexpr int SEGS = 64;
                ImVec2 pts[SEGS + 1];
                int valid_pts = 0;
                bool all_valid = true;

                for (int i = 0; i <= SEGS; i++) {
                    float angle = (float)i / (float)SEGS * 6.28318530718f;
                    math::vector3 wp{
                        ppos.x + base * std::cos(angle),
                        ppos.y,
                        ppos.z + base * std::sin(angle)
                    };
                    math::vector2 sp{};
                    if (game::visengine.world_to_screen(wp, sp, dims, vm)) {
                        pts[valid_pts++] = { sp.x, sp.y };
                    }
                    else {
                        all_valid = false;
                    }
                }

                if (valid_pts > 1) {
                    ImU32 col = IM_COL32(
                        (int)(settings::bladeball::parry_dist_color[0] * 255.f),
                        (int)(settings::bladeball::parry_dist_color[1] * 255.f),
                        (int)(settings::bladeball::parry_dist_color[2] * 255.f),
                        (int)(settings::bladeball::parry_dist_color[3] * 255.f)
                    );
                    dl->AddPolyline(pts, valid_pts, col, all_valid ? ImDrawFlags_Closed : ImDrawFlags_None, 1.5f);
                }
            }

            if (!settings::bladeball::esp_lines) return;

            math::vector2 pscreen{};
            if (!game::visengine.world_to_screen(ppos, pscreen, dims, vm)) return;

            ImU32 line_col = IM_COL32(
                (int)(settings::bladeball::esp_lines_color[0] * 255.f),
                (int)(settings::bladeball::esp_lines_color[1] * 255.f),
                (int)(settings::bladeball::esp_lines_color[2] * 255.f),
                (int)(settings::bladeball::esp_lines_color[3] * 255.f)
            );

            for (auto& b : get_balls()) {
                if (!b.address) continue;
                try {
                    rbx::part_t part{ b.address };
                    math::vector3 bpos = part.get_primitive().get_position();
                    if (!bpos.x && !bpos.y && !bpos.z) continue;

                    math::vector2 bscreen{};
                    if (!game::visengine.world_to_screen(bpos, bscreen, dims, vm)) continue;

                    dl->AddLine({ pscreen.x, pscreen.y }, { bscreen.x, bscreen.y }, line_col, 2.f);
                }
                catch (...) {}
            }
        }
        catch (...) {}
    }
}