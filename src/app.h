// app.h - Flapperz itself: the pages, the world on the screen, settings, best results. Knows nothing about the MPC's hardware:
// main.cpp (MPC) and web.cpp (browser) feed it presses and touches and show what it drew.
// SPDX-License-Identifier: MIT
#pragma once
#include "audio.h"
#include "controls.h"
#include "game.h"
#include <cstdio>
#include <sstream>

namespace fz {

class App
{
public:
    Canvas frame; std::array<std::array<bool, TilesY>, TilesX> changed{};     // the picture, and which squares of it are new
    std::array<uint32_t, 16> lights{}; bool quit = false, saveNow = false, flip = false, byModel = false, simple = false;      // simple: the far world stands still, for a slow MPC
    Controls controls; Game game;

    App(const Pack& p, Mixer& m, uint32_t seed) : pack_(p), mix_(m), seed_(seed), chance_(seed ^ 0x5bd1e995u)
    {
        small_ = &p.fonts.at("small"); text_ = &p.fonts.at("text"); label_ = &p.fonts.at("label"); head_ = &p.fonts.at("head"); volume(); go(Title);
    }

    // --- in ---------------------------------------------------------------------------------------------------------
    void key(int code, bool down)                            // every pad, key and button does the one thing the page is for
    {
        const int pad = controls.padOf(code); if (pad >= 0) padDown_[(size_t)pad] = down;
        if (!down || !Controls::counts(code)) return;
        if (pad >= 0) lastPad_ = pad;
        switch (page_)
        {
        case Play: flap(); break;
        case Title: begin(); break;
        case Ended: if (now_ - pageTime_ > .6) begin(); break;      // not by the flap that came too late
        case Paused: press(Resume); break;
        case Scores: case Options: press(ToTitle); break;
        case Leave: break;                                   // closing the app takes a finger on the screen
        }
    }
    enum { TouchDown, TouchMove, TouchUp };
    void touch(int what, int x, int y)
    {
        if (what != TouchDown) return;
        if (page_ == Play) { if (x >= 1140 && y < 136) pause(); else flap(); return; }
        for (const Button& b : buttons_) if (x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h) { press(b.id); return; }
    }

    // --- once a picture ---------------------------------------------------------------------------------------------
    void advance(float dt)
    {
        dt = std::max(0.f, std::min(.1f, dt)); now_ += dt;
        if (page_ == Play) play(dt);
        for (Bit& b : bits_) { b.life -= dt; b.vy += b.weight * dt; b.x += b.vx * dt; b.y += b.vy * dt; if (b.kind == Feather) b.vx *= 1 - 1.6f * dt; }
        bits_.erase(std::remove_if(bits_.begin(), bits_.end(), [](const Bit& b) { return b.life <= 0; }), bits_.end());
        flash_ = std::max(0.f, flash_ - dt * 5); shake_ = std::max(0.f, shake_ - dt * 2.6f); pop_ = std::max(0.f, pop_ - dt * 5); wing_ += dt; padFlash_ = std::max(0.f, padFlash_ - dt * 4);
        draw(); shineOnPads();
    }

    // "picture": only when the player chose otherwise than the model needs (byModel). "turned" is from older versions: 0 meant "never touched"
    std::string save() const
    {
        std::ostringstream o; o << "flapperz 1\nlevel " << hard_ << "\nsound " << sound_ << "\nsky " << sky_ << "\nlights " << lamps_ << (flip == byModel ? "" : flip ? "\npicture 1" : "\npicture 0") << "\n";
        for (auto& b : best_) if (b.score > 0) o << "best " << b.score << " " << b.hard << "\n";
        return o.str();
    }
    void load(const std::string& s)
    {
        std::istringstream lines(s); std::string l; const auto in = [](long v, long hi) { return (int)std::max(0L, std::min(hi, v)); };
        if (!std::getline(lines, l) || l.compare(0, 10, "flapperz 1")) return;
        best_ = {};
        while (std::getline(lines, l))
        {
            std::istringstream w(l); std::string k; long a = 0, b = 0; if (!(w >> k >> a)) continue; if (!(w >> b)) b = 1;
            if (k == "level") hard_ = in(a, 2); else if (k == "sound") sound_ = in(a, 3); else if (k == "sky") sky_ = in(a, 3); else if (k == "lights") lamps_ = in(a, 3); else if (k == "turned") flip = flip || a; else if (k == "picture") flip = a != 0;
            else if (k == "best" && a > 0) enter({ in(a, 999), in(b, 2) });
        }
        volume(); if (sky_ < 3) theme_ = sky_;
        go(Title);
    }
    void show(const std::string& page)                       // for the tests and the pictures
    {
        if (page == "title") go(Title); else if (page == "scores") go(Scores); else if (page == "options") go(Options); else if (page == "leave") go(Leave); else if (page == "play") begin(); else if (page == "pause") pause();
        else if (page == "sky0" || page == "sky1" || page == "sky2") { theme_ = page[3] - '0'; repaint_ = true; }
    }
    bool playing() const { return page_ == Play; }
    std::string pageName() const { static const char* n[] = { "title", "play", "paused", "ended", "scores", "options", "leave" }; return n[page_]; }

private:
    enum Page { Title, Play, Paused, Ended, Scores, Options, Leave };
    enum Id { ToPlay = 1, ToScores, ToOptions, ToLeave, ToTitle, Resume, LeaveNow, Clear, ClearYes, Choice = 100 };      // Choice + row * 10 + which
    enum Look { Red, Yellow, Teal, Navy };
    enum Kind { Feather, Spark };
    struct Button { int x, y, w, h, id; Look look; bool big; std::string label; };
    struct Bit { float x, y, vx, vy, life, all, weight; Kind kind; int turn; uint32_t colour; };
    struct Best { int score = 0, hard = 1; };
    static constexpr uint32_t Ink = 0xfff6e8, Soft = 0xc4cde8, Gold = 0xffd450, Dark = 0x2a1606;
    static constexpr int HillY = 470, GroundY = 650, PanelX = 160, PanelY = 60;
    static constexpr int Cell = 132, HeroCell = 420;

    const Picture& pic(const std::string& n) const { return pack_.pictures.at(n); }
    const Picture& themed(const char* n) const { return pic(n + std::to_string(theme_)); }
    void volume() { static const float v[] = { 0, .05f, .13f, .35f }; mix_.effects.store(v[sound_]); mix_.music.store(0); }
    static const char* hardName(int h) { static const char* n[] = { "Easy", "Normal", "Turbo" }; return n[h]; }

    // --- pages ------------------------------------------------------------------------------------------------------
    void go(Page p)
    {
        if (p != page_) { pageTime_ = now_; if (p != Ended && p != Paused && p != Play) bits_.clear(); }
        page_ = p; buttons_.clear(); repaint_ = true;
        const auto big = [&](int x, int y, int id, Look l, const std::string& s) { buttons_.push_back({ x, y, 480, 140, id, l, true, s }); };
        const auto little = [&](int x, int y, int id, Look l, const std::string& s) { buttons_.push_back({ x, y, 240, 108, id, l, false, s }); };
        switch (p)
        {
        case Title: big(740, 266, ToPlay, Red, "PLAY"); little(740, 402, ToScores, Yellow, "Scores"); little(980, 402, ToOptions, Teal, "Options"); big(740, 506, ToLeave, Navy, "Back to the MPC"); break;
        case Play: break;
        case Paused: big(400, 196, Resume, Red, "Continue"); big(400, 336, ToPlay, Yellow, "Start again"); big(400, 476, ToTitle, Navy, "Main menu"); break;
        case Ended: big(252, 494, ToPlay, Red, "Play again"); little(770, 508, ToTitle, Navy, "Main menu"); break;
        case Scores: little(252, 526, ToTitle, Navy, "Back"); if (best_[0].score) little(788, 526, asking_ ? ClearYes : Clear, asking_ ? Red : Navy, asking_ ? "Really?" : "Clear"); break;
        case Options:
        {
            const char* names[5][4] = { { "Easy", "Normal", "Turbo", "" }, { "Off", "Low", "Medium", "High" }, { "Morning", "Sunset", "Night", "All three" }, { "Off", "Low", "Medium", "High" }, { "Normal", "Turned", "", "" } };
            const int is[5] = { hard_, sound_, sky_, lamps_, flip ? 1 : 0 };
            for (int r = 0; r < 5; ++r) for (int c = 0; c < 4; ++c) if (*names[r][c]) little(290 + c * 240, 118 + r * 108, Choice + r * 10 + c, is[r] == c ? Yellow : Navy, names[r][c]);
            little(40, 674, ToTitle, Red, "Done"); break;
        }
        case Leave: big(400, 330, LeaveNow, Red, "Back to the MPC"); big(400, 476, ToTitle, Teal, "Stay here"); break;
        }
    }
    void press(int id)
    {
        if (id != Clear && id != ClearYes) asking_ = false;
        if (id >= Choice)
        {
            const int r = (id - Choice) / 10, c = (id - Choice) % 10;
            if (r == 0) hard_ = c; else if (r == 1) sound_ = c; else if (r == 2) { sky_ = c; if (c < 3) theme_ = c; } else if (r == 3) lamps_ = c; else flip = c != 0;
            volume(); mix_.play("point"); saveNow = true; go(Options); return;
        }
        if (id != ToPlay && id != Resume) mix_.play("click");
        switch (id)
        {
        case ToPlay: begin(); break; case ToScores: go(Scores); break; case ToOptions: go(Options); break; case ToLeave: go(Leave); break; case ToTitle: go(Title); break;
        case Resume: go(Play); resting_ = 1.2f; break;       // a moment to find the bird again
        case Clear: asking_ = true; go(Scores); break; case ClearYes: best_ = {}; asking_ = false; saveNow = true; go(Scores); break;
        case LeaveNow: quit = true; break;
        }
    }
    void pause() { if (page_ == Play && (game.state == Game::Ready || game.state == Game::Fly)) { mix_.play("click"); go(Paused); } }

    // --- playing ----------------------------------------------------------------------------------------------------
    void begin()
    {
        if (sky_ < 3) theme_ = sky_; else if (played_) theme_ = (theme_ + 1) % 3;
        played_ = true; seed_ = seed_ * 1664525u + 1013904223u + (uint32_t)(now_ * 1000); game.start(hard_, seed_ >> 3); steps_ = 0; tilt_ = 0; spin_ = 0; resting_ = 0; newBest_ = false; place_ = -1; overAt_ = -1; bits_.clear(); flash_ = shake_ = pop_ = 0; mix_.play("flap"); go(Play);
    }
    void flap() { if (resting_ > 0) { resting_ = 0; } game.flap(); }
    void play(float dt)
    {
        if (resting_ > 0) { resting_ -= dt; events(); return; }
        if (hold_ > 0) { hold_ -= dt; return; }              // the picture stands still for a blink when the bird hits something
        for (steps_ += dt * Game::Hz; steps_ >= 1 && hold_ <= 0; steps_ -= 1) { game.step(); if (!game.events.empty()) events(); }
        if (game.state == Game::Fall) spin_ += dt * 15;
        const float want = game.state == Game::Ready ? 0 : game.v < 0 ? 1 : 1 - std::min(1.f, game.v / 760) * 5.2f; tilt_ += (want - tilt_) * std::min(1.f, dt * (want > tilt_ ? 22 : 7));
        if (game.state == Game::Over) { if (overAt_ < 0) overAt_ = now_; else if (now_ - overAt_ > .55) go(Ended); }
        if (game.state == Game::Fly || game.state == Game::Ready) watch(dt);
    }
    void watch(float dt)                                     // too slow for a second or so: let the hills and clouds stand still
    {
        if (simple) return;
        lateness_ += (dt - lateness_) * .02f; if (lateness_ > .0235f && ++lateFor_ > 45) { simple = true; repaint_ = true; } else if (lateness_ <= .0235f) lateFor_ = 0;
    }
    void events()
    {
        for (const auto e : game.events) switch (e)
        {
        case Game::Flap: mix_.play("flap"); wing_ = 0; padFlash_ = 1; feathers(2, 90); break;
        case Game::Point: case Game::Tenth: mix_.play(e == Game::Tenth ? "level" : "score"); pop_ = 1; for (int i = 0; i < (e == Game::Tenth ? 26 : 9); ++i) spark(Game::BirdX, game.y, Gold, e == Game::Tenth ? 420.f : 240.f); break;
        case Game::Crash:
            newBest_ = game.score > best_[0].score; place_ = enter({ game.score, game.hard }); saveNow = true; mix_.play(newBest_ ? "crashbest" : "crash"); flash_ = 1; shake_ = 1; hold_ = .06f; feathers(22, 420); break;
        case Game::Ground: feathers(6, 200); shake_ = std::max(shake_, .5f); break;
        }
        game.events.clear();
    }
    float some(float a, float b) { return a + (b - a) * (float)chance_.below(1001) / 1000; }
    void feathers(int n, float v) { for (int i = 0; i < n; ++i) { const float a = some(0, 6.283f), q = v * some(.3f, 1), l = some(.6f, 1.2f); bits_.push_back({ Game::BirdX - 18, game.y, q * std::cos(a) - 60, q * std::sin(a), l, l, 130, Feather, chance_.below(8), (uint32_t)chance_.below(3) }); } }
    void spark(float x, float y, uint32_t c, float v) { const float a = some(0, 6.283f), q = v * some(.3f, 1), l = some(.25f, .6f); bits_.push_back({ x + 46 * std::cos(a), y + 46 * std::sin(a), q * std::cos(a), q * std::sin(a), l, l, 200, Spark, 0, c }); }
    int enter(Best b)                                        // place in the list, 0 is the best; -1 did not make it
    {
        if (b.score > 0) for (int i = 0; i < 5; ++i) if (b.score > best_[(size_t)i].score) { for (int j = 4; j > i; --j) best_[(size_t)j] = best_[(size_t)j - 1]; best_[(size_t)i] = b; return i; }
        return -1;
    }

    // --- drawing ----------------------------------------------------------------------------------------------------
    void draw()
    {
        changed = {}; const bool moves = page_ == Play || page_ == Title;
        if (repaint_) { paint(); repaint_ = false; for (auto& r : base_.touched) r.fill(true); }
        // Put back what was drawn over last time. The lowest rows are always under the solid earth while it moves: no need there.
        const int rows = moves ? (GroundY + 40 + 8 + TileN - 1) / TileN : TilesY;
        for (int i = 0; i < TilesX; ++i) for (int j = 0; j < TilesY; ++j) if (frame.touched[(size_t)i][(size_t)j] || base_.touched[(size_t)i][(size_t)j]) { if (j < rows) frame.copyTile(base_, i, j); changed[(size_t)i][(size_t)j] = true; }
        frame.touched = {}; base_.touched = {};
        if (page_ == Play) world(frame, true); else if (page_ == Title) front();
        bits();
        if (page_ == Play) over();
        if (page_ == Ended && newBest_) for (int k = 0; k < 2 && now_ - pageTime_ < 1.6; ++k) spark(some(300, 980), some(110, 400), k ? Gold : 0xff7a50, 200);
        for (int i = 0; i < TilesX; ++i) for (int j = 0; j < TilesY; ++j) if (frame.touched[(size_t)i][(size_t)j]) changed[(size_t)i][(size_t)j] = true;
    }
    static void strip(Canvas& c, const Picture& p, float way, int y)      // a band that repeats every 1280
    {
        const int x = (int)std::fmod(way, (float)ScreenW); c.draw(p, x, 0, ScreenW - x, p.h, 0, y); if (x) c.draw(p, 0, 0, x, p.h, ScreenW - x, y);
    }
    void clouds(Canvas& c)
    {
        static const int place[4][3] = { { 60, 96, 0 }, { 560, 190, 1 }, { 960, 70, 2 }, { 1420, 230, 1 } }; const Picture& p = themed("clouds");
        for (auto& q : place) { float x = std::fmod((float)q[0] - game.way * .10f, 1740.f); if (x < -300) x += 1740; c.draw(p, q[2] * 300, 0, 300, 150, (int)x, q[1]); }
    }
    void far(Canvas& c) { clouds(c); strip(c, themed("hills"), game.way * .30f, HillY); }
    void world(Canvas& c, bool live)
    {
        const int down = live && shake_ > 0 ? (int)(7 * shake_ * std::fabs(std::sin(now_ * 55))) : 0;
        if (!simple || !live) far(c);
        strip(c, themed("lawn"), game.way, GroundY + down);
        const Picture &lo = themed("pipeup"), &hi = themed("pipedown"); const float half = Game::rule(game.hard).gap / 2;
        for (const auto& p : game.pipes)
        {
            const int x = (int)std::lround(p.x) - (lo.w - (int)Game::PipeW) / 2, a = (int)std::lround(p.mid - half) + down, b = (int)std::lround(p.mid + half) + down;
            c.draw(hi, 0, 0, hi.w, hi.h, x, a - hi.h); c.draw(lo, 0, 0, lo.w, std::min(lo.h, GroundY + 44 - b), x, b);
        }
        strip(c, themed("earth"), game.way, GroundY + 40 + down);
        bird(c, down);
    }
    void bird(Canvas& c, int down)
    {
        const bool hurt = game.state == Game::Fall || game.state == Game::Over; int row, col;
        if (hurt) { row = 4; col = game.state == Game::Over ? 6 : (int)spin_ % 12; }
        else
        {
            static const int beat[] = { 2, 3, 0, 1, 2, 3, 0, 1 }; const float t = wing_ * 17; row = t < 8 ? beat[(int)t] : (int)(now_ * 7) % 4;      // a quick double beat after each flap, then an easy one
            col = std::max(0, std::min(11, (int)std::lround(2.9f - tilt_ * 2)));
        }
        c.draw(pic("bird"), col * Cell, row * Cell, Cell, Cell, (int)Game::BirdX - Cell / 2, (int)std::lround(game.y) - Cell / 2 + down + (game.state == Game::Over ? 4 : 0));
    }
    void bits()
    {
        for (const Bit& b : bits_)
        {
            const float k = std::min(1.f, b.life / b.all * 1.6f);
            if (b.kind == Spark) { const Picture& g = pic("glow"); frame.light(g, (int)b.x - g.w / 2, (int)b.y - g.h / 2, b.colour, k); }
            else frame.draw(pic("feathers"), ((b.turn + (int)(b.life * 9)) % 8) * 28, (int)b.colour * 28, 28, 28, (int)b.x - 14, (int)b.y - 14, (uint32_t)(k * 256));
        }
    }
    int number(Canvas& c, int n, int cx, int y)              // the big digits; returns how wide
    {
        const std::string s = std::to_string(n); const Picture& p = pic("digits"); const int adv = 62, w = adv * (int)s.size(); int x = cx - w / 2 - (80 - adv) / 2;
        for (char d : s) { c.draw(p, (d - '0') * 80, 0, 80, p.h, x, y); x += adv; }
        return w;
    }
    void over()                                              // what lies over the game
    {
        const Picture& m = pic("mark"); frame.stamp(m, 0, m.w, 24, 24, Ink, 225);
        if (game.state == Game::Fly || game.state == Game::Ready) frame.draw(pic("pause"), 1168, 24);
        number(frame, game.score, 640, 26 - (int)(10 * pop_));
        if (game.state == Game::Ready) { said(*head_, 640, 176, "GET READY", Gold); said(*label_, 640, 470, "Hit any pad, any key or the screen", Ink); }
        if (resting_ > 0) said(*head_, 640, 176, "READY?", Gold);
        if (flash_ > 0) frame.shine(0, 0, ScreenW, ScreenH, 0xffffff, flash_ * .7f);
    }
    void said(const Font& f, int x, int y, const std::string& s, uint32_t c) { outlined(frame, f, x, y, s, c); }
    static void outlined(Canvas& c, const Font& f, int x, int y, const std::string& s, uint32_t colour) { static const int o[][2] = { { -3, 0 }, { 3, 0 }, { 0, -3 }, { 0, 4 }, { -2, -2 }, { 2, -2 }, { -2, 3 }, { 2, 3 }, { 0, 7 } }; for (auto& q : o) c.middle(f, x + q[0], y + q[1], 0x10183c, s); c.middle(f, x, y, colour, s); }
    void front()                                             // the title: the ground runs, the bird flies in its place
    {
        const float way = (float)std::fmod(now_ * 150, 1280.0); strip(frame, themed("lawn"), way, GroundY); strip(frame, themed("earth"), way, GroundY + 40);
        frame.draw(pic("hero"), (int)(now_ * 9) % 4 * HeroCell, 0, HeroCell, HeroCell, 200, 232 + (int)(14 * std::sin(now_ * 2.6)));
    }

    void button(const Button& b)
    {
        const Picture& p = pic(b.big ? "bigbuttons" : "smallbuttons"); base_.draw(p, 0, b.look * b.h, b.w, b.h, b.x, b.y);
        const Font& f = b.big ? *label_ : *text_; base_.middle(f, b.x + b.w / 2, b.y + b.h / 2 - f.height * 5 / 8 + (b.big ? 1 : -3), b.look == Yellow ? Dark : Ink, b.label);
    }
    void paint()                                             // everything that stands still
    {
        base_.draw(themed("sky"), 0, 0);
        if (page_ == Play) { if (simple) far(base_); return; }
        if (page_ == Title)
        {
            game.pipes.clear(); base_.draw(themed("hills"), 0, HillY); strip(base_, themed("lawn"), 0, GroundY); strip(base_, themed("earth"), 0, GroundY + 40);
            const Picture& l = pic("logo"); base_.draw(l, (ScreenW - l.w) / 2, 4); const Picture& m = pic("mark"); base_.stamp(m, 0, m.w, 24, 20, Ink, 235);
        }
        else
        {
            if (page_ == Paused || page_ == Ended) world(base_, false); else { base_.draw(themed("hills"), 0, HillY); strip(base_, themed("lawn"), 0, GroundY); strip(base_, themed("earth"), 0, GroundY + 40); }
            base_.dim(page_ == Options ? .42f : .62f); if (page_ != Options) base_.draw(pic("panel"), PanelX, PanelY); else { const Picture& m = pic("mark"); base_.stamp(m, 0, m.w, 1150, 30, Ink, 225); }
        }
        if (page_ == Paused) base_.middle(*head_, 640, 126, Gold, "PAUSED");
        if (page_ == Leave) { base_.middle(*head_, 640, 140, Gold, "BACK TO THE MPC?"); base_.middle(*text_, 640, 226, Ink, "Flapperz closes and the MPC software starts."); base_.middle(*text_, 640, 270, Soft, "Your scores are saved."); }
        if (page_ == Options)
        {
            base_.middle(*head_, 640, 38, Gold, "OPTIONS"); static const char* n[] = { "Difficulty", "Sound", "Sky", "Pad lights", "Picture" };
            for (int r = 0; r < 5; ++r) base_.right(*label_, 270, 146 + r * 108, Ink, n[r]);
        }
        if (page_ == Scores)
        {
            base_.middle(*head_, 640, 126, Gold, "BEST SCORES");
            for (int i = 0; i < 5; ++i)
            {
                const int y = 196 + i * 62; const Best& b = best_[(size_t)i]; base_.box(270, y + 54, 740, 1, 0xffffff, .10f); base_.text(*label_, 290, y, i ? Soft : Gold, std::to_string(i + 1));
                if (!b.score) { base_.right(*text_, 990, y + 8, Soft, "-"); continue; }
                base_.text(*text_, 380, y + 8, Soft, hardName(b.hard)); base_.right(*label_, 990, y, i ? Ink : Gold, std::to_string(b.score));
            }
        }
        if (page_ == Ended)
        {
            base_.middle(*head_, 640, 122, Gold, newBest_ ? "NEW BEST!" : "GAME OVER"); const int m = game.medal();
            if (m) { base_.draw(pic("medals"), (m - 1) * 200, 0, 200, 240, 290, 206); static const char* n[] = { "", "Bronze", "Silver", "Gold", "Platinum" }; base_.middle(*text_, 390, 452, Ink, n[m]); }
            else { base_.middle(*text_, 390, 300, Soft, "Bronze medal"); base_.middle(*text_, 390, 340, Soft, "from 5 points"); }
            base_.middle(*text_, 690, 220, Soft, "Score"); number(base_, game.score, 690, 262); base_.middle(*text_, 900, 220, Soft, "Best"); number(base_, best_[0].score, 900, 262);
            std::string s = hardName(game.hard); if (place_ > 0) s += ", number " + std::to_string(place_ + 1) + " in your list"; base_.middle(*text_, 790, 400, Ink, s);
            if (m && m < 4) { static const int from[] = { 0, 15, 30, 50 }; static const char* n[] = { "", "Silver", "Gold", "Platinum" }; base_.middle(*small_, 790, 452, Soft, std::string(n[m]) + " from " + std::to_string(from[m]) + " points"); }
        }
        for (const Button& b : buttons_) button(b);
    }
    void shineOnPads()                                       // the sky of the page, a white wave from the pad that was hit, red after a crash
    {
        static const uint32_t row[3][4] = { { 0x20b838, 0x18b8c8, 0x1890ff, 0xffb020 }, { 0xff7a10, 0xff3868, 0xc028c0, 0xffa030 }, { 0x1060c0, 0x3038ff, 0x6020e0, 0x18c8d8 } };
        for (int p = 0; p < 16; ++p)
        {
            uint32_t c = mul(row[theme_][p / 4], 110); const float d = std::hypot((float)(p % 4 - lastPad_ % 4), (float)(p / 4 - lastPad_ / 4)), wave = std::max(0.f, 1 - std::fabs((1 - padFlash_) * 6 - d));
            if (page_ == Play && (game.state == Game::Fall || game.state == Game::Over)) c = (int)(now_ * 9) % 2 ? 0xff1020 : 0x280004;
            else if (page_ == Play && pop_ > .1f) c = blend(c, Gold, pop_);
            else if (padFlash_ > 0) c = blend(c, 0xffffff, wave * padFlash_);
            if (padDown_[(size_t)p]) c = 0xffffff;
            lights[(size_t)p] = lamps_ ? mul(c, (uint32_t)(lamps_ == 3 ? 256 : lamps_ * 90)) & 0xffffff : 0;
        }
    }

    const Pack& pack_; Mixer& mix_; const Font *small_, *text_, *label_, *head_; Canvas base_;
    Page page_ = Title; std::vector<Button> buttons_; std::vector<Bit> bits_; std::array<Best, 5> best_{}; std::array<bool, 16> padDown_{}; uint32_t seed_; Rng chance_;
    double now_ = 0, pageTime_ = 0, overAt_ = -1; float steps_ = 0, hold_ = 0, resting_ = 0, tilt_ = 0, spin_ = 0, wing_ = 9, flash_ = 0, shake_ = 0, pop_ = 0, padFlash_ = 0, lateness_ = .0166f;
    int hard_ = 1, sound_ = 2, sky_ = 3, lamps_ = 2, theme_ = 0, lastPad_ = 0, lateFor_ = 0, place_ = -1; bool repaint_ = true, played_ = false, newBest_ = false, asking_ = false;
};

} // namespace fz
