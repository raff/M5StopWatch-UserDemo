/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "model/countdown.h"
#include "view/countdown_view.h"
#include "view/setup_view.h"
#include <apps/common/key_manager/key_manager.h>
#include <mooncake.h>
#include <memory>

/**
 * @brief Derived App
 *
 */
class AppCountdown : public mooncake::AppAbility {
public:
    AppCountdown();

    // Override lifecycle callbacks
    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onSleeping() override;
    void onClose() override;

private:
    // Kept here so that the countdown goes on after leaving the app.
    model::Countdown _countdown;
    uint32_t _seconds    = 60;
    bool _show_hourglass = false;
    std::unique_ptr<view::CountdownSetupView> _setup_view;
    std::unique_ptr<view::CountdownView> _view;
    std::unique_ptr<input::KeyManager> _key_manager;

    void ringWhenFinished();
};
