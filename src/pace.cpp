#include "pace.h"
#include <algorithm>
#include <cmath>

namespace vv {

// True when a whole number of pictures of the screen, give or take 3 %, makes one of ours.
static bool whole(double n) { return std::fabs(n - std::max(1., std::round(n))) < .03 * n; }

int Pace::named(double rate) {
    int best = int(std::lround(rate));
    double off = .017;
    for (int k : {60, 72, 75, 85, 90, 100, 120, 144, 160, 165, 170, 175, 180, 200, 240, 280, 300, 360, 480, 500, 540})
        if (const double d = std::fabs(rate / k - 1); d < off) best = k, off = d;
    return best;
}

std::vector<int> Pace::choices() const {
    std::vector<int> all = {60, 90, 120, 144, 240};
    for (int more : {shows > USUAL ? shows : 0, limit})
        if (more && std::none_of(all.begin(), all.end(), [&](int k) { return std::abs(k - more) <= k / 50; }))
            all.push_back(more);
    std::sort(all.begin(), all.end());
    all.push_back(0);
    return all;
}
int Pace::next(int way) const {
    const std::vector<int> all = choices();
    const int n = int(all.size());
    int at = 0;
    while (at < n - 1 && (!limit || all[size_t(at)] < limit)) at++;
    return all[size_t((at + way + n) % n)];
}

int Pace::interval(double rate) {
    shows = rate > 0 ? named(rate) : 0;
    due = 0;
    run = 0;
    fits = byScreen = false;
    if (!limit) return 0;
    if (!(rate > 0)) return 1;
    if (limit > rate * 1.03) return 0;  // more than the screen shows: do not wait for it
    const double n = rate / limit;
    fits = byScreen = whole(n) && n < 4.2;
    return fits ? int(std::lround(n)) : 1;
}

double Pace::wait(double now) {
    if (!limit) return 0;
    const double step = 1. / limit, left = due - now;
    run = left > step * .1 && left <= step ? std::max(run, 0) + 1 : std::min(run, 0) - 1;
    // Where the screen keeps the pace there is nothing to wait for. But the driver of the card may have been told not
    // to wait for the screen, and for a window that nobody sees it does not either.
    if (fits && (run >= 12 || run <= -30)) byScreen = run < 0;
    due = byScreen || left > step || left < -step / 2 ? now + step : due + step;  // a little lateness is made up for
    return !byScreen && left <= step ? std::max(left, 0.) : 0;
}

bool Pace::wants(double now) {
    learn(now);
    if (!limit) return true;
    const double step = 1. / limit, one = beat > 0 ? beat : 1. / USUAL;
    const double left = due - now;
    if (left > one / 2 && left < step * 1.01) return false;  // a later call will be closer to the right time
    // Counted from this picture where the screen keeps the pace by itself, after a pause and for a new limit.
    due = whole(step / one) || step < one || std::fabs(left) > step ? now + step : due + step;
    return true;
}
void Pace::learn(double now) {
    const double gap = now - called;
    called = now;
    if (gap < .0015 || gap > .07) return;
    gaps[calls++ % gaps.size()] = gap;
    if (calls < gaps.size() || calls % 8) return;
    // While the computer is at work some calls come late. The short gaps are those of the screen, though some browsers
    // tell the time in whole thousandths of a second.
    auto g = gaps;
    std::sort(g.begin(), g.end());
    const double low = g[g.size() / 8];
    double sum = 0;
    size_t n = 0;
    for (double v : g)
        if (v - low <= std::max(low * .3, .0021)) sum += v, n++;
    beat = sum / double(n);
    if (n >= g.size() / 4 && beat < .02) shows = std::max(shows, named(1 / beat));
}

}  // namespace vv
