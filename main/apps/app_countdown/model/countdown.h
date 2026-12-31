/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <algorithm>
#include <cstdint>

namespace model {

// Every call takes the current time in milliseconds.
class Countdown {
public:
    enum class State { Idle, Running, Paused, Finished };

    void start(uint32_t duration_ms, uint32_t now)
    {
        if (duration_ms == 0) return;
        _duration   = duration_ms;
        _remaining  = duration_ms;
        _started_at = now;
        _state      = State::Running;
    }
    void pause(uint32_t now)
    {
        if (_state != State::Running) return;
        _remaining = remaining(now);
        _state     = State::Paused;
    }
    void resume(uint32_t now)
    {
        if (_state != State::Paused) return;
        _started_at = now;
        _state      = State::Running;
    }
    void cancel()
    {
        _state = State::Idle;
    }
    // Returns true once, when the time is up.
    bool update(uint32_t now)
    {
        if (_state != State::Running || remaining(now) > 0) return false;
        _remaining = 0;
        _state     = State::Finished;
        return true;
    }

    State state() const
    {
        return _state;
    }
    uint32_t duration() const
    {
        return _duration;
    }
    uint32_t remaining(uint32_t now) const
    {
        if (_state != State::Running) return _remaining;
        return _remaining - std::min(now - _started_at, _remaining);
    }
    // Rounded up, so that zero is shown only when the time is up.
    uint32_t remainingSeconds(uint32_t now) const
    {
        return (remaining(now) + 999) / 1000;
    }
    // 0 at the start, 1 when the time is up.
    float progress(uint32_t now) const
    {
        return _duration == 0 ? 0.0f : 1.0f - float(remaining(now)) / float(_duration);
    }

private:
    State _state         = State::Idle;
    uint32_t _duration   = 0;
    uint32_t _remaining  = 0;
    uint32_t _started_at = 0;
};

}  // namespace model
