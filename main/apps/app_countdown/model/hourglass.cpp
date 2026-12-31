/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hourglass.h"
#include <algorithm>
#include <cmath>

namespace model {
namespace {

// Scaled from the FluidBox water settings to this particle spacing, with one step as the unit of time.
constexpr float Gravity         = 0.20f;
constexpr float Shake           = 0.25f;
constexpr float Pressure        = 0.55f;
constexpr float NearPressure    = 1.10f;
constexpr float MaxDisplacement = 1.0f;
constexpr float Viscosity       = 0.16f;
constexpr float Viscosity2      = 0.10f;
constexpr float WallFriction    = 0.96f;
constexpr float MaxSpeed        = 7.0f;
constexpr float LowPass         = 0.12f;
// Keep the sand running down the screen however the watch is held: tilting only moves it sideways.
constexpr float MaxTilt = 0.55f;
// Room kept between the two halves around the gate.
constexpr float GateGap = 2.0f;

}  // namespace

float Hourglass::wall(float y)
{
    // Distance from the neck, 0 to 1: a narrow neck that opens into straight sides, with rounded ends.
    const float t    = std::min(std::abs(y) / HalfHeight, 1.0f);
    const float s    = std::min(t / 0.72f, 1.0f);
    const float open = s * s * (3.0f - 2.0f * s);
    const float end  = std::max(0.0f, (t - 0.88f) / 0.12f);
    const float full = HalfWidth - 16.0f * (1.0f - std::sqrt(1.0f - end * end));
    return NeckRadius + (full - NeckRadius) * open;
}

int Hourglass::cellX(float x)
{
    return std::clamp(int((x + HalfWidth) / Reach), 0, GridX - 1);
}

int Hourglass::cellY(float y)
{
    return std::clamp(int((y + HalfHeight) / Reach), 0, GridY - 1);
}

void Hourglass::reset(float progress)
{
    // Density of a relaxed lattice, as FluidBox does.
    _rest_density   = 0;
    const int reach = int(std::ceil(Reach / Spacing));
    for (int x = -reach; x <= reach; ++x) {
        for (int y = -reach; y <= reach; ++y) {
            const float distance = Spacing * std::sqrt(float(x * x + y * y));
            if (distance == 0 || distance >= Reach) continue;
            const float q = 1.0f - distance / Reach;
            _rest_density += q * q;
        }
    }

    _passed        = std::clamp(int(progress * ParticleCount), 0, ParticleCount);
    const auto put = [this](int first, int last, float bottom, bool below) {
        int index = first;
        // Fill rows upwards from the bottom of each half.
        for (float y = bottom; index < last && y > bottom - HalfHeight + Spacing; y -= Spacing * 0.9f) {
            const float half = std::max(0.0f, wall(y) - ParticleRadius - 1.0f);
            const int count  = 1 + 2 * int(half / Spacing);
            for (int i = 0; i < count && index < last; ++i) {
                auto& p = _particles[index];
                // A little noise keeps the rows from balancing on top of each other.
                const float noise = float((index * 7919) % 17 - 8) * 0.05f;
                p                 = {};
                p.x               = float(i - count / 2) * Spacing + noise;
                p.y               = y;
                p.below           = below;
                ++index;
            }
        }
        for (; index < last; ++index) {
            _particles[index]       = {};
            _particles[index].x     = float(index % 9 - 4) * Spacing;
            _particles[index].y     = bottom - HalfHeight * 0.8f;
            _particles[index].below = below;
        }
    };
    put(0, _passed, HalfHeight - ParticleRadius, true);
    put(_passed, ParticleCount, -GateGap - ParticleRadius, false);
    _gravity_x      = 0;
    _gravity_y      = Gravity;
    _low_pass_ready = false;
}

void Hourglass::setAcceleration(float x, float y)
{
    if (!std::isfinite(x) || !std::isfinite(y)) return;
    if (!_low_pass_ready) {
        _low_pass_x     = x;
        _low_pass_y     = y;
        _low_pass_ready = true;
    }
    _low_pass_x += LowPass * (x - _low_pass_x);
    _low_pass_y += LowPass * (y - _low_pass_y);
    // The sensor measures the support against gravity, so everything is felt the other way round.
    const float tilt = std::clamp(-_low_pass_x, -MaxTilt, MaxTilt);
    _gravity_x       = tilt * Gravity - std::clamp(x - _low_pass_x, -2.0f, 2.0f) * Shake;
    _gravity_y       = std::sqrt(1.0f - tilt * tilt) * Gravity - std::clamp(y - _low_pass_y, -2.0f, 2.0f) * Shake;
}

void Hourglass::letThrough(float progress)
{
    const int target = std::clamp(int(progress * ParticleCount), 0, ParticleCount);
    // Spread out what is left of a short timer, or two particles would start in the same place.
    for (int moved = 0; _passed < target && moved < 2; ++moved) {
        Particle* lowest = nullptr;
        for (auto& p : _particles) {
            if (!p.below && (!lowest || p.y > lowest->y)) lowest = &p;
        }
        if (!lowest) return;
        lowest->below = true;
        lowest->x     = float(_passed % 3 - 1) * 1.5f;
        lowest->y     = GateGap + ParticleRadius * (1 + moved);
        lowest->vx    = 0;
        lowest->vy    = 1.0f;
        ++_passed;
    }
}

void Hourglass::findPairs()
{
    _cell_head.fill(-1);
    for (int i = 0; i < ParticleCount; ++i) {
        auto& p        = _particles[i];
        auto& head     = _cell_head[cellY(p.y) * GridX + cellX(p.x)];
        _cell_next[i]  = head;
        head           = int16_t(i);
        p.density      = 0;
        p.near_density = 0;
    }

    _pair_count = 0;
    for (int i = 0; i < ParticleCount; ++i) {
        auto& a      = _particles[i];
        const int cx = cellX(a.x);
        const int cy = cellY(a.y);
        for (int ny = std::max(cy - 1, 0); ny <= std::min(cy + 1, GridY - 1); ++ny) {
            for (int nx = std::max(cx - 1, 0); nx <= std::min(cx + 1, GridX - 1); ++nx) {
                for (int j = _cell_head[ny * GridX + nx]; j >= 0; j = _cell_next[j]) {
                    if (j <= i) continue;
                    auto& b = _particles[j];
                    // The glass is between them.
                    if (a.below != b.below) continue;
                    const float dx      = b.x - a.x;
                    const float dy      = b.y - a.y;
                    const float squared = dx * dx + dy * dy;
                    if (squared >= Reach * Reach || squared < 1.0e-6f) continue;
                    if (_pair_count == MaxPairs) return;
                    _pairs[_pair_count++] = {uint16_t(i), uint16_t(j)};

                    const float distance = std::sqrt(squared);
                    const float q        = 1.0f - distance / Reach;
                    a.density += q * q;
                    b.density += q * q;
                    a.near_density += q * q * q;
                    b.near_density += q * q * q;

                    const float ux      = dx / distance;
                    const float uy      = dy / distance;
                    const float closing = (a.vx - b.vx) * ux + (a.vy - b.vy) * uy;
                    if (closing <= 0) continue;
                    const float change =
                        std::min(0.5f * q * (Viscosity * closing + Viscosity2 * closing * closing), 0.5f * closing);
                    a.x -= change * ux;
                    a.y -= change * uy;
                    b.x += change * ux;
                    b.y += change * uy;
                }
            }
        }
    }
}

void Hourglass::relax()
{
    for (int i = 0; i < _pair_count; ++i) {
        auto& a             = _particles[_pairs[i].a];
        auto& b             = _particles[_pairs[i].b];
        const float dx      = b.x - a.x;
        const float dy      = b.y - a.y;
        const float squared = dx * dx + dy * dy;
        if (squared >= Reach * Reach || squared < 1.0e-6f) continue;
        const float distance = std::sqrt(squared);
        const float q        = 1.0f - distance / Reach;
        const float pressure = Pressure * (a.density + b.density - 2 * _rest_density);
        const float near     = NearPressure * (a.near_density + b.near_density);
        const float move =
            std::clamp(0.5f * (pressure * q + near * q * q), -MaxDisplacement, MaxDisplacement) / distance;
        a.x -= dx * move;
        a.y -= dy * move;
        b.x += dx * move;
        b.y += dy * move;
    }
}

void Hourglass::collide(Particle& p) const
{
    const float low  = p.below ? GateGap + ParticleRadius : -HalfHeight + ParticleRadius;
    const float high = p.below ? HalfHeight - ParticleRadius : -GateGap - ParticleRadius;
    if (p.y < low || p.y > high) {
        p.y  = std::clamp(p.y, low, high);
        p.vy = 0;
        p.vx *= WallFriction;
    }

    // Push out along the slope of the glass.
    const float half    = wall(p.y);
    const float slope   = (wall(p.y + 0.5f) - wall(p.y - 0.5f));
    const float length  = std::sqrt(1.0f + slope * slope);
    const float side    = p.x < 0 ? -1.0f : 1.0f;
    const float outside = (std::abs(p.x) - half) / length + ParticleRadius;
    if (outside <= 0) return;
    const float nx = side / length;
    const float ny = -slope / length;
    p.x -= nx * outside;
    p.y = std::clamp(p.y - ny * outside, low, high);
    // The neck is narrower than the slope can correct in one go.
    const float limit = std::max(wall(p.y) - ParticleRadius, 0.5f);
    p.x               = std::clamp(p.x, -limit, limit);
    const float speed = p.vx * nx + p.vy * ny;
    if (speed > 0) {
        p.vx -= speed * nx;
        p.vy -= speed * ny;
    }
    p.vx *= WallFriction;
    p.vy *= WallFriction;
}

void Hourglass::step(float progress)
{
    letThrough(progress);
    for (auto& p : _particles) {
        p.vx += _gravity_x;
        p.vy += _gravity_y;
        p.previous_x = p.x;
        p.previous_y = p.y;
        p.x += p.vx;
        p.y += p.vy;
    }
    findPairs();
    relax();
    for (auto& p : _particles) {
        p.vx = std::clamp(p.x - p.previous_x, -MaxSpeed, MaxSpeed);
        p.vy = std::clamp(p.y - p.previous_y, -MaxSpeed, MaxSpeed);
        if (!std::isfinite(p.x + p.y)) {
            reset(progress);
            return;
        }
        collide(p);
    }
}

}  // namespace model
