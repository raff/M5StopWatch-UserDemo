/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace badge::config_ap {

struct SlotState {
    std::size_t slot = 0;
    bool hasImage    = false;
    bool isActive    = false;
};

struct BadgeState {
    std::size_t slotCount  = 0;
    std::size_t activeSlot = 0;
    std::vector<SlotState> slots;
};

struct UploadRequest {
    std::size_t slot = 0;
    std::vector<uint8_t> data;
};

using UploadHandler    = std::function<bool(const UploadRequest&, std::string&)>;
using StateHandler     = std::function<BadgeState()>;
using ImageHandler     = std::function<bool(std::size_t, std::vector<uint8_t>&, std::string&)>;
using SetActiveHandler = std::function<bool(std::size_t, std::string&)>;
using DeleteHandler    = std::function<bool(std::size_t, std::string&)>;

struct Callbacks {
    UploadHandler onUpload;
    StateHandler onGetState;
    ImageHandler onGetImage;
    SetActiveHandler onSetActive;
    DeleteHandler onDelete;
};

struct Options {
    bool wifiEnabled = true;           // Off: USB only, no access point is started.
    std::function<bool()> shouldExit;  // Polled from the calling task while the editor is open.
};

/** Blocks until the page or shouldExit ends the session. Returns false if it could not start. */
bool run(const std::function<void(std::string_view)>& onLog, const Callbacks& callbacks, const Options& options);

}  // namespace badge::config_ap
