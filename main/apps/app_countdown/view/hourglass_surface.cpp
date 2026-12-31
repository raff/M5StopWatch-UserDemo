/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hourglass_surface.h"
#include <algorithm>
#include <cmath>
#include <hal/hal.h>

namespace view {

using model::Hourglass;
using namespace mcui::render;

HourglassSurface::HourglassSurface(PixelFormat format, float progress, uint32_t now)
    : _format(format),
      _hourglass(std::make_unique<Hourglass>()),
      _glass(size_t(Width) * Height),
      _pixels(size_t(Width) * Height),
      _last_step(now),
      _last_frame(now)
{
    // Sand that gets lighter with speed, like the FluidBox water.
    for (int level = 0; level < SpeedLevels; ++level) {
        const float t     = float(level) / (SpeedLevels - 1);
        const float r     = std::lerp(214.0f, 255.0f, t);
        const float g     = std::lerp(142.0f, 226.0f, t);
        const float b     = std::lerp(48.0f, 160.0f, t);
        _colors[level][0] = pixel(r, g, b);
        _colors[level][1] = pixel(std::lerp(r, 255.0f, 0.4f), std::lerp(g, 255.0f, 0.4f), std::lerp(b, 255.0f, 0.4f));
    }
    paintGlass();
    _hourglass->reset(progress);
    paint();
}

uint16_t HourglassSurface::pixel(float r, float g, float b) const
{
    const auto value = uint16_t((int(r) & 0xf8) << 8 | (int(g) & 0xfc) << 3 | int(b) >> 3);
    return _format == PixelFormat::kRgb565Swapped ? uint16_t(value << 8 | value >> 8) : value;
}

void HourglassSurface::paintGlass()
{
    constexpr float Thickness = 2.5f;
    for (int row = 0; row < Height; ++row) {
        const float y      = row + 0.5f - Hourglass::HalfHeight;
        const float half   = Hourglass::wall(y);
        const float slope  = Hourglass::wall(y + 0.5f) - Hourglass::wall(y - 0.5f);
        const float length = std::sqrt(1.0f + slope * slope);
        for (int column = 0; column < Width; ++column) {
            const float x       = std::abs(column + 0.5f - Width / 2.0f);
            const float outside = (x - half) / length;
            // Smooth both edges of the line over one pixel.
            const float line =
                std::clamp(outside + 0.5f, 0.0f, 1.0f) * std::clamp(Thickness + 0.5f - outside, 0.0f, 1.0f);
            const float inside = std::clamp(0.5f - outside, 0.0f, 1.0f);
            _glass[size_t(row) * Width + column] =
                pixel(line * 176 + inside * 16, line * 200 + inside * 20, line * 214 + inside * 28);
        }
    }
}

bool HourglassSurface::update(float progress, uint32_t now)
{
    if (now - _last_frame < FrameMs) return false;
    _last_frame = now;

    auto& hal = GetHAL();
    hal.updateImuData();
    const auto& imu = hal.getImuData();
    _hourglass->setAcceleration(imu.accelX, imu.accelY);

    constexpr uint32_t StepMs = 1000 / Hourglass::StepsPerSecond;
    int steps                 = int((now - _last_step) / StepMs);
    _last_step += steps * StepMs;
    // Slow down rather than fall further behind.
    steps = std::min(steps, MaxStepsAtOnce);
    for (int i = 0; i < steps; ++i) _hourglass->step(progress);
    paint();
    return true;
}

void HourglassSurface::paint()
{
    std::copy(_glass.begin(), _glass.end(), _pixels.begin());
    for (const auto& p : _hourglass->particles()) {
        const int cx     = int(std::lround(p.x + Width / 2.0f));
        const int cy     = int(std::lround(p.y + Hourglass::HalfHeight));
        const float move = std::sqrt(p.vx * p.vx + p.vy * p.vy);
        const auto& fill = _colors[std::clamp(int(move * SpeedLevels / 6.0f), 0, SpeedLevels - 1)];
        for (int dy = -SpriteRadius; dy <= SpriteRadius; ++dy) {
            const int y = cy + dy;
            if (y < 0 || y >= Height) continue;
            auto* row = &_pixels[size_t(y) * Width];
            for (int dx = -SpriteRadius; dx <= SpriteRadius; ++dx) {
                const int x = cx + dx;
                if (dx * dx + dy * dy > 22 || x < 0 || x >= Width) continue;
                const bool light = (dx + 1) * (dx + 1) + (dy + 1) * (dy + 1) <= 4;
                row[x]           = fill[light];
            }
        }
    }
    ++_version;
}

SurfaceView HourglassSurface::surface() const
{
    return SurfaceView::FromRgb565(_pixels.data(), Width, Height, Width, _format);
}

}  // namespace view
