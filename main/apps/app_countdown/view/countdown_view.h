/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "../model/countdown.h"
#include "hourglass_surface.h"
#include <arc_clock_surface.h>
#include <array>
#include <cstdint>
#include <memory>
#include <mooncake_ui/render/canvas.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <vector>

namespace view {

// The running or paused countdown, as digits or as an hourglass.
class CountdownView {
public:
    // hourglass is changed when the user switches between the two.
    CountdownView(model::Countdown& countdown, bool& hourglass);
    void update();

private:
    enum class Target { None, Cancel, Pause, Switch, SwitchHint, PauseHint, Keep, Stop };

    static constexpr int16_t StripRows      = 16;
    static constexpr size_t CommandCapacity = 24;
    static constexpr int16_t DigitsWidth    = 490;
    static constexpr int16_t DigitsHeight   = 100;

    model::Countdown& _countdown;
    bool& _show_hourglass;
    std::unique_ptr<HourglassSurface> _hourglass;
    bool _needs_frame         = true;
    uint32_t _seconds         = UINT32_MAX;
    int _minute               = 0;
    uint32_t _last_clock_poll = 0;

    // Set while a press must not count: both buttons are down, or one was already down when the view opened.
    bool _ignore_buttons   = true;
    bool _touch_down       = false;
    bool _wait_for_release = true;
    Target _touch_target   = Target::None;
    bool _touch_inside     = false;
    bool _confirm_stop     = false;
    mcui::render::Point _touch_start{};
    mcui::render::Point _touch_last{};

    const mcui::render::DisplayCaps _caps;
    std::vector<uint16_t> _strip;
    std::vector<uint16_t> _digits;
    std::array<mcui::render::DrawCmd, CommandCapacity> _commands{};
    std::array<mcui::render::DrawCmd, CommandCapacity> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    ArcClockSurface _clock{mcui::render::Color::FromHex(0xffffff)};
    mcui::render::Compositor _compositor;

    mcui::render::Rect bounds(Target target) const;
    void updateButtons();
    void updateTouch();
    void activate(Target target);
    bool paused() const;
    bool pressed(Target target) const;
    void drawHint(mcui::render::Canvas& canvas, uint32_t id, Target target, const char* label,
                  mcui::render::Color color) const;
    void paintDigits(const char* text);
    void drawDigits(mcui::render::Canvas& canvas, const char* text);
    void drawConfirm(mcui::render::Canvas& canvas, const mcui::render::Rect& screen) const;
    void drawHourglass(mcui::render::Canvas& canvas, const char* text) const;
    void render();
};

}  // namespace view
