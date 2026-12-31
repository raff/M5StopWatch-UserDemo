/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>
#include <mooncake_ui/kit/builder.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <vector>

namespace view {

// Hour, minute and second wheels with a start button.
class CountdownSetupView {
public:
    explicit CountdownSetupView(uint32_t seconds);
    // Returns true when the countdown should start.
    bool update();
    uint32_t seconds() const;

private:
    static constexpr int StripRows           = 16;
    static constexpr size_t CommandCount     = 40;
    static constexpr size_t HitCount         = 5;
    static constexpr int16_t RollerRowHeight = 46;

    bool render(const mcui::core::InputEvent* input, const mcui::core::GestureEvent* gesture, uint32_t dt);
    void settleRollers();
    void resetPointer();
    static void drawButton(mcui::render::Canvas& canvas, mcui::core::WidgetId id, const mcui::render::Rect& rect,
                           const mcui::kit::ButtonProps&, const mcui::core::ClickableResult&, const mcui::kit::Theme&,
                           void*);
    static void drawRoller(mcui::render::Canvas& canvas, mcui::core::WidgetId id, const mcui::render::Rect& rect,
                           const mcui::kit::RollerProps&, const mcui::kit::RollerResult&, const mcui::kit::Theme&,
                           void*);

    const mcui::render::DisplayCaps _caps;
    const mcui::render::Rect _screen;
    mcui::core::GestureRecognizer _gesture;
    mcui::render::Point _position{};
    bool _touch_down       = false;
    bool _wait_for_release = true;
    bool _needs_frame      = true;
    // Set while a press must not start: both buttons are down, or one was already down when the view opened.
    bool _ignore_buttons = true;
    uint32_t _last_frame = 0;
    uint32_t _frame      = 0;
    std::array<int, 3> _values{};
    std::array<mcui::kit::RollerState, 3> _rollers{};
    std::array<mcui::core::WidgetStateSlot, HitCount> _slots{};
    mcui::core::UiStateStore _state;
    std::array<std::array<mcui::core::HitEntry, HitCount>, 2> _hit_storage{};
    std::array<mcui::core::HitRegistry, 2> _hits;
    unsigned _active_hits = 0;
    std::vector<uint16_t> _strip;
    std::array<mcui::render::DrawCmd, CommandCount> _commands{};
    std::array<mcui::render::DrawCmd, CommandCount> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
};

}  // namespace view
