/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "setup_view.h"
#include <LauncherTitleFont.h>
#include <UiMontserrat24.h>
#include <UiMontserrat28.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <hal/hal.h>

namespace view {
namespace {

using namespace mcui::core;
using namespace mcui::kit;
using namespace mcui::render;

constexpr int16_t RollerTop    = 144;
constexpr int16_t RollerWidth  = 118;
constexpr int16_t RollerHeight = 164;
constexpr int16_t RollerGap    = 14;
constexpr int16_t StartTop     = 338;
constexpr int16_t StartWidth   = 230;
constexpr int16_t StartHeight  = 80;
constexpr auto StartId         = HashId("countdown-start");
constexpr auto White           = Color::FromHex(0xffffff);
constexpr auto Muted           = Color::FromHex(0xa8a8a8);
constexpr std::array Counts{24, 60, 60};
constexpr std::array Units{"hours", "min", "sec"};
constexpr auto NumberLabels = [] {
    std::array<std::array<char, 3>, 60> labels{};
    for (int i = 0; i < int(labels.size()); ++i) labels[i] = {char('0' + i / 10), char('0' + i % 10), 0};
    return labels;
}();
constexpr auto Numbers = [] {
    std::array<const char*, NumberLabels.size()> options{};
    for (size_t i = 0; i < options.size(); ++i) options[i] = NumberLabels[i].data();
    return options;
}();

int wrapRow(int64_t index, int count)
{
    return int((index % count + count) % count);
}

void centerText(Canvas& canvas, uint32_t id, int x, int y, const char* text, const BitmapFont& font, Color color)
{
    const auto size = font.MeasureText(text, std::strlen(text));
    canvas.Text(id, {int16_t(x - size.width / 2), int16_t(y - font.line_height / 2)}, text, font, color);
}

}  // namespace

CountdownSetupView::CountdownSetupView(uint32_t seconds)
    : _caps(GetHAL().getMooncakeDisplay().Caps()),
      _screen{0, 0, _caps.width, _caps.height},
      _gesture({_caps.width, _caps.height}, {.drag_threshold_px = 10, .long_press_ms = 400}),
      _values{int(seconds / 3600 % 24), int(seconds / 60 % 60), int(seconds % 60)},
      _state(_slots.data(), _slots.size()),
      _hits{HitRegistry(_hit_storage[0].data(), HitCount), HitRegistry(_hit_storage[1].data(), HitCount)},
      _strip(size_t(_caps.width) * StripRows),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size()})
{
}

uint32_t CountdownSetupView::seconds() const
{
    return _values[0] * 3600 + _values[1] * 60 + _values[2];
}

void CountdownSetupView::settleRollers()
{
    for (size_t i = 0; i < _rollers.size(); ++i) {
        auto& state = _rollers[i];
        if (!state.IsActive()) continue;
        const auto row = state.has_target ? state.target_row : std::llround(state.visual_offset / RollerRowHeight);
        _values[i]     = wrapRow(row, Counts[i]);
        state.SnapTo(_values[i], RollerRowHeight);
    }
}

void CountdownSetupView::resetPointer()
{
    _gesture.Reset();
    _touch_down       = false;
    _wait_for_release = true;
    for (auto& slot : _slots) {
        slot.pressed      = false;
        slot.press_source = PressSource::kNone;
    }
    _needs_frame = true;
}

bool CountdownSetupView::update()
{
    auto& hal      = GetHAL();
    const auto now = hal.millis();
    if (hal.refreshMooncakeFrameIfNeeded(_compositor)) {
        settleRollers();
        resetPointer();
    }

    // Start on release, because holding both buttons goes home.
    if (hal.btnA.isPressed() && hal.btnB.isPressed()) _ignore_buttons = true;
    if (!_ignore_buttons && hal.btnB.wasReleased()) {
        settleRollers();
        if (seconds() > 0) return true;
    }
    if (hal.btnA.isReleased() && hal.btnB.isReleased()) _ignore_buttons = false;

    const auto touch = hal.getTouchPoint();
    if (touch.num == 0) _wait_for_release = false;
    const bool down      = touch.num > 0 && !_wait_for_release;
    const Point position = down ? Point{int16_t(touch.x), int16_t(touch.y)} : _position;
    const bool changed   = down != _touch_down || (down && (position.x != _position.x || position.y != _position.y));
    const auto dt        = now - _last_frame;
    const bool animating = _state.HasActiveAnimations() ||
                           std::any_of(_rollers.begin(), _rollers.end(),
                                       [](const auto& roller) { return roller.IsActive() && !roller.dragging; });
    if (!changed && !_needs_frame && ((!animating && !down) || dt < 16)) return false;

    const InputEvent input{
        down ? (_touch_down ? InputEventType::kPointerMove : InputEventType::kPointerDown) : InputEventType::kPointerUp,
        now, position};
    GestureEvent gestures[2]{};
    const auto count = changed ? _gesture.ProcessPointer(input, gestures, std::size(gestures)) : 0;

    _touch_down  = down;
    _position    = position;
    _last_frame  = now;
    _needs_frame = false;
    const auto* gesture =
        count ? &gestures[gestures[0].type == GestureType::kLongPressProgress ? count - 1 : 0] : nullptr;
    return render(changed ? &input : nullptr, gesture, std::min(dt, uint32_t{40}));
}

void CountdownSetupView::drawButton(Canvas& canvas, WidgetId id, const Rect& rect, const ButtonProps& props,
                                    const ClickableResult& state, const Theme&, void* data)
{
    const bool enabled = static_cast<CountdownSetupView*>(data)->seconds() > 0;
    auto fill          = Color::FromHex(enabled ? 0x4ad78c : 0x343434);
    if (state.pressed) fill = Color::FromRgb(fill.r * 7 / 8, fill.g * 7 / 8, fill.b * 7 / 8);
    canvas.RoundRect(SubDrawId(id, 0), rect, rect.height / 2, fill);
    centerText(canvas, SubDrawId(id, 1), rect.x + rect.width / 2, rect.y + rect.height / 2, props.label, UiMontserrat28,
               Color::FromHex(enabled ? 0x0f5831 : 0x7a7a7a));
}

void CountdownSetupView::drawRoller(Canvas& canvas, WidgetId id, const Rect& rect, const RollerProps& props,
                                    const RollerResult& result, const Theme&, void*)
{
    const auto center_x = rect.x + rect.width / 2;
    const auto center_y = rect.y + rect.height / 2;
    canvas.RoundRect(SubDrawId(id, 0), rect, 44, Color::FromHex(0x343434));
    canvas.FillRect(SubDrawId(id, 1), {rect.x, int16_t(center_y - 23), rect.width, 47}, Color::FromHex(0x696969));

    const int row = int(std::floor(result.visual_index));
    for (int delta = -2; delta <= 3; ++delta) {
        const auto y = center_y + std::lround((row + delta - result.visual_index) * props.item_height);
        if (y + UiMontserrat28.line_height / 2 <= rect.y || y - UiMontserrat28.line_height / 2 >= rect.Bottom()) {
            continue;
        }
        centerText(canvas, SubDrawId(id, 4 + delta), center_x, y,
                   props.options[wrapRow(row + delta, int(props.option_count))], UiMontserrat28, White);
    }
}

bool CountdownSetupView::render(const InputEvent* input, const GestureEvent* gesture, uint32_t dt)
{
    _list.Clear();
    Canvas canvas(_list, _screen);
    const Theme theme{.bg = Color::FromHex(0), .gap = 0, .animate_widgets = true};
    const StyleHooks styles{.draw_button = drawButton, .user_data = this, .draw_roller = drawRoller};
    _state.BeginFrame(++_frame);
    const bool was_animating = _state.HasActiveAnimations();
    _state.StepAll(dt, theme.motion_spring, {});
    auto& next = _hits[1 - _active_hits];
    next.Clear();
    PageBuilder page({.canvas      = &canvas,
                      .viewport    = _screen,
                      .state_store = &_state,
                      .prev_hits   = &_hits[_active_hits],
                      .next_hits   = &next,
                      .input       = input,
                      .gesture     = gesture,
                      .dt_ms       = dt,
                      .theme       = &theme,
                      .styles      = &styles});
    page.ClearBackground();

    const int center = _screen.width / 2;
    const int left   = center - (3 * RollerWidth + 2 * RollerGap) / 2;
    centerText(canvas, 1, center, 66, "Countdown", LauncherTitleFont, White);
    for (size_t i = 0; i < Units.size(); ++i) {
        centerText(canvas, 2 + i, left + int(i) * (RollerWidth + RollerGap) + RollerWidth / 2, 120, Units[i],
                   UiMontserrat24, Muted);
    }
    page.Spacer(RollerTop);
    page.HStack({.gap = 0, .height = RollerHeight}, [&] {
        page.Spacer(left);
        for (size_t i = 0; i < _rollers.size(); ++i) {
            if (i > 0) page.Spacer(RollerGap);
            page.Roller({.id           = WidgetId(20 + i),
                         .options      = Numbers.data(),
                         .option_count = size_t(Counts[i]),
                         .selected     = Binding<int>::FromPointer(&_values[i]),
                         .state        = &_rollers[i],
                         .visible_rows = 3,
                         .item_height  = RollerRowHeight,
                         .loop         = true,
                         .width        = RollerWidth,
                         .height       = RollerHeight});
        }
    });
    page.Spacer(StartTop - RollerTop - RollerHeight);
    bool start = false;
    page.HStack({.gap = 0, .height = StartHeight}, [&] {
        page.Spacer(center - StartWidth / 2);
        start = page.Button({.id = StartId, .label = "Start", .width = StartWidth, .height = StartHeight}).clicked;
    });
    _active_hits = 1 - _active_hits;
    if (was_animating && !_state.HasActiveAnimations()) _needs_frame = true;
    _compositor.RenderFrame(_list);

    if (!start) return false;
    settleRollers();
    return seconds() > 0;
}

}  // namespace view
