#include "onfoot.h"

namespace vv {

// The ground under the feet, not only under their middle: so a kerb or a flight of steps rises like a ramp.
float OnFoot::under(const World& w, vec2 q) const {
    static const vec2 ROUND[] = {{.24f, 0},  {.17f, .17f},   {0, .24f},  {-.17f, .17f},
                                 {-.24f, 0}, {-.17f, -.17f}, {0, -.24f}, {.17f, -.17f}};
    const float mid = w.footAt(q);
    float sum = mid * 2, n = 2, above = 0, sides = 0;
    for (vec2 o : ROUND) {
        const float h = w.footAt(q + o);
        if (std::fabs(h - mid) < STEP) sum += h, n++;
        else if (h > mid) above += h, sides++;
    }
    return sides > 5 ? above / sides : sum / n;  // a crack narrower than a foot carries it
}

void OnFoot::stand(const World& w, vec2 at) {
    const bool sways = sway;
    *this = OnFoot();
    sway = sways;
    p = at;
    feet = under(w, at);
}
void OnFoot::fall(const World& w, vec2 at, vec3 eyes) {
    stand(w, at);
    aside = toMap(eyes) - at;
    const float above = eyes.y - EYES - feet;
    if (above > STEP) {
        feet += above;
        ground = false;
        air = 1;
    } else lag = above;
}

vec3 OnFoot::eyes() const {
    const vec2 right(std::cos(yaw), -std::sin(yaw));
    const float bob = sway ? swing : 0;
    return toWorld(p + aside + right * (std::sin(phase) * .009f * bob),
                   feet + lag + dip + lerp(EYES, 1.05f, duck) - std::cos(phase * 2) * .013f * bob);
}

void OnFoot::step(const World& w, const Wish& k, float dt, const Others& others) {
    if (k.jump) asked = .13f;
    const int n = std::max(1, int(std::ceil(dt * 120)));
    for (int i = 0; i < n; i++) tick(w, k, dt / float(n), others);
}

void OnFoot::tick(const World& w, const Wish& k, float h, const Others& others) {
    yaw = k.yaw;
    const vec2 ahead(std::sin(yaw), std::cos(yaw)), right = perpR(ahead);
    vec2 go = k.go;
    if (const float l = length(go); l > 1) go = go / l;
    fast = k.run && go.y > .3f && !k.duck;
    const float most = (k.duck ? DUCKED : fast ? RUN : WALK) * (go.y < -.3f ? .8f : 1.f);
    const vec2 want = (right * go.x + ahead * go.y) * most;
    const bool pushing = length(go) > .02f;
    const float grip = ground ? (pushing ? 11.f : 13.f) : pushing ? 2.4f : .2f;
    v = want + (v - want) * std::exp(-grip * h);
    if (!pushing && ground && length(v) < .04f) v = {0, 0};

    asked -= h;
    air = ground ? 0 : air + h;
    if (asked > 0 && air < .1f && rise <= 0) {  // also just after the edge, as everybody expects
        rise = LEAP;
        ground = false;
        asked = 0;
        air = 1;
    }
    if (!ground) {
        feet += (rise - GRAVITY * h / 2) * h;
        rise -= GRAVITY * h;
    }

    // along, and off everything that is higher than a step
    auto lines = [&](vec2 at) -> const Outline& { return w.solid.lines(at); };
    const float over = feet + (ground ? STEP : .25f);
    vec2 q = p + v * h;
    pushed.clear();
    if (!lines(q).clear(q, R, over, &pushed)) q = p;
    if (others)
        if (const vec2 far = others(q, R) - q; length(far) > 1e-4f) {
            const int n = clampv(int(length(far) / .08f) + 1, 1, 12);
            for (int i = 0; i < n; i++) {
                vec2 to = q + far / float(n);
                if (!lines(to).clear(to, R, over, &pushed)) break;
                q = to;
            }
            const vec2 off = normalize(far);
            if (dot(v, off) < 0) v = v - off * dot(v, off);
        }
    if (w.footAt(q) > over) {  // the edge of a terrace that no wall marks: along it
        vec2 off(0, 0);
        for (int a = 0; a < 12; a++) {
            const vec2 d(std::cos(float(a) * PI / 6), std::sin(float(a) * PI / 6));
            if (w.footAt(q + d * .3f) > over) off = off - d;
        }
        off = normalize(off);
        const vec2 way = v * h;
        q = p + way - off * std::min(0.f, dot(way, off));
        if (!lines(q).clear(q, R, over, &pushed) || w.footAt(q) > over) q = p;
        pushed.push_back(off);
    }
    for (vec2 n : pushed)
        if (dot(v, n) < 0) v = v - n * dot(v, n);
    for (vec2 n : pushed)
        if (dot(v, n) < -.01f) v = {0, 0};  // a corner
    // A post, or the corner of a house that stands out a little, stops nobody who goes on: the body gives way.
    const float full = length(want);
    if (!pushing || dot(course, want) < full * .6f || length(v) > full * .75f) {
        veer = 0;
        if (pushing) course = length(v) > full * .4f ? normalize(v) : want / full;
    } else if (ground && length(v) < full * .4f &&
               std::any_of(pushed.begin(), pushed.end(), [&](vec2 n) { return dot(course, n) < -.3f; })) {
        const vec2 side = perpR(course);
        auto past = [&](float s) {
            for (float o = .06f; o < .46f; o += .05f) {
                const vec2 a = q + side * (s * o);
                if (!lines(a).room(a, R - .01f, over)) return 0.f;
                if (lines(a).room(a + course * .15f, R - .01f, over) &&
                    lines(a).room(a + course * .35f, R - .01f, over))
                    return o;
            }
            return 0.f;
        };
        float s = veer, o = s ? past(s) : 0;
        if (!o) {
            const float a = past(1), b = past(-1);
            s = !b || (a && a < b) ? 1.f : -1.f;
            o = s > 0 ? a : b;
        }
        veer = o ? s : 0;
        if (o) v = side * (s * std::min(2.4f, full * .6f));
    }
    if (const vec2 jolt = q - p - v * h; length(jolt) > .012f) aside = aside - jolt;
    p = q;

    const float floor = std::max(under(w, p), lines(p).top(p, .2f, over));
    if (ground && feet - floor > STEP) {
        ground = false;
        rise = air = 0;
    } else if (ground || feet <= floor) {
        if (!ground && rise <= 0) {
            dipping = std::max(rise, -9.f) * .32f;
            ground = true;
            rise = 0;
        }
        lag += feet - floor;
        feet = floor;
    }

    // the head
    lag *= std::exp(-14 * h);
    aside = aside * std::exp(-12 * h);
    duck += ((k.duck ? 1.f : 0.f) - duck) * (1 - std::exp(-13 * h));
    dipping += (-170 * dip - 19 * dipping) * h;
    dip += dipping * h;
    const float now = length(v);
    swing += ((ground ? std::min(now / WALK, 1.5f) : 0.f) - swing) * (1 - std::exp(-8 * h));
    phase = std::fmod(phase + now * h * 2 * PI / (1.7f + .33f * now), 2 * PI);
}

}  // namespace vv
