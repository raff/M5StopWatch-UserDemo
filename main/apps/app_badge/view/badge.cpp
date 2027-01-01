/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"

#include <algorithm>
#include <cmath>
#include <hal/hal.h>
#include <UiMontserrat24.h>
#include <LauncherTitleFont.h>
#include <mooncake_ui/render/canvas.h>
#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#endif

namespace {

using namespace mcui::render;

constexpr auto Black            = Color::FromHex(0x000000);
constexpr auto White            = Color::FromHex(0xffffff);
constexpr auto Hint             = Color::FromHex(0xd9d9d9);
constexpr auto Panel            = Color::FromHex(0x2b2b2b);
constexpr auto Border           = Color::FromHex(0x6a6a6a);
constexpr auto Confirm          = Color::FromHex(0x4ad78c);
constexpr auto ConfirmText      = Color::FromHex(0x0f5831);
constexpr auto Cancel           = Color::FromHex(0x515151);
constexpr int16_t LabelWidth    = 320;
constexpr int PressTransitionMs = 80;
constexpr uint32_t DoubleTapMs  = 400;
constexpr uint32_t SlideShowMs  = 10000;
constexpr uint32_t NoticeMs     = 1500;
constexpr uint32_t ImuPollMs    = 50;
constexpr uint32_t TurnHoldMs   = 300;
constexpr float MinTilt         = 0.5f;    // In g. Less is too close to lying flat to tell.
constexpr float TurnCosine      = 0.866f;  // Turns within 30 degrees of straight up or down, and stays in between.
constexpr std::size_t TextBytes = sizeof(DrawCmd::payload.text.text) - 1;
constexpr std::size_t MaxLines  = 8;

Rect centered(Rect parent, int16_t width, int16_t height, int x_offset = 0, int y_offset = 0)
{
    return {int16_t(parent.x + parent.width / 2 - width / 2 + x_offset),
            int16_t(parent.y + parent.height / 2 - height / 2 + y_offset), width, height};
}

Rect dialog_bounds(Rect screen)
{
    return centered(screen, 404, 202);
}

Rect button_bounds(Rect dialog, bool confirm)
{
    return centered(dialog, 148, 63, confirm ? -92 : 92, 36);
}

Color pressed_color(Color color, int press_ms)
{
    const int alpha  = press_ms * 35 / PressTransitionMs;
    const auto shade = [alpha](uint8_t channel) { return uint8_t((channel * (255 - alpha) + 127) / 255); };
    return Color::FromRgb(shade(color.r), shade(color.g), shade(color.b));
}

void draw_button(mcui::render::Canvas& canvas, uint32_t id, Rect box, Color color, int press_ms)
{
    const int grow     = (press_ms * 2 + PressTransitionMs / 2) / PressTransitionMs;
    const auto pressed = centered(box, box.width + 2 * grow, box.height + 2 * grow);
    canvas.RoundRect(id, pressed, pressed.height / 2, pressed_color(color, press_ms));
}

int text_width(std::string_view text, const BitmapFont& font)
{
    return font.MeasureText(text.data(), text.size()).width;
}

void draw_label(mcui::render::Canvas& canvas, uint32_t id, Rect box, const char* text, Color color)
{
    const auto width  = text_width(text, UiMontserrat24);
    const auto bounds = centered(box, width, UiMontserrat24.line_height);
    canvas.Text(id, {bounds.x, bounds.y}, text, UiMontserrat24, color);
}

std::size_t line_length(std::string_view text)
{
    const auto newline   = text.find('\n');
    const auto paragraph = text.substr(0, newline);
    if (text_width(paragraph, UiMontserrat24) <= LabelWidth) return paragraph.size();

    std::size_t fit        = 0;
    std::size_t last_space = 0;
    while (fit < paragraph.size() && text_width(paragraph.substr(0, fit + 1), UiMontserrat24) <= LabelWidth) {
        if (paragraph[fit] == ' ') last_space = fit;
        ++fit;
    }
    // The original label includes the wrap space in its centered line width.
    return last_space > 0 ? last_space + 1 : fit;
}

void draw_message(mcui::render::Canvas& canvas, Rect screen, std::string_view message, Color color)
{
    std::array<std::string_view, MaxLines> lines{};
    std::size_t count = 0;
    while (!message.empty() && count < lines.size()) {
        const auto length = line_length(message);
        lines[count++]    = message.substr(0, length);
        message.remove_prefix(length);
        if (!message.empty() && (message.front() == ' ' || message.front() == '\n')) {
            message.remove_prefix(1);
        }
    }
    const auto box = centered(screen, LabelWidth, UiMontserrat24.line_height * count);
    uint32_t id    = 10;
    for (std::size_t line = 0; line < count; ++line) {
        auto text   = lines[line];
        int x       = screen.width / 2 - text_width(text, UiMontserrat24) / 2;
        const int y = box.y + line * UiMontserrat24.line_height;
        while (!text.empty()) {
            const auto slice = text.substr(0, TextBytes);
            std::array<char, TextBytes + 1> chunk{};
            slice.copy(chunk.data(), slice.size());
            canvas.Text(id++, {int16_t(x), int16_t(y)}, chunk.data(), UiMontserrat24, color);
            x += text_width(slice, UiMontserrat24);
            text.remove_prefix(slice.size());
        }
    }
}

}  // namespace

namespace view {

BadgeView::BadgeView()
    : _caps(GetHAL().getMooncakeDisplay().Caps()),
      _gesture(
          {_caps.width, _caps.height},
          {.drag_threshold_px = 10, .long_press_ms = 400, .swipe_min_distance_px = 60, .swipe_max_duration_ms = 1000}),
      _slide_show(GetHAL().getBadgeSlideShow()),
      _auto_flip(GetHAL().getBadgeAutoFlip()),
      _strip(_caps.width * StripRows),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size()})
{
}

void BadgeView::loadImage(int direction)
{
    const std::lock_guard lock(_mutex);
    if (_editing) {
        _editing        = false;
        _confirming     = false;
        _buttons        = {};
        _press_progress = {};
        _gesture.Reset();
    }
    showImage(direction);
}

void BadgeView::showImage(int direction, bool remember)
{
    _has_image = GetHAL().loadBadgeImage(_image, _caps.format, direction, remember);
    _image_at  = GetHAL().millis();
    if (_image_version == 0 && _has_image && _slide_show) {
        // Opened with the slide show on.
        _has_notice = true;
        _notice_at  = _image_at;
    }
    ++_image_version;
    render();
}

void BadgeView::toggleSlideShow(uint32_t now)
{
    _slide_show = !_slide_show;
    GetHAL().setBadgeSlideShow(_slide_show);
    if (!_slide_show) GetHAL().rememberBadgeImage();
    _image_at   = now;
    _has_notice = true;
    _notice_at  = now;
    render();
}

void BadgeView::updateGestures(const mcui::core::InputEvent* input, uint32_t now)
{
    using namespace mcui::core;

    GestureEvent events[4]{};
    const auto count = input ? _gesture.ProcessPointer(*input, events, std::size(events)) : 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& event = events[i];
        if (event.type == GestureType::kTap) {
            const bool again = _tapped && now - _tapped_at <= DoubleTapMs;
            _tapped          = !again;
            _tapped_at       = now;
            if (again && _has_image) toggleSlideShow(now);
        } else if (event.type == GestureType::kSwipe || event.type == GestureType::kEdgeSwipe) {
            _tapped = false;
            if (event.direction == SwipeDirection::kLeft) showImage(1);
            if (event.direction == SwipeDirection::kRight) showImage(-1);
        }
    }

    // At the threshold Tick emits progress followed by the long-press event.
    if (_gesture.Tick(now, events, std::size(events)) == 2 && events[1].type == GestureType::kLongPress) {
        _gesture.Reset();
        _tapped     = false;
        _confirming = true;
        render();
    }
}

void BadgeView::updateSlideShow(uint32_t now)
{
    if (_has_notice && now - _notice_at >= NoticeMs) {
        _has_notice = false;
        render();
    }
    // Saving every slide would wear the flash. The image is saved when the show stops.
    if (_slide_show && _has_image && !_touch_down && now - _image_at >= SlideShowMs) showImage(1, false);
}

void BadgeView::updateOrientation(uint32_t now)
{
    if (!_auto_flip || now - _imu_at < ImuPollMs) return;
    _imu_at = now;

    auto& hal = GetHAL();
    hal.updateImuData();
    const auto imu       = hal.getImuData();
    const auto magnitude = std::hypot(imu.accelX, imu.accelY);
    const float down     = imu.accelY * (_flipped ? -1 : 1);
    // Not while touching either, as it would move what is under the finger.
    if (!std::isfinite(magnitude) || magnitude < MinTilt || down < TurnCosine * magnitude || _touch_down) {
        _turning = false;
        return;
    }
    if (!_turning) {
        _turning    = true;
        _turning_at = now;
    }
    if (now - _turning_at < TurnHoldMs) return;
    _turning = false;
    _flipped = !_flipped;
    render();
}

bool BadgeView::update()
{
    using namespace mcui::core;

    const std::lock_guard lock(_mutex);
    if (GetHAL().refreshMooncakeFrameIfNeeded(_compositor)) {
        _touch_down = false;
        _gesture.Reset();
        _buttons        = {};
        _press_progress = {};
        render();
    }
    updateOrientation(GetHAL().millis());
    const auto touch = GetHAL().getTouchPoint();
    Point point      = _touch;
    if (touch.num > 0) {
        point = {int16_t(touch.x), int16_t(touch.y)};
        if (_flipped) point = {int16_t(_caps.width - 1 - point.x), int16_t(_caps.height - 1 - point.y)};
    }
    const auto now       = GetHAL().millis();
    const bool has_input = touch.num > 0 || _touch_down;
    const auto type      = touch.num == 0 ? InputEventType::kPointerUp
                           : _touch_down  ? InputEventType::kPointerMove
                                          : InputEventType::kPointerDown;
    const InputEvent input{type, now, point};
    _touch       = point;
    _touch_down  = touch.num > 0;
    const int dt = std::min<uint32_t>(now - _last_update, PressTransitionMs);
    _last_update = now;

    if (!_confirming) {
        if (_editing) return false;
        updateGestures(has_input ? &input : nullptr, now);
        if (!_confirming) updateSlideShow(GetHAL().millis());
        return false;
    }

    bool repaint      = false;
    const Rect dialog = dialog_bounds({0, 0, _caps.width, _caps.height});
    for (std::size_t i = 0; i < _buttons.size(); ++i) {
        const bool accept = i == 0;
        const auto bounds = button_bounds(dialog, accept);
        auto button_input = input;
        if (type == InputEventType::kPointerMove && !bounds.Contains({point.x, point.y, 1, 1})) {
            button_input.type = InputEventType::kPointerUp;
        }
        const auto tapped = UpdateClickable({.id = WidgetId(i + 1), .bounds = bounds}, &_buttons[i],
                                            has_input ? &button_input : nullptr, nullptr, 0, false);
        if (tapped.clicked) {
            _confirming     = false;
            _buttons        = {};
            _press_progress = {};
            _image_at       = now;
            if (!accept) render();
            return accept;
        }
        const int next = std::clamp(_press_progress[i] + (tapped.pressed ? dt : -dt), 0, PressTransitionMs);
        repaint |= next != _press_progress[i];
        _press_progress[i] = next;
    }
    if (repaint) render();
    return false;
}

void BadgeView::showEditorMessage(std::string_view message)
{
    const std::lock_guard lock(_mutex);
    _editing        = true;
    _editor_message = message;
    render();
}

void BadgeView::toggleExitDialog()
{
    const std::lock_guard lock(_mutex);
    _confirming     = !_confirming;
    _buttons        = {};
    _press_progress = {};
    render();
}

bool BadgeView::renderFlipped()
{
    const auto count = std::size_t(_caps.width) * _caps.height;
    if (!_flip_pixels) {
#ifdef ESP_PLATFORM
        _flip_pixels.reset(
            static_cast<uint16_t*>(heap_caps_malloc(count * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
#else
        _flip_pixels.reset(static_cast<uint16_t*>(std::malloc(count * sizeof(uint16_t))));
#endif
    }
    const Surface surface{_flip_pixels.get(), _caps.width, _caps.height, _caps.width, _caps.format};
    if (!_flip_pixels || RenderToSurface(_rasterizer, surface, _list, Black) != RenderStatus::kOk) return false;
    std::reverse(_flip_pixels.get(), _flip_pixels.get() + count);

    _list.Clear();
    mcui::render::Canvas canvas(_list, {0, 0, _caps.width, _caps.height});
    canvas.BlitSurface(
        26, SurfaceView::FromRgb565(_flip_pixels.get(), _caps.width, _caps.height, _caps.width, _caps.format), {0, 0},
        ++_flip_version);
    return true;
}

void BadgeView::render()
{
    const Rect screen{0, 0, _caps.width, _caps.height};
    _list.Clear();
    mcui::render::Canvas canvas(_list, screen);
    canvas.FillRect(1, screen, _editing ? Panel : Black);
    if (_editing) {
        draw_message(canvas, screen, _editor_message, White);
    } else if (_has_image) {
        const auto image  = _image.View();
        const auto bounds = centered(screen, image.width, image.height);
        canvas.BlitSurface(2, image, {bounds.x, bounds.y}, _image_version);
    } else {
        draw_message(canvas, screen, "Tap and hold to change image", Hint);
    }
    if (_has_notice && !_editing && !_confirming) {
        const auto notice = centered(screen, 230, 56, 0, 130);
        canvas.RoundRect(24, notice, notice.height / 2, Panel, 2, Border);
        draw_label(canvas, 25, notice, _slide_show ? "Slide show on" : "Slide show off", White);
    }

    if (_confirming) {
        const auto dialog = dialog_bounds(screen);
        const auto accept = button_bounds(dialog, true);
        const auto cancel = button_bounds(dialog, false);
        canvas.RoundRect(3, dialog, 58, Panel, 3, Border);
        canvas.Text(4, {int16_t(dialog.x + 52), int16_t(dialog.y + 43)},
                    _editing ? "Exit badge edit?" : "Enter badge edit?", LauncherTitleFont, White);
        draw_button(canvas, 5, accept, Confirm, _press_progress[0]);
        draw_button(canvas, 6, cancel, Cancel, _press_progress[1]);
        draw_label(canvas, 7, accept, _editing ? "Exit" : "Edit", pressed_color(ConfirmText, _press_progress[0]));
        draw_label(canvas, 8, cancel, "Cancel", pressed_color(White, _press_progress[1]));
    }
    if (_flipped && !renderFlipped()) _flipped = false;
    _compositor.RenderFrame(_list);
}

}  // namespace view
