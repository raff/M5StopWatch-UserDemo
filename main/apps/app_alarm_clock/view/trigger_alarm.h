/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "../model/alarm_clock.h"
#include <array>
#include <hal/hal.h>
#include <mooncake_ui/core/behaviors.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <mutex>
#include <string_view>
#include <vector>

namespace view {

class AlarmTriggerView {
public:
    explicit AlarmTriggerView(const model::AlarmClock::Time24& time);
    // label is shown below the time and has to outlive the view.
    explicit AlarmTriggerView(std::string_view time, const char* label = nullptr);
    bool update();

private:
    static constexpr int16_t StripRows = 16;
    static constexpr int CommandCount  = 6;

    void render();

    // Keeps apps that draw from their own task off the screen while this is shown.
    const std::lock_guard<std::mutex> _overlay{GetHAL().overlayMutex()};
    const mcui::render::DisplayCaps _caps;
    const mcui::render::Rect _button_bounds;
    std::array<char, 8> _time{};
    const char* const _label;
    mcui::core::WidgetStateSlot _button{};
    mcui::render::Point _position{};
    uint32_t _last_update     = 0;
    int _press_ms             = 0;
    bool _waiting_for_release = false;
    bool _touch_down          = false;

    std::vector<uint16_t> _strip;
    std::array<mcui::render::DrawCmd, CommandCount> _commands{};
    std::array<mcui::render::DrawCmd, CommandCount> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
};

}  // namespace view
