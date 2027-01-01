/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <hal/hal.h>
#include <mooncake_ui/render/display_backend.h>

/** Tells when the watch has been hung upside down, or back up. */
class FlipDetector {
public:
    /** True when it has just turned over. Pass hold to keep the current side, for example while touching. */
    bool update(uint32_t now, bool hold)
    {
        if (now - _polled_at < PollMs) return false;
        _polled_at = now;

        auto& hal = GetHAL();
        hal.updateImuData();
        const auto imu       = hal.getImuData();
        const auto magnitude = std::hypot(imu.accelX, imu.accelY);
        const float down     = imu.accelY * (_flipped ? -1 : 1);
        if (hold || !std::isfinite(magnitude) || magnitude < MinTilt || down < TurnCosine * magnitude) {
            _turning = false;
            return false;
        }
        if (!_turning) {
            _turning    = true;
            _turning_at = now;
        }
        if (now - _turning_at < HoldMs) return false;
        _turning = false;
        _flipped = !_flipped;
        return true;
    }

    bool flipped() const
    {
        return _flipped;
    }

private:
    static constexpr uint32_t PollMs  = 50;
    static constexpr uint32_t HoldMs  = 300;
    static constexpr float MinTilt    = 0.5f;    // In g. Less is too close to lying flat to tell.
    static constexpr float TurnCosine = 0.866f;  // Turns within 30 degrees of straight up or down.

    bool _flipped        = false;
    bool _turning        = false;
    uint32_t _turning_at = 0;
    uint32_t _polled_at  = 0;
};

/**
 * Turns over what a compositor sends to the display, one strip at a time, so a flipped frame redraws no more than an
 * upright one. Only for strip rendering: it reverses the pixels in place.
 */
class FlipDisplay final : public mcui::render::IDisplayBackend {
public:
    explicit FlipDisplay(mcui::render::IDisplayBackend& display) : _display(display), _caps(display.Caps())
    {
    }

    /** Invalidate the whole compositor after changing it. */
    void setFlipped(bool flipped)
    {
        _flipped = flipped;
    }

    mcui::render::DisplayCaps Caps() const override
    {
        return _caps;
    }

    void BeginFrame(const mcui::render::Rect& area) override
    {
        _display.BeginFrame(mirror(area));
    }

    void WaitSurfaceReady(const mcui::render::Surface& surface) override
    {
        _display.WaitSurfaceReady(surface);
    }

    void Present(const mcui::render::Rect& area, const mcui::render::Surface& source) override
    {
        if (_flipped) {
            for (int top = 0, bottom = source.height - 1; top <= bottom; ++top, --bottom) {
                auto* first = source.RowPtr(top);
                auto* last  = source.RowPtr(bottom);
                std::reverse(first, first + source.width);
                if (top == bottom) break;
                std::reverse(last, last + source.width);
                std::swap_ranges(first, first + source.width, last);
            }
        }
        _display.Present(mirror(area), source);
    }

    void EndFrame() override
    {
        _display.EndFrame();
    }

private:
    mcui::render::Rect mirror(const mcui::render::Rect& area) const
    {
        if (!_flipped || area.Empty()) return area;
        return {int16_t(_caps.width - area.Right()), int16_t(_caps.height - area.Bottom()), area.width, area.height};
    }

    mcui::render::IDisplayBackend& _display;
    const mcui::render::DisplayCaps _caps;
    bool _flipped = false;
};
