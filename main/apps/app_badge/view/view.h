/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdlib>
#include <memory>
#include <mooncake_ui/core/behaviors.h>
#include <mooncake_ui/render/owned_surface.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace view {

class BadgeView {
public:
    BadgeView();

    /** Also leaves the editor screen. */
    void loadImage(int direction = 0);
    /** True once the open dialog is accepted: enter the editor, or exit it. */
    bool update();
    /** Switches to the editor screen. */
    void showEditorMessage(std::string_view message);
    void toggleExitDialog();

private:
    static constexpr int StripRows            = 16;
    static constexpr std::size_t CommandCount = 26;

    void showImage(int direction, bool remember = true);
    void toggleSlideShow(uint32_t now);
    void updateGestures(const mcui::core::InputEvent* input, uint32_t now);
    void updateSlideShow(uint32_t now);
    void updateOrientation(uint32_t now);
    bool renderFlipped();
    void render();

    const mcui::render::DisplayCaps _caps;
    mcui::core::GestureRecognizer _gesture;
    mcui::render::Point _touch{};
    bool _touch_down = false;
    bool _confirming = false;
    bool _editing    = false;
    std::string _editor_message;
    std::array<mcui::core::WidgetStateSlot, 2> _buttons{};
    std::array<int, 2> _press_progress{};
    uint32_t _last_update   = 0;
    bool _has_image         = false;
    uint32_t _image_version = 0;
    bool _slide_show        = false;
    uint32_t _image_at      = 0;
    bool _tapped            = false;
    uint32_t _tapped_at     = 0;
    bool _has_notice        = false;
    uint32_t _notice_at     = 0;
    const bool _auto_flip;
    bool _flipped          = false;
    bool _turning          = false;
    uint32_t _turning_at   = 0;
    uint32_t _imu_at       = 0;
    uint32_t _flip_version = 0;
    std::unique_ptr<uint16_t, decltype(&std::free)> _flip_pixels{nullptr, std::free};
    // HTTP callbacks report status while the app task handles the exit dialog.
    std::mutex _mutex;

    mcui::render::OwnedSurface _image;
    std::vector<uint16_t> _strip;
    std::array<mcui::render::DrawCmd, CommandCount> _commands{};
    std::array<mcui::render::DrawCmd, CommandCount> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
};

}  // namespace view
