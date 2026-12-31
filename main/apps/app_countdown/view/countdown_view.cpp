/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "countdown_view.h"

#include <apps/common/dialog_panel.h>
#include <hal/hal.h>
#include <UiCommissioner108.h>
#include <UiMontserrat24.h>
#include <UiMontserrat28.h>
#include <UiMontserrat36.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>

namespace {

using namespace mcui::render;

constexpr auto Black         = Color::FromHex(0);
constexpr auto White         = Color::FromHex(0xffffff);
constexpr auto Muted         = Color::FromHex(0x8a8a8a);
constexpr auto Sand          = Color::FromHex(0xe6a63c);
constexpr auto Track         = Color::FromHex(0x343434);
constexpr auto Cap           = Color::FromHex(0x8a5a2b);
constexpr auto Cancel        = Color::FromHex(0xff9eab);
constexpr auto CancelPressed = Color::FromHex(0xb06d76);
constexpr auto CancelText    = Color::FromHex(0x5c1a25);
constexpr auto Pause         = Color::FromHex(0x9cf1b6);
constexpr auto PausePressed  = Color::FromHex(0x6da87f);
constexpr auto PauseText     = Color::FromHex(0x0f5831);

// The digits are too wide for the screen at their own size.
constexpr float DigitsScale = 0.8f;
constexpr int GlassTop      = 62;
constexpr int SwipeDistance = 60;
// Of the physical buttons, in degrees from the top.
constexpr int HintAngle = 45;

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

}  // namespace

namespace view {

CountdownView::CountdownView(model::Countdown& countdown, bool& hourglass)
    : _countdown(countdown),
      _show_hourglass(hourglass),
      _minute(clock_minute()),
      _last_clock_poll(GetHAL().millis()),
      _caps(GetHAL().getMooncakeDisplay().Caps()),
      _strip(size_t(_caps.width) * StripRows),
      _digits(size_t(DigitsWidth) * DigitsHeight),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size()})
{
}

void CountdownView::update()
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
    if (_countdown.state() == model::Countdown::State::Idle) return;

    const auto now = hal.millis();
    if (now - _last_clock_poll >= 1000) {
        _last_clock_poll  = now;
        const auto minute = clock_minute();
        _needs_frame |= minute != _minute;
        _minute = minute;
    }
    const auto seconds = _countdown.remainingSeconds(now);
    _needs_frame |= seconds != _seconds;
    _seconds = seconds;

    if (_show_hourglass) {
        const auto progress = _countdown.progress(now);
        if (!_hourglass) {
            _hourglass   = std::make_unique<HourglassSurface>(_caps.format, progress, now);
            _needs_frame = true;
        }
        _needs_frame |= _hourglass->update(progress, now);
    } else {
        _hourglass.reset();
    }
    if (_needs_frame) render();
}

void CountdownView::updateButtons()
{
    auto& hal = GetHAL();
    // Act on release. Holding both buttons goes home and must not pause the countdown.
    if (hal.btnA.isPressed() && hal.btnB.isPressed()) _ignore_buttons = true;
    if (!_ignore_buttons) {
        const bool left  = hal.btnA.wasReleased();
        const bool right = hal.btnB.wasReleased();
        if (_confirm_stop) {
            if (left || right) activate(Target::Keep);
        } else {
            if (left) activate(Target::Switch);
            if (right) activate(Target::Pause);
        }
    }
    if (hal.btnA.isReleased() && hal.btnB.isReleased()) _ignore_buttons = false;
}

void CountdownView::updateTouch()
{
    const auto touch = GetHAL().getTouchPoint();
    if (_wait_for_release) {
        _wait_for_release = touch.num > 0;
        return;
    }
    const bool down = touch.num > 0;
    if (down) {
        const Rect point{int16_t(touch.x), int16_t(touch.y), 1, 1};
        _touch_last = {point.x, point.y};
        if (!_touch_down) {
            _touch_start  = _touch_last;
            _touch_target = Target::None;
            for (auto target : {Target::Cancel, Target::Pause, Target::Switch, Target::SwitchHint, Target::PauseHint,
                                Target::Keep, Target::Stop}) {
                const bool in_dialog = target == Target::Keep || target == Target::Stop;
                if (in_dialog != _confirm_stop) continue;
                if (bounds(target).Contains(point)) _touch_target = target;
            }
        }
        const bool inside = _touch_target != Target::None && bounds(_touch_target).Contains(point);
        _needs_frame |= inside != _touch_inside;
        _touch_inside = inside;
    } else if (_touch_down) {
        const int dx = std::abs(_touch_last.x - _touch_start.x);
        const int dy = std::abs(_touch_last.y - _touch_start.y);
        if (!_confirm_stop && dx >= SwipeDistance && dx > dy) {
            activate(Target::Switch);
        } else if (_touch_inside) {
            activate(_touch_target);
        }
        _touch_inside = false;
        _touch_target = Target::None;
    }
    _touch_down = down;
}

void CountdownView::activate(Target target)
{
    const auto now = GetHAL().millis();
    switch (target) {
        case Target::Cancel:
            // The countdown goes on until this is confirmed.
            _confirm_stop = true;
            break;
        case Target::Keep:
            _confirm_stop = false;
            break;
        case Target::Stop:
            _countdown.cancel();
            break;
        case Target::Pause:
        case Target::PauseHint:
            if (paused())
                _countdown.resume(now);
            else
                _countdown.pause(now);
            break;
        case Target::Switch:
        case Target::SwitchHint:
            _show_hourglass = !_show_hourglass;
            break;
        case Target::None:
            break;
    }
    _needs_frame = true;
}

bool CountdownView::paused() const
{
    return _countdown.state() == model::Countdown::State::Paused;
}

bool CountdownView::pressed(Target target) const
{
    return _touch_inside && _touch_target == target;
}

Rect CountdownView::bounds(Target target) const
{
    const int cx = _caps.width / 2;
    const int cy = _caps.height / 2;
    if (_show_hourglass) {
        // The hourglass takes all the space, so touching it goes back to the digits.
        if (target == Target::Switch) return {int16_t(cx - 130), 60, 260, 370};
        return {};
    }
    switch (target) {
        case Target::Cancel:
            return {int16_t(cx - 164), int16_t(cy + 78), 156, 72};
        case Target::Pause:
            return {int16_t(cx + 8), int16_t(cy + 78), 156, 72};
        case Target::Switch:
            return {int16_t(cx - 200), int16_t(cy - 90), 400, 130};
        case Target::SwitchHint:
            return {int16_t(cx - 172), int16_t(cy - 167), 160, 60};
        case Target::PauseHint:
            return {int16_t(cx + 12), int16_t(cy - 167), 160, 60};
        // The dialog buttons sit above the Cancel button, so a double tap on it cannot confirm.
        case Target::Keep:
            return {int16_t(cx - 174), int16_t(cy + 5), 166, 68};
        case Target::Stop:
            return {int16_t(cx + 8), int16_t(cy + 5), 166, 68};
        case Target::None:
            break;
    }
    return {};
}

void CountdownView::drawHint(Canvas& canvas, uint32_t id, Target target, const char* label, Color color) const
{
    // The mark on the edge points at the physical button that does the same.
    const int cx     = _caps.width / 2;
    const int cy     = _caps.height / 2;
    const int middle = target == Target::SwitchHint ? -90 - HintAngle : -90 + HintAngle;
    const int start  = (middle - 8 + 360) % 360;
    canvas.Arc(id, {int16_t(cx), int16_t(cy)}, int16_t(cx - 6), 9, int16_t(start * 10), int16_t((start + 16) * 10),
               color);
    const auto rect = bounds(target);
    draw_centered(canvas, id + 1, rect.x + rect.width / 2, rect.y + rect.height / 2, label, UiMontserrat24,
                  pressed(target) ? Muted : color);
}

void CountdownView::paintDigits(const char* text)
{
    const auto& font = UiCommissioner108;
    int digit_width  = 0;
    for (char digit = '0'; digit <= '9'; ++digit) {
        digit_width = std::max<int>(digit_width, font.MeasureText(&digit, 1).width);
    }
    const int colon_width = font.MeasureText(":", 1).width;

    // Fixed cells, so that the time does not move when the digits change.
    std::array<DrawCmd, 8> commands;
    DisplayList list(commands.data(), commands.size());
    const Rect area{0, 0, DigitsWidth, DigitsHeight};
    Canvas canvas(list, area);
    int x       = (DigitsWidth - 6 * digit_width - 2 * colon_width) / 2;
    uint32_t id = 1;
    for (; *text; ++text) {
        const char glyph[]{*text, '\0'};
        const int cell = *text == ':' ? colon_width : digit_width;
        draw_centered(canvas, id++, x + cell / 2, DigitsHeight / 2, glyph, font, paused() ? Muted : White);
        x += cell;
    }
    RenderToSurface(_rasterizer, {_digits.data(), DigitsWidth, DigitsHeight, DigitsWidth, _caps.format}, list, Black);
}

void CountdownView::drawDigits(Canvas& canvas, const char* text)
{
    const int cx = _caps.width / 2;
    const int cy = _caps.height / 2;

    paintDigits(text);
    Matrix2D place = Matrix2D::Translate(cx - DigitsWidth * DigitsScale / 2, cy - 32 - DigitsHeight * DigitsScale / 2);
    place.a = place.d = DigitsScale;
    canvas.BlitTransform(4,
                         SurfaceView::FromRgb565(_digits.data(), DigitsWidth, DigitsHeight, DigitsWidth, _caps.format),
                         place, SampleMode::kBilinear, _seconds * 2 + paused());

    constexpr int16_t BarWidth = 300;
    const Rect bar{int16_t(cx - BarWidth / 2), int16_t(cy + 40), BarWidth, 8};
    canvas.RoundRect(5, bar, 4, Track);
    const float left = 1.0f - _countdown.progress(GetHAL().millis());
    canvas.RoundRect(6, {bar.x, bar.y, int16_t(std::max(8L, std::lround(BarWidth * left))), bar.height}, 4,
                     paused() ? Muted : Sand);

    const auto button = [&](uint32_t id, Target target, const char* label, Color fill, Color fill_pressed,
                            Color color) {
        const auto rect = bounds(target);
        canvas.RoundRect(id, rect, rect.height / 2, pressed(target) ? fill_pressed : fill);
        draw_centered(canvas, id + 1, rect.x + rect.width / 2, rect.y + rect.height / 2, label, UiMontserrat28, color);
    };
    button(7, Target::Cancel, "Cancel", Cancel, CancelPressed, CancelText);
    button(9, Target::Pause, paused() ? "Resume" : "Pause", Pause, PausePressed, PauseText);
}

void CountdownView::drawConfirm(Canvas& canvas, const Rect& screen) const
{
    const auto panel = drawDialogPanel(canvas, 24, screen);
    draw_centered(canvas, 25, panel.x + panel.width / 2, panel.y + 60, "Stop the countdown?", UiMontserrat28, White);

    const auto keep = bounds(Target::Keep);
    canvas.RoundRect(26, keep, keep.height / 2, Color::FromHex(pressed(Target::Keep) ? 0x2c2c2c : 0x4c4c4c));
    draw_centered(canvas, 27, keep.x + keep.width / 2, keep.y + keep.height / 2, "Keep", UiMontserrat28, White);
    const auto stop = bounds(Target::Stop);
    canvas.RoundRect(28, stop, stop.height / 2, pressed(Target::Stop) ? CancelPressed : Cancel);
    draw_centered(canvas, 29, stop.x + stop.width / 2, stop.y + stop.height / 2, "Stop", UiMontserrat28, CancelText);
}

void CountdownView::drawHourglass(Canvas& canvas, const char* text) const
{
    const int cx = _caps.width / 2;
    if (_hourglass) {
        canvas.BlitSurface(12, _hourglass->surface(), {int16_t(cx - HourglassSurface::Width / 2), GlassTop},
                           _hourglass->version());
    }
    constexpr int16_t CapWidth  = HourglassSurface::Width + 14;
    constexpr int16_t CapHeight = 12;
    canvas.RoundRect(13, {int16_t(cx - CapWidth / 2), GlassTop - CapHeight, CapWidth, CapHeight}, 6, Cap);
    canvas.RoundRect(14, {int16_t(cx - CapWidth / 2), GlassTop + HourglassSurface::Height, CapWidth, CapHeight}, 6,
                     Cap);
    draw_centered(canvas, 15, cx, GlassTop + HourglassSurface::Height + CapHeight + 32, text, UiMontserrat36,
                  paused() ? Muted : White);
}

void CountdownView::render()
{
    _needs_frame = false;
    _list.Clear();
    const Rect screen{0, 0, _caps.width, _caps.height};
    Canvas canvas(_list, screen);
    canvas.FillRect(1, screen, Black);
    _clock.Update(_rasterizer, screen, _minute, _caps.format);
    if (_clock.View().Valid()) {
        canvas.BlitSurface(23, _clock.View(), _clock.Position(), _minute);
    }

    char text[16]{};
    std::snprintf(text, sizeof(text), "%02u:%02u:%02u", unsigned(_seconds / 3600), unsigned(_seconds / 60 % 60),
                  unsigned(_seconds % 60));
    if (_show_hourglass) {
        drawHourglass(canvas, text);
    } else {
        if (!_confirm_stop) {
            drawHint(canvas, 16, Target::SwitchHint, "Hourglass", Sand);
            drawHint(canvas, 18, Target::PauseHint, paused() ? "Resume" : "Pause", Pause);
            drawDigits(canvas, text);
        } else {
            drawConfirm(canvas, screen);
        }
    }
    _compositor.RenderFrame(_list);
}

}  // namespace view
