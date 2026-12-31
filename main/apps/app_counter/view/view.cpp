/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "counter_view.h"

#include <apps/common/dialog_panel.h>
#include <hal/hal.h>
#include <LauncherTitleFont.h>
#include <UiCommissioner108.h>
#include <UiMontserrat28.h>
#include <UiMontserrat36.h>
#include <cstdio>
#include <cstring>
#include <ctime>

namespace {

using namespace mcui::render;

constexpr auto Black         = Color::FromHex(0);
constexpr auto White         = Color::FromHex(0xffffff);
constexpr auto Muted         = Color::FromHex(0xa8a8a8);
constexpr auto Button        = Color::FromHex(0x4c4c4c);
constexpr auto ButtonPressed = Color::FromHex(0x2c2c2c);
constexpr auto Reset         = Color::FromHex(0xff9eab);
constexpr auto ResetPressed  = Color::FromHex(0xb06d76);
constexpr auto ResetText     = Color::FromHex(0x5c1a25);
constexpr auto UpColor       = Color::FromHex(0x9cf1b6);
constexpr auto DownColor     = Color::FromHex(0xb3cdff);

int clock_minute()
{
    const auto now = std::time(nullptr);
    std::tm time{};
    localtime_r(&now, &time);
    return time.tm_hour * 60 + time.tm_min;
}

void draw_centered(Canvas& canvas, uint32_t id, int x, int y, const char* text, const BitmapFont& font, Color color)
{
    const auto size = font.MeasureText(text, std::strlen(text));
    canvas.Text(id, {int16_t(x - size.width / 2), int16_t(y - font.line_height / 2)}, text, font, color);
}

Point center(const Rect& rect)
{
    return {int16_t(rect.x + rect.width / 2), int16_t(rect.y + rect.height / 2)};
}

}  // namespace

namespace view {

CounterView::CounterView(model::Counter& counter)
    : _counter(counter),
      _minute(clock_minute()),
      _last_clock_poll(GetHAL().millis()),
      _caps(GetHAL().getMooncakeDisplay().Caps()),
      _strip(size_t(_caps.width) * StripRows),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size()})
{
    render();
}

void CounterView::update()
{
    auto& hal = GetHAL();
    if (hal.refreshMooncakeFrameIfNeeded(_compositor)) {
        _touch_target     = Target::None;
        _touch_down       = false;
        _wait_for_release = true;
        _needs_frame      = true;
    }
    updateButtons();
    updateTouch();
    const auto now = hal.millis();
    if (now - _last_clock_poll >= 1000) {
        _last_clock_poll  = now;
        const auto minute = clock_minute();
        _needs_frame |= minute != _minute;
        _minute = minute;
    }
    if (_needs_frame) render();
}

void CounterView::updateButtons()
{
    auto& hal = GetHAL();
    // Count on release, however long the press was. Holding both buttons goes home and must not count.
    if (hal.btnA.isPressed() && hal.btnB.isPressed()) _ignore_buttons = true;
    if (!_ignore_buttons) {
        const bool down = hal.btnA.wasReleased();
        const bool up   = hal.btnB.wasReleased();
        if (down) _needs_frame |= _counter.stepDown();
        if (up) _needs_frame |= _counter.stepUp();
        // Keep counting if the reset dialog was opened by mistake.
        if (_confirm_reset && (down || up)) setConfirmReset(false);
    }
    if (hal.btnA.isReleased() && hal.btnB.isReleased()) _ignore_buttons = false;
}

void CounterView::updateTouch()
{
    const auto touch = GetHAL().getTouchPoint();
    if (_wait_for_release) {
        _wait_for_release = touch.num > 0;
        return;
    }
    const bool down = touch.num > 0;
    if (down) {
        const Rect point{int16_t(touch.x), int16_t(touch.y), 1, 1};
        if (!_touch_down) {
            _touch_target = Target::None;
            for (auto target : {Target::StepDown, Target::StepValue, Target::StepUp, Target::Reset, Target::Cancel,
                                Target::Confirm}) {
                const bool in_dialog = target == Target::Cancel || target == Target::Confirm;
                if (in_dialog != _confirm_reset) continue;
                if (bounds(target).Contains(point)) _touch_target = target;
            }
        }
        const bool inside = _touch_target != Target::None && bounds(_touch_target).Contains(point);
        _needs_frame |= inside != _touch_inside;
        _touch_inside = inside;
    } else if (_touch_down) {
        if (_touch_inside) {
            activate(_touch_target);
            _needs_frame = true;
        }
        _touch_inside = false;
        _touch_target = Target::None;
    }
    _touch_down = down;
}

void CounterView::activate(Target target)
{
    switch (target) {
        case Target::StepDown:
            _needs_frame |= _counter.changeStep(-1);
            break;
        case Target::StepValue:
            _needs_frame |= _counter.resetStep();
            break;
        case Target::StepUp:
            _needs_frame |= _counter.changeStep(1);
            break;
        case Target::Reset:
            if (_counter.count() > 0) setConfirmReset(true);
            break;
        case Target::Cancel:
            setConfirmReset(false);
            break;
        case Target::Confirm:
            _counter.reset();
            setConfirmReset(false);
            break;
        case Target::None:
            break;
    }
}

void CounterView::setConfirmReset(bool visible)
{
    _confirm_reset = visible;
    _touch_inside  = false;
    _touch_target  = Target::None;
    _needs_frame   = true;
}

Rect CounterView::bounds(Target target) const
{
    const int cx = _caps.width / 2;
    const int cy = _caps.height / 2;
    switch (target) {
        case Target::StepDown:
            return {int16_t(cx - 166), int16_t(cy + 42), 76, 76};
        case Target::StepValue:
            return {int16_t(cx - 82), int16_t(cy + 42), 164, 76};
        case Target::StepUp:
            return {int16_t(cx + 90), int16_t(cy + 42), 76, 76};
        case Target::Reset:
            return {int16_t(cx - 85), int16_t(cy + 136), 170, 60};
        // The dialog buttons sit above the Reset button, so a double tap on it cannot confirm.
        case Target::Cancel:
            return {int16_t(cx - 174), int16_t(cy + 10), 166, 68};
        case Target::Confirm:
            return {int16_t(cx + 8), int16_t(cy + 10), 166, 68};
        case Target::None:
            break;
    }
    return {};
}

bool CounterView::pressed(Target target) const
{
    return _touch_inside && _touch_target == target;
}

void CounterView::drawControls(Canvas& canvas) const
{
    uint32_t id = 5;
    for (auto target : {Target::StepDown, Target::StepUp}) {
        const auto rect   = bounds(target);
        const auto middle = center(rect);
        canvas.RoundRect(id++, rect, rect.height / 2, pressed(target) ? ButtonPressed : Button);
        // Bars, because the font's plus and minus are too small for these buttons.
        canvas.FillRect(id++, {int16_t(middle.x - 13), int16_t(middle.y - 2), 26, 4}, White);
        if (target == Target::StepUp) {
            canvas.FillRect(id++, {int16_t(middle.x - 2), int16_t(middle.y - 13), 4, 26}, White);
        }
    }
    const auto step = center(bounds(Target::StepValue));
    char text[16]{};
    std::snprintf(text, sizeof(text), "Step %d", _counter.step());
    draw_centered(canvas, 20, step.x, step.y, text, UiMontserrat28, pressed(Target::StepValue) ? Muted : White);

    const auto reset = bounds(Target::Reset);
    canvas.RoundRect(21, reset, reset.height / 2, pressed(Target::Reset) ? ResetPressed : Reset);
    draw_centered(canvas, 22, center(reset).x, center(reset).y, "Reset", UiMontserrat28, ResetText);
}

void CounterView::drawConfirm(Canvas& canvas, const Rect& screen) const
{
    const auto panel = drawDialogPanel(canvas, 30, screen);
    char text[24]{};
    std::snprintf(text, sizeof(text), "Reset %d to 0?", _counter.count());
    draw_centered(canvas, 31, center(panel).x, panel.y + 60, text, UiMontserrat28, White);

    const auto cancel = bounds(Target::Cancel);
    canvas.RoundRect(32, cancel, cancel.height / 2, pressed(Target::Cancel) ? ButtonPressed : Button);
    draw_centered(canvas, 33, center(cancel).x, center(cancel).y, "Cancel", UiMontserrat28, White);
    const auto confirm = bounds(Target::Confirm);
    canvas.RoundRect(34, confirm, confirm.height / 2, pressed(Target::Confirm) ? ResetPressed : Reset);
    draw_centered(canvas, 35, center(confirm).x, center(confirm).y, "Reset", UiMontserrat28, ResetText);
}

void CounterView::render()
{
    _needs_frame = false;
    _list.Clear();
    const Rect screen{0, 0, _caps.width, _caps.height};
    const int cx = _caps.width / 2;
    const int cy = _caps.height / 2;
    Canvas canvas(_list, screen);
    canvas.FillRect(1, screen, Black);

    char text[16]{};
    std::snprintf(text, sizeof(text), "%02d:%02d", _minute / 60, _minute % 60);
    draw_centered(canvas, 23, cx, cy - 185, text, UiMontserrat36, Muted);

    // Hints next to the physical buttons.
    std::snprintf(text, sizeof(text), "-%d", _counter.step());
    draw_centered(canvas, 2, cx - 100, cy - 150, text, LauncherTitleFont, DownColor);
    std::snprintf(text, sizeof(text), "+%d", _counter.step());
    draw_centered(canvas, 3, cx + 100, cy - 150, text, LauncherTitleFont, UpColor);

    std::snprintf(text, sizeof(text), "%d", _counter.count());
    draw_centered(canvas, 4, cx, cy - 50, text, UiCommissioner108, White);

    if (_confirm_reset) {
        drawConfirm(canvas, screen);
    } else {
        drawControls(canvas);
    }
    _compositor.RenderFrame(_list);
}

}  // namespace view
