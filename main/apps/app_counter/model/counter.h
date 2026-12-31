/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <algorithm>

namespace model {

class Counter {
public:
    static constexpr int MaxCount = 9999;
    static constexpr int MaxStep  = 99;

    // Each call returns true if the value changed.
    bool stepUp()
    {
        return assign(_count, std::min(_count + _step, MaxCount));
    }
    bool stepDown()
    {
        return assign(_count, std::max(_count - _step, 0));
    }
    bool reset()
    {
        return assign(_count, 0);
    }
    bool changeStep(int delta)
    {
        return assign(_step, std::clamp(_step + delta, 1, MaxStep));
    }
    bool resetStep()
    {
        return assign(_step, 1);
    }

    int count() const
    {
        return _count;
    }
    int step() const
    {
        return _step;
    }

private:
    int _count = 0;
    int _step  = 1;

    static bool assign(int& value, int next)
    {
        if (value == next) return false;
        value = next;
        return true;
    }
};

}  // namespace model
