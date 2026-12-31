/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "../model/counter.h"
#include <arc_clock_surface.h>
#include <mooncake_ui/render/canvas.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <array>
#include <cstdint>
#include <vector>

namespace view {

class CounterView {
public:
    explicit CounterView(model::Counter& counter);
    void update();

private:
    enum class Target { None, StepDown, StepValue, StepUp, Reset, Cancel, Confirm };

    static constexpr int16_t StripRows      = 16;
    static constexpr size_t CommandCapacity = 24;

    model::Counter& _counter;
    bool _needs_frame         = true;
    int _minute               = 0;
    uint32_t _last_clock_poll = 0;

    // Set while a press must not count: both buttons are down, or one was already down when the app opened.
    bool _ignore_buttons   = true;
    bool _touch_down       = false;
    bool _wait_for_release = true;
    Target _touch_target   = Target::None;
    bool _touch_inside     = false;
    bool _confirm_reset    = false;

    const mcui::render::DisplayCaps _caps;
    std::vector<uint16_t> _strip;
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
    void setConfirmReset(bool visible);
    void drawControls(mcui::render::Canvas& canvas) const;
    void drawConfirm(mcui::render::Canvas& canvas, const mcui::render::Rect& screen) const;
    bool pressed(Target target) const;
    void render();
};

}  // namespace view
