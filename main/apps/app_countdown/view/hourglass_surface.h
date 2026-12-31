/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "../model/hourglass.h"
#include <cstdint>
#include <memory>
#include <mooncake_ui/render/surface.h>
#include <vector>

namespace view {

// Runs the hourglass and paints it into a surface.
class HourglassSurface {
public:
    static constexpr int16_t Width  = int16_t(2 * model::Hourglass::HalfWidth) + 10;
    static constexpr int16_t Height = int16_t(2 * model::Hourglass::HalfHeight);

    HourglassSurface(mcui::render::PixelFormat format, float progress, uint32_t now);

    // Returns true if there is a new picture.
    bool update(float progress, uint32_t now);
    mcui::render::SurfaceView surface() const;
    uint32_t version() const
    {
        return _version;
    }

private:
    static constexpr int SpriteRadius   = 5;
    static constexpr int SpriteSize     = 2 * SpriteRadius + 1;
    static constexpr int SpeedLevels    = 16;
    static constexpr uint32_t FrameMs   = 33;
    static constexpr int MaxStepsAtOnce = 3;

    const mcui::render::PixelFormat _format;
    // Kept together because it is too big for the stack.
    std::unique_ptr<model::Hourglass> _hourglass;
    std::vector<uint16_t> _glass;
    std::vector<uint16_t> _pixels;
    // Body and highlight colour of a particle, by speed.
    uint16_t _colors[SpeedLevels][2]{};
    uint32_t _last_step  = 0;
    uint32_t _last_frame = 0;
    uint32_t _version    = 0;

    uint16_t pixel(float r, float g, float b) const;
    void paintGlass();
    void paint();
};

}  // namespace view
