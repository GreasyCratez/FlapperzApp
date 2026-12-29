// game.h - the rules: one bird, pipes with a gap, 240 steps a second. Knows nothing about drawing or sound.
// All places are screen pixels, y goes down. The numbers are those of the Flapperz instrument, made larger for the full screen.
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace fz {

struct Rng                                                   // the same number gives the same game, which the tests use
{
    uint32_t s = 1;
    explicit Rng(uint32_t seed = 1) : s(seed ? seed : 1) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    int below(int n) { return (int)((uint64_t)next() * (uint32_t)n >> 32); }
};

struct Game
{
    enum State { Ready, Fly, Fall, Over } state = Over;
    enum Event { Flap, Point, Tenth, Crash, Ground };
    enum { Easy, Normal, Turbo };
    static constexpr int Hz = 240;
    static constexpr float BirdX = 340, BirdR = 27, Floor = 690, Top = 42, PipeW = 124, Edge = 1280;
    struct Rule { float jump, gravity, speed, space, gap, step; };
    static const Rule& rule(int d) { static const Rule r[] = { { 353, 895, 240, 600, 268, 190 }, { 391, 1084, 300, 550, 236, 180 }, { 428, 1292, 360, 510, 218, 160 } }; return r[d]; }
    struct Pipe { float x = 0, mid = 0; bool passed = false; };      // x: left edge of the collar; mid: middle of the gap

    int hard = Normal, score = 0; float y = 330, v = 0, way = 0; double time = 0; std::vector<Pipe> pipes; std::vector<Event> events;

    void start(int difficulty, uint32_t seed)
    {
        hard = std::max(0, std::min(2, difficulty)); chance_ = Rng(seed); state = Ready; score = 0; y = 330; v = 0; way = 0; time = 0; since_ = rule(hard).space - 140; last_ = 340; pipes.clear(); events.clear();
    }
    void flap()
    {
        if (state != Ready && state != Fly) return;
        state = Fly; v = -rule(hard).jump; events.push_back(Flap);
    }
    float speed() const { return rule(hard).speed * (1 + std::min(.65f, (float)score * .015f)); }
    int level() const { return std::min(9, 1 + score / 5); }
    int medal() const { return score >= 50 ? 4 : score >= 30 ? 3 : score >= 15 ? 2 : score >= 5 ? 1 : 0; }

    void step()
    {
        const float dt = 1.f / Hz; const Rule& r = rule(hard); time += dt;
        if (state == Over) return;
        if (state == Ready) { y = 330 + 14 * (float)std::sin(time * 4.5); way += r.speed * dt; return; }
        v = std::min(state == Fall ? 1100.f : 788.f, v + (state == Fall ? 1900.f : r.gravity) * dt); y += v * dt;
        if (y < Top) { y = Top; v = std::max(0.f, v); }      // the sky is soft
        if (y > Floor - BirdR) { y = Floor - BirdR; if (state == Fly) events.push_back(Crash); events.push_back(Ground); state = Over; return; }
        if (state == Fall) return;
        const float move = speed() * dt; way += move; since_ += move;
        for (Pipe& p : pipes)
        {
            p.x -= move;
            if (hits(p)) { state = Fall; v = -330; events.push_back(Crash); return; }
            if (!p.passed && p.x + PipeW / 2 < BirdX) { p.passed = true; score = std::min(999, score + 1); events.push_back(score % 10 ? Point : Tenth); }
        }
        if (!pipes.empty() && pipes.front().x < -PipeW - 10) pipes.erase(pipes.begin());
        if (since_ >= r.space) { since_ -= r.space; last_ = next(); pipes.push_back({ Edge + 8 - since_, last_, false }); }
    }
    bool hits(const Pipe& p) const                           // the bird is a circle, a little smaller than it looks; the pipes are as drawn
    {
        const float half = rule(hard).gap / 2, l = p.x + 4, r = p.x + PipeW - 4, dx = BirdX < l ? l - BirdX : BirdX > r ? BirdX - r : 0;
        if (dx >= BirdR) return false;
        const float up = std::max(0.f, y - (p.mid - half)), down = std::max(0.f, p.mid + half - y);
        return dx * dx + up * up < BirdR * BirdR || dx * dx + down * down < BirdR * BirdR;
    }

private:
    float next()                                             // never further from the last gap than the bird can fly
    {
        const Rule& r = rule(hard); const float lo = r.gap / 2 + 72, hi = 632 - r.gap / 2, a = std::max(lo, last_ - r.step), b = std::min(hi, last_ + r.step); float m = last_;
        for (int k = 0; k < 6 && std::fabs(m - last_) < 45; ++k) m = a + (b - a) * (float)chance_.below(1001) / 1000;
        return m;
    }
    Rng chance_; float since_ = 0, last_ = 340;
};

} // namespace fz
