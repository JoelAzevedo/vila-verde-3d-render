#include "crew.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <algorithm>

namespace vv {

#ifdef __EMSCRIPTEN__

void Crew::open() {}
void Crew::close() { chores.clear(); }
bool Crew::idle() const { return chores.empty(); }
void Crew::give(Chore j) { chores.push_back(std::move(j)); }
void Crew::work(double seconds) {
    const double until = emscripten_get_now() + seconds * 1000;
    while (!chores.empty() && emscripten_get_now() < until)
        if (!chores.front()()) chores.pop_front();
}
void Crew::finish() {
    while (!chores.empty())
        if (!chores.front()()) chores.pop_front();
}

#else

void Crew::open() {
    if (!hands.empty()) return;
    closed = false;
    // one is left for the pictures
    const unsigned n = std::clamp(std::thread::hardware_concurrency(), 2u, 5u) - 1;
    for (unsigned k = 0; k < n; k++)
        hands.emplace_back([this] {
#ifdef _WIN32
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
            std::unique_lock<std::mutex> hold(lock);
            for (;;) {
                come.wait(hold, [&] { return closed || !chores.empty(); });
                if (closed) return;
                Chore j = std::move(chores.front());
                chores.pop_front();
                busy++;
                hold.unlock();
                while (j()) {}
                j = nullptr;
                hold.lock();
                busy--;
                if (chores.empty() && !busy) done.notify_all();
            }
        });
}
void Crew::close() {
    {
        const std::lock_guard<std::mutex> hold(lock);
        closed = true;
        chores.clear();
    }
    come.notify_all();
    for (auto& t : hands) t.join();
    hands.clear();
}
bool Crew::idle() const {
    const std::lock_guard<std::mutex> hold(lock);
    return chores.size() + busy < hands.size() + 1;  // one more waits, so that nobody has to
}
void Crew::give(Chore j) {
    {
        const std::lock_guard<std::mutex> hold(lock);
        chores.push_back(std::move(j));
    }
    come.notify_one();
}
void Crew::work(double) {}
void Crew::finish() {
    std::unique_lock<std::mutex> hold(lock);
    if (hands.empty()) {
        hold.unlock();
        while (!chores.empty())
            if (!chores.front()()) chores.pop_front();
        return;
    }
    done.wait(hold, [&] { return chores.empty() && !busy; });
}

#endif

}  // namespace vv
