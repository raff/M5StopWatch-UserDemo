/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace model {

/**
 * Particles running through an hourglass.
 *
 * A 2D version of the FluidBox solver (see app_fluidbox/THIRD_PARTY_NOTICES.md): neighbour grid, double density
 * relaxation and pairwise viscosity. The neck is a gate that lets particles through at the pace of the timer, so the
 * last one falls exactly when the time is up.
 *
 * The origin is the centre of the neck, x to the right and y down, in pixels. Velocities are in pixels per step.
 */
class Hourglass {
public:
    static constexpr int ParticleCount    = 330;
    static constexpr int StepsPerSecond   = 60;
    static constexpr float HalfWidth      = 100.0f;
    static constexpr float HalfHeight     = 150.0f;
    static constexpr float NeckRadius     = 7.0f;
    static constexpr float ParticleRadius = 4.5f;

    struct Particle {
        float x, y;
        float vx, vy;
        float previous_x, previous_y;
        float density, near_density;
        bool below;
    };

    // Places the particles as they would be after this much of the time has passed.
    void reset(float progress);
    // Acceleration in g, on the display axes.
    void setAcceleration(float x, float y);
    void step(float progress);

    // Half the inside width of the glass.
    static float wall(float y);

    const std::array<Particle, ParticleCount>& particles() const
    {
        return _particles;
    }

private:
    static constexpr float Spacing = 7.5f;
    static constexpr float Reach   = 12.5f;
    static constexpr int GridX     = int(2 * HalfWidth / Reach) + 1;
    static constexpr int GridY     = int(2 * HalfHeight / Reach) + 1;
    static constexpr int MaxPairs  = ParticleCount * 14;

    struct Pair {
        uint16_t a, b;
    };

    std::array<Particle, ParticleCount> _particles{};
    std::array<Pair, MaxPairs> _pairs{};
    std::array<int16_t, GridX * GridY> _cell_head{};
    std::array<int16_t, ParticleCount> _cell_next{};
    int _pair_count      = 0;
    int _passed          = 0;
    float _rest_density  = 0;
    float _gravity_x     = 0;
    float _gravity_y     = 0;
    float _low_pass_x    = 0;
    float _low_pass_y    = 0;
    bool _low_pass_ready = false;

    void letThrough(float progress);
    void findPairs();
    void relax();
    void collide(Particle& particle) const;
    static int cellX(float x);
    static int cellY(float y);
};

}  // namespace model
