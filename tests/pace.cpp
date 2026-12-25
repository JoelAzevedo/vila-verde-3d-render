// Tries the limit of pictures a second with screens of many kinds, without a window: how many pictures are drawn, and
// how evenly they reach the eye. Prints what is wrong; quiet when all is well.
#include "../src/pace.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

using vv::Pace;

static int wrong = 0;
static double some() { return double(std::rand()) / RAND_MAX; }  // 0 to 1

struct Seen {  // the times at which pictures reach the eye, after the first two seconds
    std::vector<double> at;
    double rate() const { return double(at.size() - 1) / (at.back() - at.front()); }
    double shortest() const {
        double g = 1;
        for (size_t k = 1; k < at.size(); k++) g = std::min(g, at[k] - at[k - 1]);
        return g;
    }
    double longest() const {
        double g = 0;
        for (size_t k = 1; k < at.size(); k++) g = std::max(g, at[k] - at[k - 1]);
        return g;
    }
};
static void expect(const std::string& what, const Seen& s, double rate, double spread) {
    const double r = s.rate(), gaps = s.longest() - s.shortest();
    if (std::fabs(r - rate) < rate * .012 && gaps < spread) return;
    std::printf("%s: %.1f pictures a second instead of %.1f, gaps of %.1f to %.1f ms\n", what.c_str(), r, rate,
                s.shortest() * 1000, s.longest() * 1000);
    wrong++;
}

// A window: the swap waits for the screen, unless the driver of the card was told not to. `queue`: pictures that may
// wait for their turn before a swap has to.
static Seen window(double screen, int limit, double work, bool waits, int queue, double seconds = 60) {
    Pace p;
    p.limit = limit;
    const int stay = waits ? p.interval(std::round(screen)) : (p.interval(std::round(screen)), 0);
    Seen s;
    std::vector<double> shown;
    for (double t = .0037; t < seconds;) {
        t += work * (.85 + .3 * some());
        double on = t;
        if (stay) {
            if (!shown.empty()) on = std::max(on, shown.back() + (stay - .5) / screen);
            on = std::ceil(on * screen) / screen;
        }
        shown.push_back(on);
        if (on > 2) s.at.push_back(on);
        if (const size_t n = shown.size(); stay && n > size_t(queue)) t = std::max(t, shown[n - 1 - size_t(queue)]);
        t += .0002 * some();
        if (const double left = p.wait(t); left > 0) t += left + .0006 * some();
    }
    return s;
}
// A web page: one call for each picture of the screen, if the page is not at work then. `tick`: how finely it tells
// time.
static Seen page(double screen, int limit, double work, double tick, int* shows = nullptr) {
    const double seconds = 60;
    Pace p;
    p.limit = limit;
    Seen s;
    for (double k = 1; k / screen < seconds;) {
        const double t = k / screen + .0002 * some(), told = tick > 0 ? std::floor(t / tick) * tick : t;
        double end = t + .00005;
        if (p.wants(told)) {
            end = t + work * (.85 + .3 * some());
            if (t > 2) s.at.push_back(k / screen);
        }
        k = std::max(k + 1, std::ceil(end * screen - .02));
    }
    if (shows) *shows = p.screen();
    return s;
}

// Somebody changes the limit every five seconds, at any moment. A second later the pace has to be the new one.
static void changes(double screen, double tick, bool web) {
    Pace p;
    double t = 0, on = 0;
    int before = 0;
    for (int limit : {60, 120, 60, 90, 0, 240, 60, 144, 90, 60}) {
        p.limit = limit;
        const int stay = web ? 1 : p.interval(std::round(screen));
        const double from = t + 1, until = t + 5 + some() * .02;
        int n = 0;
        while (t < until) {
            bool drawn = true;
            if (web) {
                t = on += 1 / screen;
                const double now = on + .0002 * some();
                drawn = p.wants(tick > 0 ? std::floor(now / tick) * tick : now);
            } else {
                t += .0015;
                if (stay) t = on = std::ceil(std::max(t, on + (stay - .5) / screen) * screen) / screen;
                t += p.wait(t);
            }
            n += drawn && t > from;
        }
        const double got = n / (t - from), most = web && (!limit || limit > screen) ? screen : limit;
        if (most > 0 && std::fabs(got - most) > most * .01 + .3) {
            std::printf("%s, screen %.2f, from %d to %d: %.1f instead of %.1f\n", web ? "page" : "window", screen,
                        before, limit, got, most);
            wrong++;
        }
        before = limit;
    }
}

int main() {
    const double screens[] = {59.94,  60,     60.02, 74.97, 99.98,  119.88, 120,
                              120.03, 143.86, 144,   164.8, 239.76, 240,    360};
    for (double r : screens) {
        const double one = 1 / r;
        for (int limit : {60, 90, 120, 144, 240, 0}) {
            const double most = limit ? std::min(double(limit), r) : r;
            const bool whole = std::fabs(r / most - std::round(r / most)) < .03 * r / most;
            const double even = whole ? .0001 : one * 1.01;  // pictures of the screen: as many each time, or one more
            char name[96];
            std::snprintf(name, sizeof name, "screen %.2f, limit %d", r, limit);
            for (double tick : {0., .001})
                expect(std::string("page, ") + name, page(r, limit, .0015, tick), most, even);
            const bool above = !limit || limit > r * 1.03;  // then the window does not wait for the screen
            for (int queue : {0, 2})
                if (!above && !(whole && r / most > 4.2))
                    expect(std::string("window, ") + name, window(r, limit, .0015, true, queue), most,
                           whole ? .0001 : one * 2.01);
            if (limit)
                expect(std::string("no waiting for the screen, ") + name, window(r, limit, .0015, false, 0), limit,
                       .0021);
        }
        for (double tick : {0., .001}) changes(r, tick, true);
        changes(r, 0, false);
        for (double tick : {0., .001}) {
            int told = 0;
            page(r, 60, .0015, tick, &told);
            if (std::abs(told - r) > .5) std::printf("a screen of %.2f is taken for one of %d\n", r, told), wrong++;
        }
        // a computer that cannot keep up is not slowed down any further
        for (double work : {.012, .018, .030}) {
            std::srand(7);
            const Seen free = page(r, 0, work, 0);
            std::srand(7);
            const double most = std::min(60., free.rate()), got = page(r, 60, work, 0).rate();
            if (got < most * .96)
                std::printf("slow page, screen %.2f, work %.0f ms: %.1f instead of %.1f\n", r, work * 1000, got, most),
                    wrong++;
            std::srand(7);
            const Seen loose = window(r, r > 62 ? 0 : 60, work, r <= 62, 1);
            std::srand(7);
            const double top = std::min(60., loose.rate()), has = window(r, 60, work, true, 1).rate();
            if (has < top * .9)
                std::printf("slow window, screen %.2f, work %.0f ms: %.1f instead of %.1f\n", r, work * 1000, has, top),
                    wrong++;
        }
    }
    // the choices: what this screen shows is among them, and one gets round
    Pace p;
    p.interval(165);
    if (p.choices() != std::vector<int>{60, 90, 120, 144, 165, 240, 0} || p.screen() != 165)
        std::puts("choices"), wrong++;
    if (p.next(1) != 90 || p.next(-1) != 0) std::puts("next"), wrong++;
    for (int k = 0; k < 7; k++) p.limit = p.next(1);
    if (p.limit != 60) std::puts("not back at 60"), wrong++;
    for (int k = 0; k < 7; k++) p.limit = p.next(-1);
    if (p.limit != 60) std::puts("not back at 60 the other way"), wrong++;
    p.interval(59);
    if (p.choices() != std::vector<int>{60, 90, 120, 144, 240, 0} || p.screen() != 60) std::puts("59 is 60"), wrong++;
    p.limit = 120;
    if (p.interval(144) != 1 || p.interval(60) != 0 || p.interval(120) != 1 || p.interval(240) != 2)
        std::puts("how long a picture stays"), wrong++;
    std::printf("%s\n", wrong ? "the pace is wrong" : "the pace is right on every screen");
    return wrong ? 1 : 0;
}
