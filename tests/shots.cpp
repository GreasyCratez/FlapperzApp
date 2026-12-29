// shots.cpp - the app without an MPC: checks the rules, flies by itself, writes pictures (PPM) and times the drawing.
//   shots <assets> <folder for pictures>
#include "../src/app.h"
#include <chrono>
#include <fstream>
#include <iterator>
#include <memory>
using namespace fz;
static int fails = 0, checks = 0;
static void check(bool ok, const std::string& what) { ++checks; if (!ok) { ++fails; std::printf("FAIL %s\n", what.c_str()); } }
static std::string dir;
static void shot(App& a, const std::string& n)
{
    std::ofstream f(dir + "/" + n + ".ppm", std::ios::binary); f << "P6\n1280 800\n255\n"; std::string s((size_t)1280 * 800 * 3, 0); size_t k = 0;
    for (int y = 0; y < 800; ++y) for (int x = 0; x < 1280; ++x) { const uint32_t c = *a.frame.at(x, y); s[k++] = (char)(c >> 16); s[k++] = (char)(c >> 8); s[k++] = (char)c; }
    f << s;
}
static bool wants(const Game& g)                             // a plain good player: flaps when it sinks under the middle of the gap ahead
{
    float to = 360; for (auto& p : g.pipes) if (p.x + Game::PipeW + Game::BirdR > Game::BirdX) { to = p.mid; break; }
    return g.state == Game::Ready || (g.y > to + 34 && g.v > -60);
}
static void rules()
{
    int plain[3] = {};
    for (int h = 0; h < 3; ++h) for (uint32_t s = 1; s <= 40; ++s)
    {
        Game g; g.start(h, s * 7919); bool far = false; for (int k = 0; g.score < 120 && g.state != Game::Over; ++k) { if (k % 4 == 0 && wants(g)) g.flap(); g.step(); g.events.clear(); for (size_t i = 1; i < g.pipes.size(); ++i) far |= std::fabs(g.pipes[i].mid - g.pipes[i - 1].mid) > Game::rule(h).step + 1; for (auto& p : g.pipes) far |= p.mid - Game::rule(h).gap / 2 < 60 || p.mid + Game::rule(h).gap / 2 > 640; }
        check(!far, "gaps within reach and on the screen"); plain[h] += g.score;
    }
    std::printf("a plain test player gets %d on Easy, %d on Normal, %d on Turbo\n", plain[0] / 40, plain[1] / 40, plain[2] / 40);
    // Can every course be flown at all? Follow every way to fly at once: ten chances to flap a second, no more than a hand can do
    for (int h = 0; h < 3; ++h) for (uint32_t s = 1; s <= 4; ++s)
    {
        std::map<int, Game> now, next; { Game g; g.start(h, s * 104729); g.flap(); now[0] = g; } int reached = 0;
        while (!now.empty() && reached < 90)
        {
            next.clear(); for (auto& e : now) for (int f = 0; f < 2; ++f) { Game g = e.second; g.events.clear(); if (f) g.flap(); for (int i = 0; i < 24 && g.state == Game::Fly; ++i) g.step(); if (g.state == Game::Fly) { reached = std::max(reached, g.score); next.emplace((int)(g.y / 5) * 100 + (int)(g.v + 500) / 40, std::move(g)); } }
            now.swap(next);
        }
        check(reached >= 90, "a course can be flown: level " + std::to_string(h) + " seed " + std::to_string(s) + " stops at " + std::to_string(reached));
    }
    Game g; g.start(1, 5); for (int i = 0; i < 2400; ++i) g.step(); check(g.state == Game::Ready && g.pipes.empty(), "waits for the first flap"); g.flap(); int crash = 0, ground = 0, steps = 0; while (g.state != Game::Over && steps++ < 5000) g.step(); for (auto e : g.events) { crash += e == Game::Crash; ground += e == Game::Ground; } check(crash == 1 && ground == 1 && g.score == 0, "no flap: down on the ground, once");
    g.start(1, 5); g.flap(); for (int i = 0; i < 20000 && g.state == Game::Fly; ++i) { if (i % 20 == 0) g.flap(); g.step(); } check(g.y >= Game::Top - 1 && g.state != Game::Fly, "over the top is not a way round a pipe");
    Game::Pipe p{ Game::BirdX - Game::PipeW / 2, 340, false }; g.start(1, 1); const float half = Game::rule(1).gap / 2; g.y = 340; check(!g.hits(p), "free in the middle"); g.y = 340 - half + Game::BirdR - 1; check(g.hits(p), "touches the upper pipe"); g.y = 340 + half - Game::BirdR + 1; check(g.hits(p), "touches the lower pipe"); g.y = 340 + half - Game::BirdR - 1; check(!g.hits(p), "clear by a pixel");
    const int at[] = { 0, 5, 15, 30, 50 }; for (int m = 0; m < 5; ++m) { g.score = at[m]; check(g.medal() == m, "medals"); }
}
int main(int n, char** v)
{
    if (n < 3) return 2;
    dir = v[2]; Pack pack; for (const char* f : { "/art.bin", "/sound.bin" }) { std::ifstream i(std::string(v[1]) + f, std::ios::binary); std::vector<uint8_t> d((std::istreambuf_iterator<char>(i)), {}); check(pack.load(d.data(), d.size()), f); }
    if (fails) return 1;
    rules(); std::printf("rules: %d checks, %d failed\n", checks, fails);
    Mixer mix; mix.use(pack); auto a = std::make_unique<App>(pack, mix, 11); std::vector<float> out(1470); float peak = 0; double sum = 0, worst = 0; long frames = 0, tiles = 0;
    const auto run = [&](double sec) { for (int i = 0; i < sec * 60; ++i) { a->advance(1 / 60.f); mix.render(out.data(), 735); for (float f : out) peak = std::max(peak, std::fabs(f)); } };
    const auto hit = [&](int p) { a->key(a->controls.padCode(p), true); a->key(a->controls.padCode(p), false); };
    const auto fly = [&](int to) { for (int i = 0; i < 60 * 200 && a->playing() && a->game.score < to; ++i) { if (wants(a->game)) hit(i % 16); const auto q = std::chrono::steady_clock::now(); a->advance(1 / 60.f); const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - q).count(); sum += ms; worst = std::max(worst, ms); ++frames; for (auto& r : a->changed) for (bool b : r) tiles += b; mix.render(out.data(), 735); for (float f : out) peak = std::max(peak, std::fabs(f)); } };
    // Drawing only what changed must give the same picture as drawing all of it
    const auto whole = [&](const char* where) { const auto seen = a->frame.px; auto& f = a->frame; for (auto& r : f.touched) r.fill(true); a->advance(0); size_t bad = 0; for (size_t i = 0; i < seen.size(); ++i) bad += (seen[i] ^ f.px[i]) << 8 != 0; check(bad == 0, std::string("nothing is left behind: ") + where + " " + std::to_string(bad)); };
    run(1); shot(*a, "1-title"); whole("title"); a->show("options"); run(.2); shot(*a, "2-options"); a->show("scores"); run(.2); shot(*a, "3-scores-empty"); a->show("leave"); run(.2); shot(*a, "9-leave"); hit(3); run(.1); check(!a->quit && a->pageName() == "leave", "a pad does not close the app"); a->show("title"); run(.2);
    a->key(0x54, true); run(.05); check(a->pageName() == "title", "a knob's touch sensor is not a press"); hit(0); check(a->playing(), "a pad starts the game"); run(.6); shot(*a, "4-ready"); whole("ready");
    fly(12); shot(*a, "5-play"); run(.02); whole("play"); a->touch(App::TouchDown, 1210, 60); check(a->pageName() == "paused", "pause"); run(.2); shot(*a, "6-paused"); const int kept = a->game.score; hit(5); check(a->playing() && a->game.score == kept, "goes on"); run(.3); shot(*a, "6-again"); fly(17); check(a->game.score >= 17, "still flying after a pause");
    for (int i = 0; i < 400 && a->playing(); ++i) { if (i % 9 == 0 && a->game.state == Game::Fly) hit(i % 16); run(1 / 60.); if (a->game.state == Game::Fall) { run(.12); shot(*a, "7-crash"); break; } } run(2); check(a->pageName() == "ended", "the game ended"); shot(*a, "7-over"); hit(2);
    for (int k = 1; k < 3; ++k) { a->show("play"); a->show("sky" + std::to_string(k)); fly(k == 1 ? 7 : 4); run(.05); shot(*a, "8-sky" + std::to_string(k)); run(3); shot(*a, "8-over" + std::to_string(k)); }
    a->show("scores"); run(.2); shot(*a, "3-scores"); a->show("sky2"); a->show("title"); run(.4); shot(*a, "1-title-night"); a->show("sky1"); run(.4); shot(*a, "1-title-sunset");
    { const std::string s = a->save(); App b(pack, mix, 1); b.load(s); check(b.save() == s, "saved and read back"); check(s.find("best ") != std::string::npos, "scores are saved"); b.load("flapperz 1\nlevel 99999\nsky -4\nbest 7 99\nbest x\nrubbish\n"); check(b.save().find("best 7 2") != std::string::npos, "a damaged file does no harm"); b.load("\xff\xfe junk"); }
    { App b(pack, mix, 3); b.show("play"); b.key(1189, true); for (int i = 0; i < 400 && b.playing(); ++i) { if (wants(b.game)) b.key(1189, true); b.advance(.03f); } check(b.simple, "a slow MPC: the far world stands still"); }
    check(peak > .02f && peak <= 1.f, "sound level " + std::to_string(peak));
    std::printf("a picture takes %.2f ms, at most %.2f; %.0f%% of the screen is new each time; sound peak %.2f\n%d checks, %d failed\n", sum / (double)frames, worst, 100. * (double)tiles / (double)frames / (TilesX * TilesY), peak, checks, fails); return fails != 0;
}
