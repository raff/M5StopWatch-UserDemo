/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_launcher.h"

#include <hal/hal.h>
#include <mooncake_log.h>

void AppLauncher::onLauncherCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
    open();
}

void AppLauncher::onLauncherOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    auto& hal = GetHAL();

#ifndef STOPWATCH_LAUNCHER_PROFILE
    const bool needs_guide = _is_first_open && hal.shouldShowGuide();
    const bool show_guide  = needs_guide && view::draw_launcher_guide();
    if (needs_guide && !show_guide) {
        mclog::tagError(getAppInfo().name, "guide rendering failed");
    }
    if (_is_first_open) {
        hal.playBootSfx();
    }
    if (show_guide) {
        input::KeyManager keys;
        while (keys.update() != input::KeyEvent::GoHome) {
            hal.feedTheDog();
            hal.delay(50);
        }
    }
#endif
}

void AppLauncher::onLauncherRunning()
{
    if (!_view) {
#ifndef STOPWATCH_LAUNCHER_PROFILE
        if (_is_first_open && resumeLastApp()) {
            _is_first_open = false;
            return;
        }
#endif
        // Power can be cut at any time, so keep the saved app in step with what is on screen.
        GetHAL().setLastApp("");
        // Mooncake opens the launcher during installation, before the other apps are installed.
        _view          = std::make_unique<view::LauncherView>(getAppProps(), _last_app_id, _is_first_open);
        _is_first_open = false;
    }

    const int app_id = _view->update();
    if (app_id >= 0 && openApp(app_id)) {
        _last_app_id = app_id;
        GetHAL().setLastApp(mooncake::GetMooncake().getAppInfo(app_id).name);
        mclog::tagInfo(getAppInfo().name, "opening app {}", app_id);
    }
}

bool AppLauncher::resumeLastApp()
{
    auto& hal       = GetHAL();
    const auto name = hal.getLastApp();
    if (name.empty()) return false;

    // Holding a button while starting skips the app, in case it no longer works. Sampled twice for the debounce.
    hal.updateButtonStates();
    hal.delay(20);
    hal.updateButtonStates();
    if (hal.btnA.isPressed() || hal.btnB.isPressed()) {
        mclog::tagInfo(getAppInfo().name, "button held, not resuming {}", name);
        return false;
    }

    for (const auto& app : getAppProps()) {
        if (app.info.name == name && openApp(app.appID)) {
            _last_app_id = app.appID;
            mclog::tagInfo(getAppInfo().name, "resuming {}", name);
            return true;
        }
    }
    return false;
}

void AppLauncher::onLauncherClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    _view.reset();
}

void AppLauncher::onLauncherDestroy()
{
    mclog::tagInfo(getAppInfo().name, "on destroy");
}
