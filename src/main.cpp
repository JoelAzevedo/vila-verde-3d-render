// Vila Verde at 1:1 - window, input, camera, on-screen information and offscreen screenshots.
#include "renderer.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#define GLFW_INCLUDE_ES3
#include <GLFW/glfw3.h>
#else
#define GLAD_GL_IMPLEMENTATION
#include "glad/gl.h"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#endif

using namespace vv;

#ifndef VV_VERSION
#define VV_VERSION "development"
#endif
static const char* const VERSION = "Version " VV_VERSION;

struct Place {
    const char* name;
    vec2 at;
    float h;
    vec2 target;
    float th;
};  // heights above local ground
static const Place PLACES[] = {
    {"Overview", {-300, -2350}, 1180, {40, -330}, 0},
    {"Library", {15, 55}, 7.5f, {-1, 6}, 5.2f},
    {"Town square", {-6, -100}, 9, {-19, -48}, 1},
    {"New parish church", {-30, -131.5f}, 5.2f, {-1, -148.6f}, 11},
    {"Chapel of Santo António", {23, -10.5f}, 2.8f, {41.5f, -1}, 4.2f},
    {"Praça da República", {96, 78}, 34, {52, 190}, 0},
    {"Old church of São Paio", {385, -697}, 7, {405, -681}, 6.5f},
    {"Vilaverdense stadium", {968, -92}, 40, {1070, 20}, 0},
    {"Barbudo church", {-1314, -107}, 9, {-1281, -128}, 6.5f},
    {"Rio Homem", {1452, -1190}, 24, {1330, -1400}, 0},
};
static const int NPLACES = int(sizeof PLACES / sizeof *PLACES);

// Size of the window in the units of the mouse position, and in pixels. Inside a web page the page decides both.
#ifdef __EMSCRIPTEN__
static int pageW = 1280, pageH = 720;
static void windowSize(GLFWwindow*, int& w, int& h) { w = pageW, h = pageH; }
static void pixelSize(GLFWwindow*, int& w, int& h) { w = pageW, h = pageH; }
#else
static void windowSize(GLFWwindow* win, int& w, int& h) { glfwGetWindowSize(win, &w, &h); }
static void pixelSize(GLFWwindow* win, int& w, int& h) { glfwGetFramebufferSize(win, &w, &h); }
#endif

struct App {
    GLFWwindow* win = nullptr;
    World world;
    Renderer r;
    Camera cam;
    Env env;
    std::vector<World::Step> steps;
    size_t step = 0;
    bool texDone = false, ready = false, failed = false;
    std::string error, stage = "Opening";
    bool stats = false;
    bool walk = false, help = false, mini = true, uiOn = true, drag = false, touch = false;
    int labelMode = 0, measure = 0;
    vec3 mA, mB;
    int samples = 24;  // frames averaged into a saved picture
    float speed = 1, timeS = 0, last = 0, toast = 0, vy = 0, fps = 0, still = 0;
    std::string toastText, street;
    float streetT = 0;
    double mx = 0, my = 0;
    vec2 mouse;
    bool fly = false;
    Camera from, to;
    float flyT = 0, flyD = 1;
    float axes[3] = {0, 0, 0};
    int fbW = 1280, fbH = 720;
    float ui = 1;
    float page =
        0;  // pixels per CSS pixel when the program runs inside the web page, which has its own buttons; else 0
    bool clockRun = false;

    void say(const std::string& s) {
        toastText = s;
        toast = 2.6f;
    }
    Camera placeCam(int k) const {
        const Place& p = PLACES[k];
        Camera c;
        c.eye = toWorld(p.at, world.groundAt(p.at) + p.h);
        vec3 t = toWorld(p.target, world.ter.at(p.target) + p.th), d = normalize(t - c.eye);
        c.yaw = std::atan2(d.x, -d.z);
        c.pitch = std::asin(d.y);
        c.fov = k == 0 ? 50.f : 62.f;
        return c;
    }
    void go(int k) {
        if (!ready || k < 0 || k >= NPLACES) return;
        from = cam;
        to = placeCam(k);
        float d = length(to.eye - from.eye);
        fly = true;
        flyT = 0;
        flyD = clampv(.9f + d / 900, 1.1f, 3.6f);
        walk = false;
        while (to.yaw - from.yaw > PI) to.yaw -= 2 * PI;
        while (to.yaw - from.yaw < -PI) to.yaw += 2 * PI;
        say(PLACES[k].name);
    }
    void setWalk(bool on) {
        walk = on;
        vy = 0;
        if (on) {
            vec2 p = toMap(cam.eye);
            if (length(p) > 1990) p = normalize(p) * 1985;
            for (float r2 = 0; r2 < 60 && world.blocked(p, .5f); r2 += 1.5f)
                for (int a = 0; a < 16; a++) {
                    vec2 q = toMap(cam.eye) + vec2(std::cos(a * PI / 8), std::sin(a * PI / 8)) * r2;
                    if (!world.blocked(q, .5f)) {
                        p = q;
                        break;
                    }
                }
            cam.eye = toWorld(p, world.groundAt(p) + 1.7f);
            cam.pitch = clampv(cam.pitch, -.4f, .5f);
            cam.fov = 66;
        }
        say(on ? "Walking, eyes at 1.70 m" : "Flying");
    }
    bool pick(vec2 px, vec3& hit) const {
        mat4 inv = inverse(r.viewProj);
        float x = px.x / fbW * 2 - 1, y = 1 - px.y / fbH * 2;
        auto un = [&](float z) {
            const float* m = inv.m;
            float w = m[3] * x + m[7] * y + m[11] * z + m[15];
            return vec3((m[0] * x + m[4] * y + m[8] * z + m[12]) / w, (m[1] * x + m[5] * y + m[9] * z + m[13]) / w,
                        (m[2] * x + m[6] * y + m[10] * z + m[14]) / w);
        };
        vec3 a = un(-1), d = normalize(un(1) - a);
        float t = 0;
        for (int k = 0; k < 4000 && t < 9000; k++) {
            vec3 p = a + d * t;
            vec2 m = toMap(p);
            float gap = length(m) < 2000 ? p.y - world.groundAt(m) : 50;
            if (gap < .03f) {
                hit = p;
                return true;
            }
            t += clampv(gap * .4f, .02f, 12.f);
        }
        return false;
    }

    void key(int k, int mods) {
        if (!ready) return;
        bool sh = mods & GLFW_MOD_SHIFT;
        if (k >= GLFW_KEY_0 && k <= GLFW_KEY_9) go(k - GLFW_KEY_0);
        switch (k) {
            case GLFW_KEY_F: setWalk(!walk); break;
            case GLFW_KEY_H:
            case GLFW_KEY_F1: help = !help; break;
            case GLFW_KEY_M: mini = !mini; break;
            case GLFW_KEY_G: stats = !stats; break;
            case GLFW_KEY_U: uiOn = !uiOn; break;
            case GLFW_KEY_L:
                labelMode = (labelMode + 1) % 3;
                env.streetNames = labelMode < 2;
                say(labelMode == 0   ? "Names: landmarks and streets"
                    : labelMode == 1 ? "Names: shops and cafés too"
                                     : "Names off");
                break;
            case GLFW_KEY_V:
                env.source = !env.source;
                say(env.source ? "Buildings by origin" : "Normal view");
                break;
            case GLFW_KEY_R:
                measure = measure ? 0 : 1;
                say(measure ? "Click two points to measure" : "Measuring off");
                break;
            case GLFW_KEY_N: env.hours = env.hours > 7 && env.hours < 21 ? 22.6f : 10.6f; break;
            case GLFW_KEY_K:
                clockRun = !clockRun;
                say(clockRun ? "Clock running: one hour per 4 seconds" : "Clock stopped");
                break;
            case GLFW_KEY_T:
                env.hours += sh ? -.25f : .25f;
                if (env.hours >= 24) env.hours -= 24;
                if (env.hours < 0) env.hours += 24;
                break;
            case GLFW_KEY_Y: {
                static const int dm[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
                env.day += sh ? -7 : 7;
                if (env.day > dm[env.month - 1]) {
                    env.day -= dm[env.month - 1];
                    env.month = env.month % 12 + 1;
                }
                if (env.day < 1) {
                    env.month = (env.month + 10) % 12 + 1;
                    env.day += dm[env.month - 1];
                }
                break;
            }
#ifndef __EMSCRIPTEN__
            case GLFW_KEY_P: {
                char n[64];
                std::snprintf(n, sizeof n, "vila-verde-%05d.png", int(timeS * 10) % 100000);
                say(std::string(save(n, fbW, fbH, uiOn) ? "Saved " : "This folder is read-only, could not save ") + n);
                break;
            }
            case GLFW_KEY_F11: fullScreen(); break;
            case GLFW_KEY_ESCAPE:
                if (glfwGetWindowMonitor(win)) fullScreen();
                else glfwSetWindowShouldClose(win, 1);
                break;
#endif
            default: break;
        }
    }
    void click(vec2 p) {
        if (!measure) return;
        vec3 h;
        if (!pick(p, h)) return;
        if (measure == 2) {
            mB = h;
            measure = 3;
        } else {
            mA = h;
            measure = 2;
        }
    }
    void look(float dx, float dy) {
        float s = .0042f * cam.fov / 62;
        cam.yaw += dx * s;
        cam.pitch = clampv(cam.pitch - dy * s, -1.55f, 1.4f);
        fly = false;
    }

    void move(float dt) {
        auto K = [&](int k) { return win && glfwGetKey(win, k) == GLFW_PRESS; };
        vec3 f = cam.dir(), rt = normalize(cross(f, {0, 1, 0})), in(0);
        float fw = (K(GLFW_KEY_W) || K(GLFW_KEY_UP)) - (K(GLFW_KEY_S) || K(GLFW_KEY_DOWN)) + axes[1],
              sd = (K(GLFW_KEY_D) || K(GLFW_KEY_RIGHT)) - (K(GLFW_KEY_A) || K(GLFW_KEY_LEFT)) + axes[0],
              up = (K(GLFW_KEY_E) || K(GLFW_KEY_SPACE)) - (K(GLFW_KEY_Q) || K(GLFW_KEY_C)) + axes[2];
        bool fast = K(GLFW_KEY_LEFT_SHIFT) || K(GLFW_KEY_RIGHT_SHIFT);
        if (fly) {
            flyT += dt / flyD;
            float t = clampv(flyT, 0.f, 1.f), s = t * t * t * (t * (t * 6 - 15) + 10);
            vec3 a = from.eye, b = to.eye;
            vec3 p = mix(a, b, s);
            float d = length(b - a);
            p.y += std::sin(PI * s) * std::min(220.f, d * .16f);
            vec2 m = toMap(p);
            if (length(m) < 2000) p.y = std::max(p.y, world.ter.at(m) + 1.6f + std::sin(PI * s) * 14);
            cam.eye = p;
            cam.yaw = lerp(from.yaw, to.yaw, s);
            cam.pitch = lerp(from.pitch, to.pitch, s);
            cam.fov = lerp(from.fov, to.fov, s);
            if (t >= 1) {
                fly = false;
                cam = to;
            }
            if (fw || sd || up) fly = false;
            return;
        }
        if (walk) {
            float v = fast ? 6.5f : 1.5f;
            vec3 g = normalize({f.x, 0, f.z});
            vec3 d = g * fw + rt * sd;
            float l = length(d);
            if (l > 1) d = d / l;
            vec2 p = toMap(cam.eye), q = p + vec2(d.x, -d.z) * (v * dt);
            if (!world.blocked(q, .35f)) p = q;
            else if (!world.blocked({q.x, p.y}, .35f)) p.x = q.x;
            else if (!world.blocked({p.x, q.y}, .35f)) p.y = q.y;
            float gy = world.groundAt(p) + 1.7f;
            float bob = l > .1f ? std::sin(timeS * (fast ? 13 : 8.5f)) * .022f : 0;
            cam.eye = toWorld(p, lerp(cam.eye.y, gy + bob, std::min(1.f, dt * 12)));
        } else {
            vec2 m = toMap(cam.eye);
            float g = length(m) < 2000 ? world.ter.at(m) : world.ter.lo - 40, h = std::max(2.f, cam.eye.y - g),
                  v = clampv(h * .85f, 7.f, 700.f) * speed * (fast ? 3.5f : 1.f);
            vec3 d = f * fw + rt * sd + vec3(0, 1, 0) * up;
            float l = length(d);
            if (l > 1) d = d / l;
            cam.eye += d * (v * dt);
            m = toMap(cam.eye);
            float R = length(m);
            if (R > 5200) {
                m = m * (5200 / R);
                cam.eye.x = m.x;
                cam.eye.z = -m.y;
            }
            cam.eye.y = clampv(cam.eye.y, R < 2000 ? world.ter.at(m) + 1.2f : world.ter.lo - 30, 5200.f);
        }
    }

    static std::string fmt(const char* f, ...) {
        char b[256];
        va_list a;
        va_start(a, f);
        std::vsnprintf(b, sizeof b, f, a);
        va_end(a);
        return b;
    }
    void hud(float dt) {
        Ui& u = r.ui;
        const float S = ui, W = float(fbW), H = float(fbH);
        const Color ink(255, 255, 255), dim(255, 255, 255, 178), panel(16, 24, 26, 176), red(226, 74, 58);
        bool narrow = W / S < 620;
        labels();
        if (measure > 1) {
            auto P = [&](vec3 p, vec2& o) {
                vec4 c = r.viewProj.mul(p);
                if (c.w < .1f) return false;
                o = {(c.x / c.w * .5f + .5f) * W, (.5f - c.y / c.w * .5f) * H};
                return true;
            };
            vec3 e = mB;
            if (measure == 2 && !pick(mouse, e)) e = mA;
            vec2 a, b;
            if (P(mA, a) && P(e, b)) {
                u.line(a, b, 5 * S, Color(10, 16, 18, 170));
                u.line(a, b, 2.4f * S, ink);
                for (vec2 q : {a, b}) {
                    u.ring(q.x, q.y, 7 * S, 7 * S, red);
                    u.ring(q.x, q.y, 7 * S, 2 * S, ink);
                }
                float d = length(e - mA);
                vec2 m = toMap(e) - toMap(mA);
                std::string s = d < 1000 ? fmt("%.1f m", d) : fmt("%.3f km", d / 1000),
                            s2 = fmt("level %.1f m, rise %+.1f m", length(m), e.y - mA.y);
                vec2 c = mix(a, b, .5f);
                float w = std::max(r.text.width(s, 19 * S), r.text.width(s2, 12 * S, 1)) + 22 * S;
                u.box(c.x - w / 2, c.y - 58 * S, w, 48 * S, 9 * S, Color(16, 24, 26, 220));
                u.text(c.x - w / 2 + 11 * S, c.y - 36 * S, 19 * S, s, ink);
                u.text(c.x - w / 2 + 11 * S, c.y - 19 * S, 12 * S, s2, dim, 0, 1);
            }
        }
        // place panel
        vec2 m = toMap(cam.eye);
        double la, lo;
        world.proj.toGeo(m, la, lo);
        streetT -= dt;
        if (streetT < 0) {
            streetT = .3f;
            street = length(m) < 2000 ? world.streetAt(m) : "";
        }
        float g = length(m) < 2000 ? world.ter.at(m) : 0;
        std::string t = street.empty() ? (length(m) > 2000  ? "Outside the model"
                                          : length(m) < 700 ? "Vila Verde"
                                                            : "Vila Verde, outskirts")
                                       : street,
                    s = fmt("%.5f° N  %.5f° W", la, -lo),
                    s3 = length(m) > 2000 ? fmt("%.0f m from the library", length(m))
                         : walk           ? fmt("%.0f m above sea level", g)
                                          : fmt("%.0f m above ground, %.0f m above sea", cam.eye.y - g, cam.eye.y);
        float pw =
            std::max({r.text.width(t, 19 * S), r.text.width(s, 12.5f * S, 1), r.text.width(s3, 12.5f * S, 1)}) + 28 * S;
        u.box(14 * S, 14 * S, pw, 74 * S, 10 * S, panel);
        u.text(28 * S, 40 * S, 19 * S, t, ink);
        u.text(28 * S, 59 * S, 12.5f * S, s, dim, 0, 1);
        u.text(28 * S, 76 * S, 12.5f * S, s3, dim, 0, 1);
        // clock
        static const char* mon[] = {"January", "February", "March",     "April",   "May",      "June",
                                    "July",    "August",   "September", "October", "November", "December"};
        float rise, set;
        riseSet(env.month, env.day, 41.65, -8.436, rise, set);
        auto clk = [&](float h) {
            int q = int(std::lround(h * 60)) % 1440;
            return fmt("%02d:%02d", q / 60, q % 60);
        };
        std::string a = clk(env.hours), b = fmt("%d %s", env.day, mon[env.month - 1]),
                    c = "Sun " + clk(rise) + " to " + clk(set);
        if (!narrow) {
            float cw = std::max(r.text.width(c, 12.5f * S, 1),
                                r.text.width(a, 19 * S) + 10 * S + r.text.width(b, 13 * S, 1)) +
                       28 * S,
                  x = W - cw - 14 * S;
            u.box(x, 14 * S, cw, 56 * S, 10 * S, panel);
            u.text(x + 14 * S, 40 * S, 19 * S, a, ink);
            u.text(x + 24 * S + r.text.width(a, 19 * S), 40 * S, 13 * S, b, dim, 0, 1);
            u.text(x + 14 * S, 59 * S, 12.5f * S, c, dim, 0, 1);
        }
        // what the colours mean while the mapped / estimated view is on
        if (env.source) {
            static const char* K[] = {"Mapped outline", "Placed by eye or estimated"};
            const Color sw[] = {Color(38, 150, 196), Color(236, 138, 44)};
            float w = 24 * S, x, y = narrow ? 98 * S : 14 * S;
            for (auto k : K) w += r.text.width(k, 14 * S) + 34 * S;
            x = narrow ? 14 * S : (W - w) / 2;
            u.box(x, y, w, 34 * S, 10 * S, panel);
            x += 18 * S;
            for (int i = 0; i < 2; i++) {
                u.box(x, y + 11 * S, 12 * S, 12 * S, 3 * S, sw[i]);
                u.text(x + 19 * S, y + 22 * S, 14 * S, K[i], ink);
                x += r.text.width(K[i], 14 * S) + 34 * S;
            }
        }
        // minimap
        if (mini && !narrow && !touch) {
            float R = 84 * S, x = W - R - 20 * S, y = H - R - (page > 0 && W / S < 1180 ? 92 : 20) * S,
                  span = walk || cam.eye.y - g < 40 ? 260.f : clampv((cam.eye.y - g) * 2.2f, 330.f, 2150.f);
            u.ring(x, y, R + 4 * S, R + 4 * S, Color(16, 24, 26, 210));
            vec2 centre = span > 1900 || length(m) > 2000 ? vec2() : m;
            if (length(m) > 2000) span = 2150;
            u.minimap(x, y, R, centre, span, cam.yaw, H);
            vec2 off = m - centre;
            float ss = std::sin(cam.yaw), cc = std::cos(cam.yaw);
            vec2 q((off.x * cc - off.y * ss) / span * R, -(off.x * ss + off.y * cc) / span * R);
            if (length(q) > R - 6 * S) q = q * ((R - 6 * S) / length(q));
            {
                u.ring(x + q.x, y + q.y, 7 * S, 7 * S, ink);
                u.ring(x + q.x, y + q.y, 5 * S, 5 * S, red);
                u.line({x + q.x, y + q.y - 7 * S}, {x + q.x, y + q.y - 17 * S}, 3 * S, red);
            }
            vec2 n(-ss * (R - 11 * S), -cc * (R - 11 * S));
            u.ring(x + n.x, y + n.y, 9 * S, 9 * S, Color(16, 24, 26, 235));
            u.text(x + n.x - r.text.width("N", 11 * S) / 2, y + n.y + 4 * S, 11 * S, "N", ink);
        }
        {  // the credit the map's licence asks for, wherever there is room
            float y = !page ? H - 38 * S : W / S >= 1480 ? H - 18 * S : (narrow && env.source ? 150 : 106) * S;
            u.text(18 * S, y, 11.5f * S, "Map © OpenStreetMap contributors, Overture Maps, Microsoft; land use © DGT",
                   Color(255, 255, 255, 200), .3f, 1);
        }
        if (!page && !help) {
            std::string k = walk ? "WASD walk, Shift run, F fly" : "WASD fly, Q E down and up, F walk";
            k += ", drag to look, 1 to 9 places, H help";
            u.text(18 * S, H - 18 * S, 12.5f * S, k, Color(255, 255, 255, 215), .3f, 1);
        }
        if (help) {
            static const char* L[][2] = {{"W A S D", "Move (arrow keys too)"},
                                         {"Drag", "Look around"},
                                         {"Q  E", "Down and up"},
                                         {"Shift, wheel", "Faster, change speed"},
                                         {"F", "Walk or fly"},
                                         {"1 to 9, 0", "Go to a landmark, 0 for the overview"},
                                         {"T, Shift T", "Later or earlier"},
                                         {"Y, Shift Y", "A week later or earlier"},
                                         {"N", "Night or day"},
                                         {"K", "Let the clock run"},
                                         {"L", "Names: streets, shops, off"},
                                         {"R", "Measure a distance"},
                                         {"V", "Show which outlines are mapped"},
                                         {"M, U", "Minimap, hide all panels"},
                                         {"G", "Drawing speed"},
                                         {"P", "Save a picture"},
                                         {"F11", "Full screen"},
                                         {"Esc", "Quit"}};
            int n = int(sizeof L / sizeof *L) - (page > 0 ? 3 : 0);
            float w = 420 * S, h = (n * 23 + 58) * S, x = (W - w) / 2, y = (H - h) / 2;
            u.box(x, y, w, h, 14 * S, Color(16, 24, 26, 236));
            u.text(x + 22 * S, y + 34 * S, 18 * S, "Controls", ink);
            u.text(x + w - 22 * S - r.text.width(VERSION, 12 * S), y + 34 * S, 12 * S, VERSION, dim, 0, 1);
            for (int i = 0; i < n; i++) {
                u.text(x + 22 * S, y + (62 + i * 23) * S, 13 * S, L[i][0], ink);
                u.text(x + 142 * S, y + (62 + i * 23) * S, 13 * S, L[i][1], dim, 0, 1);
            }
        }
        if (toast > 0) {
            toast -= dt;
            float al = std::min(1.f, toast * 2), w = r.text.width(toastText, 15 * S) + 30 * S,
                  y = H - (page > 0 ? 126 : 92) * S;
            u.box((W - w) / 2, y, w, 34 * S, 17 * S, Color(16, 24, 26, int(210 * al)));
            u.text((W - w) / 2 + 15 * S, y + 22 * S, 15 * S, toastText, Color(255, 255, 255, int(255 * al)));
        }
    }
    void labels() {
        if (labelMode == 2) return;
        struct B {
            float x0, y0, x1, y1;
        };
        std::vector<B> used;
        Ui& u = r.ui;
        const float S = ui;
        vec2 m = toMap(cam.eye);
        float g = length(m) < 2000 ? world.ter.at(m) : 80, h = std::max(2.f, cam.eye.y - g);
        used.push_back({0, 0, 330 * S, 100 * S});
        if (mini && !touch) used.push_back({fbW - 210 * S, fbH - 282 * S, float(fbW), float(fbH)});
        used.push_back({fbW - 220 * S, 0, float(fbW), 80 * S});
        int shown = 0;
        for (auto& l : world.labels) {
            if (l.kind == 2 && labelMode != 1) continue;
            float d = length(l.p - cam.eye), lim = l.kind == 2   ? 130 + h * .8f
                                                   : l.kind == 1 ? 900 + h * 3
                                                   : l.prio >= 8 ? 480 + h * 6
                                                                 : 260 + h * 3;
            if (d > lim || (l.kind == 2 && h > 260)) continue;
            vec4 c = r.viewProj.mul(l.p);
            if (c.w < 2) continue;
            float x = (c.x / c.w * .5f + .5f) * fbW, y = (.5f - c.y / c.w * .5f) * fbH;
            if (x < 0 || x > fbW || y < 20 * S || y > fbH) continue;
            float al = smoothst(lim, lim * .8f, d),
                  sz = (l.kind == 1   ? 15.f
                        : l.prio >= 8 ? 14.5f
                                      : 12.5f) *
                       S,
                  w = r.text.width(l.text, sz, l.kind == 2);
            B b{x - w / 2 - 6 * S, y - sz - 6 * S, x + w / 2 + 6 * S, y + 7 * S};
            bool hit = false;
            for (auto& q : used) hit |= b.x0 < q.x1 && b.x1 > q.x0 && b.y0 < q.y1 && b.y1 > q.y0;
            if (hit) continue;
            bool hidden = (l.kind == 0 || l.kind == 2) && d < 900 && !world.sees(cam.eye, l.p);
            if (hidden && l.kind == 2) continue;
            if (hidden) al *= .5f;  // behind other buildings
            used.push_back(b);
            if (++shown > 46) break;
            vec4 bt = r.viewProj.mul(l.p - vec3(0, l.kind == 1 ? 26.f : l.prio >= 8 ? 1.5f : 3.f, 0));
            if (bt.w > 1 && l.kind != 3) {
                float by = (.5f - bt.y / bt.w * .5f) * fbH;
                if (by > y + 8 * S)
                    u.line({x, y + 5 * S}, {x, std::min(by, y + 70 * S)}, 1.4f * S,
                           Color(255, 255, 255, int(190 * al)));
            }
            Color k = l.kind == 3 ? Color(196, 230, 250) : l.kind == 1 ? Color(255, 236, 190) : Color(255, 255, 255);
            k.a = uint8_t(255 * al);
            u.text(x - w / 2, y, sz, l.text, k, .3f, l.kind == 2);
        }
    }

    void loading() {
        size_t total = steps.size() + size_t(TEX_LAYERS + LEAF_LAYERS + 2), done = step + size_t(texCount);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, fbW, fbH);
        glClearColor(.075f, .1f, .105f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        Ui& u = r.ui;
        float S = ui, W = float(fbW), H = float(fbH), bw = std::min(360 * S, W * .7f), x = (W - bw) / 2, y = H / 2;
        if (failed) {
            u.text(x, y, 15 * S, error, Color(255, 180, 170));
            r.flushUi(fbW, fbH);
            return;
        }
        u.text(x, y - 20 * S, 30 * S, "Vila Verde", Color(255, 255, 255));
        u.text(x, y + 6 * S, 13.5f * S, stage, Color(255, 255, 255, 170), 0, 1);
        u.box(x, y + 20 * S, bw, 5 * S, 2.5f * S, Color(255, 255, 255, 40));
        u.box(x, y + 20 * S, std::max(5 * S, bw * float(done) / float(total)), 5 * S, 2.5f * S, Color(226, 74, 58));
        r.flushUi(fbW, fbH);
    }
    int texCount = 0;
    double readyAt = 0;
    float drawnHours = 0;
    std::vector<std::pair<std::string, double>> spent;  // seconds that each stage of the start took
    bool loadStep() {
        const std::string was = stage;
        const double from = glfwGetTime();
        const bool done = loadPart();
        auto at = std::find_if(spent.begin(), spent.end(), [&](auto& s) { return s.first == was; });
        if (at == spent.end()) spent.push_back({was, 0}), at = spent.end() - 1;
        at->second += glfwGetTime() - from;
        return done;
    }
    bool loadPart() {  // one unit of work; true when everything is ready
        if (ready || failed) return true;
        if (r.startPrograms()) return false;
        if (step == 0 && steps.empty()) {
            if (!world.load(error)) {
                failed = true;
                return true;
            }
            steps = world.steps();
            stage = steps[0].name;
            return false;
        }
        if (step < steps.size()) {
            steps[step].run();
            step++;
            stage = step < steps.size() ? steps[step].name : "Preparing the graphics card";
            return false;
        }
        if (int k = r.finishPrograms(error)) {
            failed = k < 0;
            return failed;
        }
        if (stage != "Lighting the town") {
            stage = "Mixing materials";
            if (r.textureStep()) texCount++;
            else stage = "Lighting the town";  // shown first, because this one takes a moment
            return false;
        }
        r.upload(world);
        ready = true;
        readyAt = glfwGetTime();
        cam = placeCam(1);
        logf(
            "%d buildings with a mapped outline, %d placed by eye or estimated, %.0f km of streets, %d trees, %zu triangles before close-up detail\n",
            world.stats.realBuildings, world.stats.estBuildings, world.stats.roadKm, world.stats.trees,
            world.stats.tris);
        return true;
    }
    void frame() {
        float now = float(glfwGetTime()), dt = std::min(.1f, now - last);
        last = now;
        int w, h;
        pixelSize(win, w, h);
        if (w > 0 && h > 0) {
            fbW = w;
            fbH = h;
        }
        int ww, wh;
        windowSize(win, ww, wh);
        if (page > 0) ui = page;
        else {
            float sx = 1, sy = 1;
#ifndef __EMSCRIPTEN__
            glfwGetWindowContentScale(win, &sx, &sy);  // the size of text that was chosen in the system settings
#endif
            const float dots = ww > 0 ? float(fbW) / float(ww) : 1.f;
            ui = clampv(std::max({sx, dots, float(fbH) / 1000}), 1.f, 3.f);
        }
        if (!ready) {
            loading();
            double t = glfwGetTime();
            do {
                if (loadStep()) break;
            } while (glfwGetTime() - t < .03);
            return;
        }
        timeS += dt;
        fps = lerp(fps, 1 / std::max(.001f, dt), .05f);
        if (clockRun) {
            env.hours += dt / 4;
            if (env.hours >= 24) env.hours -= 24;
        }
        move(dt);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        const float jump = std::fabs(env.hours - drawnHours);
        if (std::min(jump, 24 - jump) > .9f) r.restart();  // nothing of the old light may linger in the new picture
        drawnHours = env.hours;
        r.draw(world, cam, env, fbW, fbH, timeS, dt, false);
        if (uiOn) hud(dt);
        if (stats) {
            char t[160];
            std::snprintf(t, sizeof t, "%.0f pictures a second, %d x %d, %.1f million triangles", double(fps),
                          int(std::lround(float(fbW) * r.sharp)), int(std::lround(float(fbH) * r.sharp)),
                          double(r.trisDrawn) * 1e-6);
            r.ui.text((float(fbW) - r.text.width(t, 13 * ui)) / 2, 26 * ui, 13 * ui, t, Color(255, 255, 255), .35f);
            std::string l = "Start:";
            const float room = float(fbW) - 640 * ui;  // between the panels in the corners
            double sum = 0;
            for (auto& [n, s] : spent) {
                sum += s;
                if (s < .4) continue;
                std::snprintf(t, sizeof t, " %s %.1f s,", n.c_str(), s);
                l += t;
            }
            std::snprintf(t, sizeof t, " in all %.1f s, shown after %.1f s", sum, readyAt);
            if (r.text.width(l + t, 11 * ui) > room) l = "Start:";
            l += t;
            r.ui.text((float(fbW) - r.text.width(l, 11 * ui)) / 2, 44 * ui, 11 * ui, l, Color(255, 255, 255), .35f);
        }
        r.flushUi(fbW, fbH);
    }
#ifndef __EMSCRIPTEN__
    int winX = 80, winY = 80, winW = 1440, winH = 860;  // the window before it filled the screen
    void fullScreen() {
        if (glfwGetWindowMonitor(win)) {
            glfwSetWindowMonitor(win, nullptr, winX, winY, winW, winH, 0);
            return;
        }
        glfwGetWindowPos(win, &winX, &winY);
        glfwGetWindowSize(win, &winW, &winH);
        int n = 0;
        GLFWmonitor** all = glfwGetMonitors(&n);
        GLFWmonitor* on = glfwGetPrimaryMonitor();
        for (int k = 0; k < n; k++) {  // the screen that holds the middle of the window
            int x, y;
            glfwGetMonitorPos(all[k], &x, &y);
            const GLFWvidmode* m = glfwGetVideoMode(all[k]);
            const int cx = winX + winW / 2, cy = winY + winH / 2;
            if (m && cx >= x && cx < x + m->width && cy >= y && cy < y + m->height) on = all[k];
        }
        if (const GLFWvidmode* m = on ? glfwGetVideoMode(on) : nullptr)
            glfwSetWindowMonitor(win, on, 0, 0, m->width, m->height, m->refreshRate);
        glfwSwapInterval(1);
    }
    // Draws fewer pixels when the graphics card cannot keep up, and more again when it can. The web page does this
    // itself.
    double paceFrom = 0;
    int paceFrames = 0, slow = 0, quick = 0;
    float most = 1;
    void keepPace(double now) {
        if (now - readyAt < 4 || glfwGetWindowAttrib(win, GLFW_ICONIFIED)) {
            paceFrom = now;
            paceFrames = 0;
            return;
        }
        paceFrames++;
        if (now - paceFrom < 2.5) return;
        const double v = paceFrames / (now - paceFrom);
        paceFrom = now;
        paceFrames = 0;
        const GLFWvidmode* m = glfwGetPrimaryMonitor() ? glfwGetVideoMode(glfwGetPrimaryMonitor()) : nullptr;
        const double rate = m && m->refreshRate > 0 ? m->refreshRate : 60;  // the screen may show no more than this
        slow = v < std::min(36., rate * .7) ? slow + 1 : 0;
        quick = v > std::min(56., rate * .9) && r.sharp < most ? quick + 1 : 0;
        if (slow > 1 && r.sharp > .5f) {
            if (r.sharp < 1) most = r.sharp * .82f;
            r.sharp = std::max(.45f, r.sharp * .82f);
            slow = 0;
        } else if (quick > 3) {
            r.sharp = std::min(most, r.sharp / .82f);
            quick = 0;
        }
    }
    // Renders one picture of any size, averaged over several frames.
    bool save(const std::string& file, int W, int H, bool withUi) {
        GLuint fb[2], rb[2], tx;
        glGenFramebuffers(2, fb);
        glGenRenderbuffers(2, rb);
        glGenTextures(1, &tx);
        glBindFramebuffer(GL_FRAMEBUFFER, fb[0]);
        glBindRenderbuffer(GL_RENDERBUFFER, rb[0]);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, W, H);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[0]);
        glBindRenderbuffer(GL_RENDERBUFFER, rb[1]);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, W, H);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb[1]);
        int ow = fbW, oh = fbH;
        float ou = ui;
        fbW = W;
        fbH = H;
        ui = std::max(1.f, H / 900.f);
        r.restart();
        for (int k = 0; k < samples; k++) r.draw(world, cam, env, W, H, timeS, .016f, true);
        if (withUi) hud(0);
        r.flushUi(W, H);
        fbW = ow;
        fbH = oh;
        ui = ou;
        glBindFramebuffer(GL_FRAMEBUFFER, fb[1]);
        glBindTexture(GL_TEXTURE_2D, tx);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, W, H, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tx, 0);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, fb[0]);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb[1]);
        glBlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, fb[1]);
        std::vector<uint8_t> px(size_t(W) * H * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, W, H, GL_RGB, GL_UNSIGNED_BYTE, px.data());
        stbi_flip_vertically_on_write(1);
        const bool saved = stbi_write_png(file.c_str(), W, H, 3, px.data(), W * 3) != 0;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(2, fb);
        glDeleteRenderbuffers(2, rb);
        glDeleteTextures(1, &tx);
        return saved;
    }
#endif
};
static App app;

// Compares model distances with geodesic distances on the WGS84 ellipsoid: the proof of the 1:1 scale.
static int check() {
    std::string e;
    if (!app.world.load(e)) {
        logf("%s\n", e.c_str());
        return 1;
    }
    auto& w = app.world;
    double worst = 0, worstPct = 0;
    int n = 0;
    for (auto& [id, k] : w.osm.nodes) {
        double d = length(k.p);
        if (d > MODEL_RADIUS || d < 1) continue;
        double g = geodesicMetres(w.proj.lat0, w.proj.lon0, k.lat, k.lon);
        worst = std::max(worst, std::fabs(g - d));
        worstPct = std::max(worstPct, std::fabs(g - d) / g * 100);
        n++;
    }
    logf(
        "Scale check over %d map points inside the 2 km circle\n  largest error against the WGS84 geodesic: %.1f cm (%.4f %%)\n",
        n, worst * 100, worstPct);
    struct P {
        const char* n;
        double la, lo;
    };
    P p[] = {{"Library", 41.64925280, -8.43605065},
             {"Town hall", 41.6485621, -8.4363736},
             {"New church", 41.6478752, -8.4360151},
             {"Old church of Sao Paio", 41.6431236, -8.431218},
             {"Quinta da Praia Verde", 41.6470942, -8.4163365}};
    for (int i = 1; i < 5; i++) {
        vec2 a = w.proj.toMap(p[0].la, p[0].lo), b = w.proj.toMap(p[i].la, p[i].lo);
        logf("  Library to %-24s model %8.2f m   geodesic %8.2f m\n", p[i].n, double(length(b - a)),
             geodesicMetres(p[0].la, p[0].lo, p[i].la, p[i].lo));
    }
    return worst < .25 ? 0 : 2;
}

static void onKey(GLFWwindow*, int k, int, int a, int m) {
    if (a == GLFW_PRESS || (a == GLFW_REPEAT && (k == GLFW_KEY_T || k == GLFW_KEY_Y))) app.key(k, m);
}
static void onButton(GLFWwindow* w, int b, int a, int) {
    if (b > 1) return;
    double x, y;
    glfwGetCursorPos(w, &x, &y);
    if (a == GLFW_PRESS) {
        app.drag = true;
        app.mx = x;
        app.my = y;
        app.still = 0;
    } else {
        if (app.drag && app.still < 5) {
            int ww, wh;
            windowSize(w, ww, wh);
            app.click({float(x * app.fbW / std::max(1, ww)), float(y * app.fbH / std::max(1, wh))});
        }
        app.drag = false;
    }
}
static void onMove(GLFWwindow* w, double x, double y) {
    int ww, wh;
    windowSize(w, ww, wh);
    app.mouse = {float(x * app.fbW / std::max(1, ww)), float(y * app.fbH / std::max(1, wh))};
    if (app.drag && app.ready) {
        app.look(float(x - app.mx), float(y - app.my));
        app.still += float(std::fabs(x - app.mx) + std::fabs(y - app.my));
    }
    app.mx = x;
    app.my = y;
}
static void onWheel(GLFWwindow*, double, double y) {
    if (!app.ready) return;
    if (app.walk) {
        app.cam.fov = clampv(app.cam.fov - float(y) * 3, 22.f, 80.f);
        return;
    }
    app.fly = false;
    vec2 m = toMap(app.cam.eye);
    float g = length(m) < 2000 ? app.world.ter.at(m) : 60;
    float s = clampv((app.cam.eye.y - g) * .14f, 1.5f, 160.f) * float(clampv(y, -3., 3.));
    vec3 e = app.cam.eye + app.cam.dir() * s;
    vec2 q = toMap(e);
    if (length(q) < 5000 && e.y > (length(q) < 2000 ? app.world.ter.at(q) + 1.5f : 20) && e.y < 5000) app.cam.eye = e;
}

#ifdef __EMSCRIPTEN__
extern "C" {  // called by the page around the canvas
EMSCRIPTEN_KEEPALIVE void vv_go(int k) { app.go(k); }
EMSCRIPTEN_KEEPALIVE void vv_key(int k, int shift) { app.key(k, shift ? GLFW_MOD_SHIFT : 0); }
EMSCRIPTEN_KEEPALIVE void vv_hours(float h) { app.env.hours = h; }
EMSCRIPTEN_KEEPALIVE float vv_getHours() { return app.env.hours; }
EMSCRIPTEN_KEEPALIVE void vv_axis(int i, float v) {
    if (i >= 0 && i < 3) app.axes[i] = v;
}
EMSCRIPTEN_KEEPALIVE void vv_look(float x, float y) {
    if (app.ready) app.look(x, y);
}
EMSCRIPTEN_KEEPALIVE void vv_dolly(float s) { onWheel(nullptr, 0, s); }
EMSCRIPTEN_KEEPALIVE void vv_touch(int on) { app.touch = on; }
EMSCRIPTEN_KEEPALIVE int vv_state() {
    return app.failed ? -1
           : app.ready
               ? 1 | (app.walk ? 2 : 0) | (app.env.source ? 4 : 0) | (app.measure ? 8 : 0) | (app.labelMode << 4)
               : 0;
}
}
static void tick() { app.frame(); }
#endif

#ifdef __EMSCRIPTEN__
static int run(int argc, char** argv);
extern "C" {
// The page decides when to begin and how large the picture is, in device pixels.
EMSCRIPTEN_KEEPALIVE void vv_start(int level, int w, int h, float scale) {
    app.r.q = Quality::of(level);
    pageW = w;
    pageH = h;
    app.page = scale;
    run(0, nullptr);
}
EMSCRIPTEN_KEEPALIVE void vv_resize(int w, int h, float scale) {
    app.page = scale;
    pageW = w;
    pageH = h;
    emscripten_set_canvas_element_size("#canvas", w, h);
}
}
static int run(int argc, char** argv) {
#else
int main(int argc, char** argv) {
#endif
    std::string shot, view, camArg;
    int W = 1440, H = 860;
    bool doCheck = false, noUi = false, full = false, sized = false, picked = false;
    useConsole();
    std::vector<std::string> batch;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--check") doCheck = true;
        else if (a == "--shot") shot = next();
        else if (a == "--view") view = next();
        else if (a == "--cam") camArg = next();
        else if (a == "--size") sized = std::sscanf(next().c_str(), "%dx%d", &W, &H) == 2;
        else if (a == "--time") {
            int h = 12, m = 0;
            std::sscanf(next().c_str(), "%d:%d", &h, &m);
            app.env.hours = h + m / 60.f;
        } else if (a == "--date") std::sscanf(next().c_str(), "%d-%d", &app.env.month, &app.env.day);
        else if (a == "--source") app.env.source = true;
        else if (a == "--no-ui") noUi = true;
        else if (a == "--fullscreen") full = true;
        else if (a == "--quality") app.r.q = Quality::of(std::atoi(next().c_str())), picked = true;
        else if (a == "--batch") batch.push_back(next());
        else if (a == "--samples") app.samples = clampv(std::atoi(next().c_str()), 1, 1024);
        else if (a == "--version") {
            logf("%s\n", VERSION);
            return 0;
        } else {
            logf(
                "Vila Verde at 1:1\n  (no arguments)        open the model\n  --check               verify the scale against geodesic distances\n  --shot FILE.png       render one picture and quit, with:\n      --view N          a numbered place, 0 to 9\n      --cam E,N,H,YAW,PITCH[,FOV]   metres east and north of the library, metres above ground, degrees\n      --size 1920x1080  --time 18:30  --date 6-13  --source  --no-ui\n  --quality 0|1|2       0 for modest hardware, 2 for fast graphics cards; chosen by the card if left out\n  --samples N           frames averaged into a saved picture (24)\n  --fullscreen          fill the screen, like F11\n  --version\n");
            return a == "--help" || a == "-h" ? 0 : 1;
        }
    }
    if (doCheck) return check();
    glfwSetErrorCallback([](int, const char* m) { std::fprintf(stderr, "window system: %s\n", m); });
    if (!glfwInit()) {
        complain("Could not start the window system.");
        return 1;
    }
#ifdef __EMSCRIPTEN__
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, 1);
#endif
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
#ifdef __EMSCRIPTEN__
    W = pageW;
    H = pageH;
#endif
    bool offscreen = !shot.empty() || !batch.empty();
    if (offscreen) glfwWindowHint(GLFW_VISIBLE, 0);
    GLFWmonitor* mon = full ? glfwGetPrimaryMonitor() : nullptr;
    if (mon) {
        auto* m = glfwGetVideoMode(mon);
        W = m->width;
        H = m->height;
    }
#ifndef __EMSCRIPTEN__
    int deskX = 0, deskY = 0, deskW = 0, deskH = 0;
    if (!mon && !offscreen && glfwGetPrimaryMonitor())
        glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(), &deskX, &deskY, &deskW, &deskH);
    if (deskW > 0 && deskH > 0 && !sized) {  // most of the screen, whatever its size
        W = std::max(640, deskW * 8 / 10);
        H = std::max(400, deskH * 84 / 100);
    }
#endif
    app.win = glfwCreateWindow(offscreen ? 64 : W, offscreen ? 64 : H, "Vila Verde 1:1", mon, nullptr);
    if (!app.win) {
        complain("This program needs a graphics card with OpenGL 3.3 or newer. Updating its driver may help.");
        return 1;
    }
    glfwMakeContextCurrent(app.win);
#ifdef _WIN32
    if (deskW > 0) glfwSetWindowPos(app.win, deskX + std::max(0, deskW - W) / 2, deskY + std::max(60, deskH - H) / 2);
#endif
#ifndef __EMSCRIPTEN__
    if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress)) {
        complain("Could not load OpenGL. Updating the driver of the graphics card may help.");
        return 1;
    }
    glfwSwapInterval(1);
    const std::string card = (const char*)glGetString(GL_RENDERER);
    logf("OpenGL %s, %s\n", (const char*)glGetString(GL_VERSION), card.c_str());
    if (!picked && !offscreen) app.r.q = Quality::of(Quality::suits(card));
#endif
    std::string err;
    if (!app.r.init(err)) {
        complain(err);
        return 1;
    }
    glfwSetKeyCallback(app.win, onKey);
    glfwSetMouseButtonCallback(app.win, onButton);
    glfwSetCursorPosCallback(app.win, onMove);
    glfwSetScrollCallback(app.win, onWheel);
#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop(tick, 0, 1);
#else
    if (offscreen) {
        while (!app.loadStep()) {}
        if (app.failed) {
            logf("%s\n", app.error.c_str());
            return 1;
        }
        auto one = [&](const std::string& file, const std::string& v, const std::string& c) {
            if (!v.empty()) app.cam = app.placeCam(clampv(std::atoi(v.c_str()), 0, NPLACES - 1));
            if (!c.empty()) {
                float q[6] = {0, 0, 50, 0, 0, 62};
                std::sscanf(c.c_str(), "%f,%f,%f,%f,%f,%f", q, q + 1, q + 2, q + 3, q + 4, q + 5);
                app.cam.eye = toWorld({q[0], q[1]},
                                      (length(vec2(q[0], q[1])) < 2000 ? app.world.groundAt({q[0], q[1]}) : 80) + q[2]);
                app.cam.yaw = q[3] * PI / 180;
                app.cam.pitch = q[4] * PI / 180;
                app.cam.fov = q[5];
            }
            double t = glfwGetTime();
            if (!app.save(file, W, H, !noUi)) complain("Could not write " + file);
            logf("%s  %.1f s, %d draws, %zu triangles\n", file.c_str(), glfwGetTime() - t, app.r.drawn,
                 app.r.trisDrawn);
        };
        if (!shot.empty()) one(shot, view, camArg);
        for (auto& b : batch) {
            char f[256], c[256];
            float h = -1;
            if (std::sscanf(b.c_str(), "%255[^;];%255[^;];%f", f, c, &h) >= 2) {
                if (h >= 0) app.env.hours = h;
                bool cam = std::strchr(c, ',');
                one(f, cam ? "" : c, cam ? c : "");
            }
        }
        glfwTerminate();
        return 0;
    }
    while (!glfwWindowShouldClose(app.win)) {
        app.frame();
        glfwSwapBuffers(app.win);
        app.keepPace(glfwGetTime());
        glfwPollEvents();
    }
    glfwTerminate();
#endif
    return 0;
}
