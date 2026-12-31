// main.cpp - Flapperz on the MPC: a full-screen program that runs while the MPC software is closed (start.sh closes and starts it).
//   flapperz --check <folder>     looks around while the MPC software runs, changes nothing
//   flapperz <folder>             the game. Settings and results are in flapperz.txt in that folder
// SPDX-License-Identifier: MIT
#include "app.h"
#include "sound.h"
#include <condition_variable>
#include <csignal>
#include <fstream>
#include <iterator>
#include <mutex>
using namespace fz;

namespace {
volatile std::sig_atomic_t g_stop = 0;
int fail(const std::string& why) { std::printf("Flapperz cannot start: %s.\n", why.c_str()); return 1; }
std::string whole(const std::string& path) { std::ifstream f(path, std::ios::binary); return std::string((std::istreambuf_iterator<char>(f)), {}); }

class Saver                                                  // writes on a thread of its own: a slow card must not stop the game
{
public:
    explicit Saver(std::string path) : path_(std::move(path)), run_([this] { loop(); }) {}
    ~Saver() { { std::lock_guard<std::mutex> l(m_); end_ = true; } c_.notify_one(); run_.join(); }
    void put(std::string s) { { std::lock_guard<std::mutex> l(m_); text_ = std::move(s); full_ = true; } c_.notify_one(); }

private:
    void loop()
    {
        for (std::unique_lock<std::mutex> l(m_);;)
        {
            c_.wait(l, [this] { return full_ || end_; });
            if (!full_) return;
            const std::string s = std::move(text_); full_ = false; l.unlock();
            const std::string t = path_ + ".new"; Fd f; bool ok = false; errno = 0;                                  // first beside it, then in its place
            if ((f.n = ::open(t.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644)) >= 0) ok = ::write(f.n, s.data(), s.size()) == (ssize_t)s.size() && !::fsync(f.n);
            f.close(); if ((!ok || ::rename(t.c_str(), path_.c_str())) && !told_) { told_ = true; std::printf("Cannot save: %s\n", std::strerror(errno)); }
            l.lock();
        }
    }
    std::string path_, text_; bool full_ = false, end_ = false, told_ = false; std::mutex m_; std::condition_variable c_; std::thread run_;
};
}

int main(int n, char** a)
{
    const bool check = n == 3 && !std::strcmp(a[1], "--check");
    if (n != 2 && !check) { std::fprintf(stderr, "flapperz [--check] <folder>\n"); return 2; }
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    const std::string home = a[n - 1]; const double born = now(); Pack pack; Panel panel; Touch touch; Keys keys; Speaker speaker; Lights lights; std::string why;
    for (const char* f : { "/art.bin", "/sound.bin" }) { const std::string d = whole(home + f); if (!pack.load(reinterpret_cast<const uint8_t*>(d.data()), d.size())) return fail(std::string(f + 1) + " is missing or damaged"); }
    if (!panel.find(why)) return fail(why);
    if (!touch.find()) return fail("no touch panel was found");
    keys.find(); speaker.find();
    std::printf("Screen %d x %d%s, touch panel, %d MIDI inputs, %s. Pictures and sounds read in %.1f s.\n", panel.width, panel.height, panel.over ? " (turned round)" : "", (int)keys.ports.size(), speaker.any() ? "sound" : "NO sound", now() - born);
    if (check) return 0;

    struct sigaction s{};
    s.sa_handler = [](int) { g_stop = 1; };
    for (int k : { SIGTERM, SIGINT, SIGHUP }) ::sigaction(k, &s, nullptr);
    ::alarm(30);                                             // should anything hang, the system ends this program and start.sh brings the MPC back
    if (!panel.take(why)) return fail(why);
    Mixer mix; mix.use(pack); auto app = std::make_unique<App>(pack, mix, (uint32_t)(::time(nullptr) ^ (long)(now() * 1e6)));
    app->flip = app->byModel = panel.over;
    app->load(whole(home + "/flapperz.txt")); app->advance(0); panel.show(app->frame, app->changed, app->flip);       // the picture first, then what may take a moment
    keys.open(); keys.start(); lights.start(keys); speaker.start(mix);
    if (lights.force()) app->controls.force();
    Saver saver(home + "/flapperz.txt");

    const double begun = now(); double last = begun, saveAt = 0; long frames = 0, slow = 0; double most = 0; std::array<bool, 2048> down{};
    const char* reason = "it was told to";
    while (!g_stop && !app->quit)
    {
        ::alarm(20);
        if (!touch.alive()) { reason = "the touch panel is gone"; break; }
        touch.read(panel, app->flip, [&](int what, int x, int y) { app->touch(what, x, y); });
        for (Msg m; keys.toScreen.get(m);)
        {
            const int kind = m.st & 0xf0; if (kind != 0x90 && kind != 0x80) continue;
            const int code = (m.st & 15) * 128 + (m.a & 127); const bool on = kind == 0x90 && m.b;
            if (down[(size_t)code] == on) continue;          // the panel may tell the same on both of its ports
            down[(size_t)code] = on; app->key(code, on);
        }
        const double t = now(), dt = t - last; last = t; app->advance((float)dt);
        for (size_t i = 0; i < 16; ++i) lights.want[i].store(app->lights[i]);
        if (app->saveNow) { app->saveNow = false; saveAt = t + 1; }
        if (saveAt > 0 && t > saveAt && !app->playing()) { saveAt = 0; saver.put(app->save()); }
        panel.show(app->frame, app->changed, app->flip);
        const double took = now() - t; ++frames; if (dt > .025) ++slow; if (!panel.turns() && took < 1 / 60.0) ::usleep((unsigned)((1 / 60.0 - took) * 1e6)); if (frames > 30) most = std::max(most, dt);
    }
    if (app->quit) reason = "the player closed it";
    ::alarm(30);
    const double ran = now() - begun; saver.put(app->save()); app->frame.dim(0); for (auto& r : app->changed) r.fill(true); for (int i = 0; i < 2; ++i) panel.show(app->frame, app->changed, app->flip);
    keys.stop(); lights.stop(); speaker.stop();
    std::printf("Closed because %s. %.0f s, %.1f pictures a second, %ld late, the longest took %.0f ms. Screen %s. Sound %s, %d dropouts. %d messages lost.%s\n", reason, ran, (double)frames / std::max(.01, ran), slow, most * 1000, panel.turns() ? "takes turns" : "one picture", speaker.state.load() == Speaker::On ? speaker.name.c_str() : speaker.why.c_str(), speaker.dropouts.load(), keys.lost.load(), app->simple ? " The far world stood still to keep up." : "");
    return 0;
}
