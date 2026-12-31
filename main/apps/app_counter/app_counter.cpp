/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_counter.h"
#include <icon_counter.h>
#include <hal/hal.h>
#include <mooncake.h>
#include <mooncake_log.h>

using namespace mooncake;

AppCounter::AppCounter()
{
    setAppInfo().name = "Counter";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_counter);
}

// Called when the App is installed
void AppCounter::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppCounter::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    _key_manager = std::make_unique<input::KeyManager>();

    _view = std::make_unique<view::CounterView>(_counter);
}

void AppCounter::onRunning()
{
    GetHAL().updateButtonStates();
    if (_key_manager && _key_manager->update(false) == input::KeyEvent::GoHome) {
        close();
        return;
    }

    _view->update();
}

void AppCounter::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _key_manager.reset();

    _view.reset();
}
