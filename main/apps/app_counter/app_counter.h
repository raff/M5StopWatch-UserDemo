/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "view/counter_view.h"
#include <apps/common/key_manager/key_manager.h>
#include <mooncake.h>
#include <memory>

/**
 * @brief Derived App
 *
 */
class AppCounter : public mooncake::AppAbility {
public:
    AppCounter();

    // Override lifecycle callbacks
    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    // Kept here so that the count survives leaving the app, until the next restart.
    model::Counter _counter;
    std::unique_ptr<view::CounterView> _view;
    std::unique_ptr<input::KeyManager> _key_manager;
};
