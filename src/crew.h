// Work that has time: what will be needed once the viewer has got a little farther. On a computer others see to it
// beside the pictures. A web page has nobody else and does a little of it between two of them.
#pragma once
#include <deque>
#include <functional>
#ifndef __EMSCRIPTEN__
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>
#endif

namespace vv {

using Chore = std::function<bool()>;  // does a part of some work and tells whether there is more of it to do

class Crew {
public:
    Crew() = default;
    Crew(const Crew&) = delete;
    Crew& operator=(const Crew&) = delete;
    ~Crew() { close(); }
    void open();
    void close();       // lets them finish what they have begun, no more
    bool idle() const;  // somebody waits for something to do
    void give(Chore j);
    void work(double seconds);  // what the page itself does in this time
    void finish();              // comes back when nothing is left to do

private:
    std::deque<Chore> chores;
#ifndef __EMSCRIPTEN__
    std::vector<std::thread> hands;
    mutable std::mutex lock;
    std::condition_variable come, done;
    size_t busy = 0;
    bool closed = false;
#endif
};

// Hands things over from those who make them to the one who draws.
template <class T>
class Tray {
public:
    void put(T t) {
#ifndef __EMSCRIPTEN__
        const std::lock_guard<std::mutex> hold(lock);
#endif
        things.push_back(std::move(t));
    }
    bool take(T& t) {
#ifndef __EMSCRIPTEN__
        const std::lock_guard<std::mutex> hold(lock);
#endif
        if (things.empty()) return false;
        t = std::move(things.front());
        things.pop_front();
        return true;
    }

private:
    std::deque<T> things;
#ifndef __EMSCRIPTEN__
    std::mutex lock;
#endif
};

}  // namespace vv
