/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_countdown.h"
#include <apps/app_alarm_clock/view/trigger_alarm.h>
#include <hal/hal.h>
#include <icon_countdown.h>
#include <mooncake.h>
#include <mooncake_log.h>
#include <algorithm>

using namespace mooncake;

AppCountdown::AppCountdown()
{
    setAppInfo().name = "Countdown";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_countdown);
}

// Called when the App is installed
void AppCountdown::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
    _seconds        = std::clamp(GetHAL().getCountdownSeconds(), 1, 24 * 60 * 60 - 1);
    _show_hourglass = GetHAL().getCountdownHourglass();
}

void AppCountdown::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    _key_manager = std::make_unique<input::KeyManager>();
}

void AppCountdown::onRunning()
{
    auto& hal = GetHAL();
    hal.updateButtonStates();
    if (_key_manager && _key_manager->update(false) == input::KeyEvent::GoHome) {
        close();
        return;
    }
    ringWhenFinished();

    if (_countdown.state() == model::Countdown::State::Idle) {
        _view.reset();
        if (!_setup_view) _setup_view = std::make_unique<view::CountdownSetupView>(_seconds);
        if (_setup_view->update()) {
            _seconds = _setup_view->seconds();
            hal.setCountdownSeconds(_seconds);
            _countdown.start(_seconds * 1000, hal.millis());
            mclog::tagInfo(getAppInfo().name, "start, seconds: {}", _seconds);
        }
    } else {
        _setup_view.reset();
        if (!_view) _view = std::make_unique<view::CountdownView>(_countdown, _show_hourglass);
        const bool hourglass = _show_hourglass;
        _view->update();
        if (_show_hourglass != hourglass) hal.setCountdownHourglass(_show_hourglass);
    }
}

void AppCountdown::onSleeping()
{
    ringWhenFinished();
}

void AppCountdown::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _key_manager.reset();
    _setup_view.reset();
    _view.reset();
}

void AppCountdown::ringWhenFinished()
{
    auto& hal = GetHAL();
    if (!_countdown.update(hal.millis())) return;
    mclog::tagInfo(getAppInfo().name, "time is up");

    // Like the alarms, this takes over the screen whatever app is open.
    auto trigger_view = std::make_unique<view::AlarmTriggerView>("00:00", "Time's up");
    hal.startAlarm();
    // Any button stops it too. Wait for the release, or the app underneath would take it as its own.
    bool pressed = false;
    while (!trigger_view->update()) {
        hal.feedTheDog();
        hal.updateButtonStates();
        if (hal.btnA.wasPressed() || hal.btnB.wasPressed()) {
            pressed = true;
            hal.stopAlarm();
        }
        if (pressed && hal.btnA.isReleased() && hal.btnB.isReleased()) break;
        hal.delay(10);
    }
    hal.stopAlarm();
    hal.invalidateMooncakeFrame();
    _countdown.cancel();
}
