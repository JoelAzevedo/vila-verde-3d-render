// Vila Verde 3D render - window, input, camera, on-screen information and offscreen screenshots.
#include "film.h"
#include "onfoot.h"
#include "pace.h"
#include "renderer.h"
#include "settings.h"
#include "start.h"
#include "stories.h"
#include "toolbar.h"
#include "words.h"
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <mutex>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#define GLFW_INCLUDE_ES3
#include <GLFW/glfw3.h>
#else
#define GLAD_GL_IMPLEMENTATION
#include "glad/gl.h"
#include <thread>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#endif

using namespace vv;

#ifdef __EMSCRIPTEN__
EM_JS(void, pageStage, (const char* name, float from, float to, double seconds),
      { Module.stage(UTF8ToString(name), from, to, seconds); });
EM_JS(void, pageCursor, (int hand), { Module.canvas.style.cursor = hand ? 'pointer' : 'auto'; });
EM_JS(void, pageSay, (const char* text), { document.getElementById('said').textContent = UTF8ToString(text); });
EM_JS(void, pageHold, (int on), { Module.hold(on); });
EM_JS(double, pageTime, (),
      { return (document.timeline && document.timeline.currentTime || performance.now()) / 1000; });
#endif

#ifndef VV_VERSION
#define VV_VERSION "development"
#endif
static const char* const VERSION = "Version " VV_VERSION;

struct Place {
    const char *en, *pt;
    vec2 at;
    float h;
    vec2 target;
    float th;
};  // heights above local ground
static const Place PLACES[] = {
    {"Overview", "Vista geral", {-560, -820}, 430, {-60, 30}, 0},
    {"Library", "Biblioteca", {15, 55}, 7.5f, {-1, 6}, 5.2f},
    {"Town square", "Praça do Município", {-6, -100}, 9, {-19, -48}, 1},
    {"New parish church", "Igreja nova", {-30, -131.5f}, 5.2f, {-1, -148.6f}, 11},
    {"Chapel of Santo António", "Capela de Santo António", {23, -10.5f}, 2.8f, {41.5f, -1}, 4.2f},
    {"Praça da República", "Praça da República", {96, 78}, 34, {52, 190}, 0},
#ifndef VV_LIGHT  // these lie further out than the light edition reaches
    {"Fairground", "Campo da Feira", {-112, 452}, 19, {-196, 520}, 0},
#endif
    {"Fire station", "Quartel dos Bombeiros", {-198.5f, 257.5f}, 2.8f, {-215, 267}, 5.5f},
#ifndef VV_LIGHT
    {"Hospital", "Hospital da Misericórdia", {205, 425}, 24, {120, 480}, 3},
    {"Alívio sanctuary", "Santuário do Alívio", {172.5f, -2569}, 3.2f, {183.4f, -2534}, 9},
    {"Secondary school", "Escola Secundária", {262, -395}, 26, {165, -335}, 2},
#endif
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

// How far the camera may go, and how far there is ground under it.
static constexpr float EDGE = MODEL_RADIUS, FAR_OUT = EDGE * 2.2f;

struct App {
    GLFWwindow* win = nullptr;
    World world;
    Renderer r;
    Camera cam;
    Env env;
    bool ready = false, stats = false;
    bool walk = false, help = false, mini = true, uiOn = true, drag = false, touch = false;
    int labelMode = 0, measure = 0;
    vec3 mA, mB;
    int samples = 24;  // frames averaged into a saved picture
    float live = 0;    // seconds for which the town moves before it is saved, as it does in the window
    float speed = 1, timeS = 0, toast = 0, still = 0;
    std::string toastText, street, parish;
    float streetT = 0;
    double mx = 0, my = 0;
    vec2 mouse;
    bool fly = false;
    Camera from, to;
    float flyT = 0, flyD = 1, flyUp = 0;
    float axes[3] = {0, 0, 0};
    vec2 mid;  // middle of the model
    int fbW = 1280, fbH = 720;
    float ui = 1;
    float page = 0;  // pixels per CSS pixel when the program runs inside the web page, which has its own bar; else 0
    bool clockRun = false;

    Stories stories;
    bool onCard = false, landing = false;  // the button went down on a card; the flight ends on foot
    OnFoot foot;
    bool leap = false, near = false;  // the key for a jump went down; the right button brings things closer
    float lens = LENS, close = 26;    // vertical angle of the view on foot, and while things are closer
    vec3 drift;                       // speed in the air
    static constexpr float LENS = 66;

    void say(const std::string& s, float seconds = 2.6f) {
        toastText = s;
        toast = seconds;
    }
    // Held upright, a phone shows little of what lies to the left and right: there the view opens wider.
    float opened(float fov) const {
        const float asp = float(fbW) / float(std::max(fbH, 1));
        if (asp >= 1) return fov;
        const float wide = 2 * std::atan(std::tan(fov * PI / 360) * std::pow(asp, -.55f)) * 180 / PI;
        return std::min(wide, std::max(fov, 88.f));
    }
    Camera lensed() const {
        Camera c = cam;
        c.fov = opened(c.fov);
        return c;
    }
    // The closest place inside the model, a few steps from its edge.
    vec2 nearestInside(vec2 p) const {
        vec2 best = mid;
        for (float r2 = 4; r2 < 2500; r2 *= 1.04f)
            for (int a = 0; a < 64; a++) {
                const vec2 q = p + vec2(std::cos(float(a) * PI / 32), std::sin(float(a) * PI / 32)) * r2;
                if (world.in(q, 4)) return q;
            }
        return best;
    }
    Camera aim(vec2 at, float h, vec2 target, float th, float fov = 62) const {
        Camera c;
        c.eye = toWorld(at, world.groundAt(at) + h);
        const vec3 t = toWorld(target, world.ter.at(target) + th), d = normalize(t - c.eye);
        c.yaw = std::atan2(d.x, -d.z);
        c.pitch = std::asin(d.y);
        c.fov = fov;
        return c;
    }
    Camera placeCam(int k) const {
        const Place& p = PLACES[k];
        return aim(p.at, p.h, p.target, p.th, k == 0 ? 50.f : 62.f);
    }
    void go(int k) {
        if (!ready || k < 0 || k >= NPLACES) return;
        const Place& p = PLACES[k];
        const bool down = k && (walk || landing);  // whoever is on foot gets to a place in the street
        Camera c = placeCam(k);
        if (down) {
            const vec2 at = world.solid.nearest(p.at, ROOM, 60);
            c = aim(at, world.footAt(at) - world.groundAt(at) + OnFoot::EYES, p.target, p.th, LENS);
            c.pitch = clampv(c.pitch, -.2f, .35f);
        }
        flyTo(c);
        landing = down;
        say(tr(p.en, p.pt));
    }
    // To the place of a story, which then stands in the part of the picture that its card leaves free.
    void visit(int k) {
        if (!ready || k < 0 || k >= int(stories.all.size())) return;
        const Stories::Story& s = stories.all[size_t(k)];
        const bool down = walk || landing;
        Camera c = aim(s.eye, s.h, s.target, s.th);
        const float focal = float(fbH) / 2 / std::tan(opened(c.fov) * PI / 360);
        if (float(fbW) / ui < 620) c.pitch -= std::atan(.24f * float(fbH) / focal);
        else c.yaw -= std::atan(std::min(209 * ui, .22f * float(fbW)) / focal);
        flyTo(c);
        landing = down;
    }
    void flyTo(const Camera& c) {
        from = cam;
        to = c;
        const float d = length(to.eye - from.eye);
        fly = true;
        flyT = 0;
        flyD = clampv(.9f + d / 900, 1.1f, 3.6f);
        walk = landing = false;
        // high enough to pass over the houses on the way
        flyUp = 0;
        for (int i = 1; i < 80; i++) {
            const float s = float(i) / 80, bow = std::sin(PI * s);
            const vec3 p = mix(from.eye, to.eye, s) + vec3(0, bow * std::min(220.f, d * .16f), 0);
            if (const Building* b = world.buildingAt(toMap(p), 1); b && bow > .12f)
                flyUp = std::max(flyUp, (above(toMap(p), *b) + 1.5f - p.y) / bow);
        }
        flyUp = std::min(flyUp, 90.f);
        while (to.yaw - from.yaw > PI) to.yaw -= 2 * PI;
        while (to.yaw - from.yaw < -PI) to.yaw += 2 * PI;
    }
    static constexpr float ROOM = .34f;  // round whoever is put down somewhere
    void setWalk(bool on) {
        walk = on;
        landing = false;
        drift = vec3();
        if (!on) return;
        const vec2 here = toMap(cam.eye),
                   p = world.solid.nearest(world.in(here, 2) ? here : nearestInside(here), ROOM, 60);
        lens = LENS;
        if (length(p - here) < .8f && cam.eye.y - world.footAt(p) < 18) return foot.fall(world, p, cam.eye);
        Camera c = cam;  // from high up, or from above a roof, down into the nearest street
        c.eye = toWorld(p, world.footAt(p) + OnFoot::EYES);
        c.pitch = clampv(cam.pitch, -.2f, .2f);
        c.fov = LENS;
        flyTo(c);
        landing = true;
    }

    // The mouse belongs to the view while one walks, as in any first-person game: it looks around without a button.
    // Escape gives it back, and so does a card with something to click on, until that is closed.
    bool held = false, regain = false;
    float mouseSpeed = 1;
    void hold(bool on) {
        if (touch || on == held) return;
#ifdef __EMSCRIPTEN__
        pageHold(on);  // the browser decides, see vv_held
#else
        glfwSetInputMode(win, GLFW_CURSOR, on ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        if (glfwRawMouseMotionSupported()) glfwSetInputMode(win, GLFW_RAW_MOUSE_MOTION, on);
        glfwGetCursorPos(win, &mx, &my);
        gotMouse(on);
#endif
    }
    void gotMouse(bool on) {
        held = on;
        drag = near = false;
        if (on) {
            regain = false;
            toast = std::min(toast, .4f);
            if (!std::exchange(taught, true))
                say(tr("The mouse looks around now, Esc gives it back", "Agora o rato olha em volta, Esc devolve-o"),
                    6);
        } else if (walk && !regain)
            say(page > 0 ? tr("Click to look around again", "Clique para voltar a olhar em volta")
                         : tr("Click to look around again, Esc once more to quit",
                              "Clique para voltar a olhar em volta, Esc outra vez para sair"),
                5);
    }
    bool taught = false;
    void turn(float dx, float dy, bool raw) {  // by what the mouse moved, in its own steps or in points of the screen
        if (fly) return;
        const float s = (raw ? .0012f : .0017f) * mouseSpeed * std::tan(cam.fov * PI / 360) / std::tan(LENS * PI / 360);
        cam.yaw += dx * s;
        cam.pitch = clampv(cam.pitch - dy * s, -1.5f, 1.5f);
    }
    void faster(float by) {
        mouseSpeed = clampv(mouseSpeed * by, .15f, 8.f);
        say(fmt(tr("Mouse speed %.0f %%", "Velocidade do rato: %.0f %%"), double(mouseSpeed) * 100));
        keep("mouse", double(mouseSpeed));
    }

    Pace pace;
    Toolbar tools;
    float barHigh = 72;                    // from the lower edge to the top of the bar, in the units of the interface
    bool sliding = false, posing = false;  // the hours follow the mouse; a picture is being saved, without the bar
    std::string paceText() const {
        return pace.limit ? fmt(tr("Max %d FPS", "Máx. %d FPS"), pace.limit) : tr("No FPS limit", "Sem limite de FPS");
    }
    void limitTo(int fps) {
        pace.limit = clampv(fps, 0, Pace::MOST);
        keep("fps", pace.limit);
#ifndef __EMSCRIPTEN__
        follow();
#endif
        std::string s = paceText();
        if (pace.beyond()) {
            s += fmt(tr(". This screen shows %d a second", ". Este ecrã mostra %d por segundo"), pace.screen());
            if (page > 0 && float(fbW) / ui > 640)
                s += tr(", and a browser draws no more", ", e um navegador não desenha mais");
        }
        say(s, pace.beyond() ? 5.f : 2.6f);
    }
    void use() {  // the story of what one looks at, or else of what is beside one
        if (stories.reading()) return stories.close();
        if (stories.links(mouse)) return click(mouse);
        if (const int k = stories.beside(); k >= 0) stories.open(k);
        else
            say(tr("No story here. The numbers show where there are some.",
                   "Aqui não há história. Os números mostram onde há."));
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
            float gap = length(m) < EDGE ? p.y - world.groundAt(m) : 50;
            if (gap < .03f) {
                hit = p;
                return true;
            }
            t += clampv(gap * .4f, .02f, 12.f);
        }
        return false;
    }

    void key(int k, int mods) {
#ifndef __EMSCRIPTEN__
        if (k == GLFW_KEY_F11) return fullScreen();
        if (k == GLFW_KEY_ESCAPE) {
            if (stories.reading()) stories.close();
            else if (held) hold(false);
            else if (glfwGetWindowMonitor(win)) fullScreen();
            else glfwSetWindowShouldClose(win, 1);
            return;
        }
        if (start.choosing) {
            if (k == GLFW_KEY_ENTER || k == GLFW_KEY_KP_ENTER || k == GLFW_KEY_SPACE) choose(start.marked);
            else if (k == GLFW_KEY_E || k == GLFW_KEY_P) choose(k == GLFW_KEY_P);
            else if (k == GLFW_KEY_TAB) start.marked ^= 1;
            else if (k == GLFW_KEY_LEFT || k == GLFW_KEY_RIGHT) start.marked = k == GLFW_KEY_LEFT;
            return;
        }
#endif
        if (!ready) return;
        if (k == GLFW_KEY_ESCAPE) stories.close();
        bool sh = mods & GLFW_MOD_SHIFT;
        if (k >= GLFW_KEY_0 && k <= GLFW_KEY_9) go(k - GLFW_KEY_0);
        switch (k) {
            case GLFW_KEY_F: {
                const bool on = !(walk || landing);
                fly = false;
                setWalk(on);
                if (on) hold(true);
                else say(tr("Flying", "A voar"));
                break;
            }
            case GLFW_KEY_SPACE: leap = walk; break;
            case GLFW_KEY_E:
                if (walk) use();
                break;
            case GLFW_KEY_B:
                foot.sway = !foot.sway;
                say(foot.sway ? tr("Head moves with the steps", "A cabeça mexe com os passos")
                              : tr("Head kept still", "Cabeça parada"));
                break;
            case GLFW_KEY_H:
            case GLFW_KEY_F1: help = !help; break;
            case GLFW_KEY_M: mini = !mini; break;
            case GLFW_KEY_G: stats = !stats; break;
            case GLFW_KEY_X: limitTo(pace.next(sh ? -1 : 1)); break;
            case GLFW_KEY_I: stories.list(); break;
            case GLFW_KEY_ENTER:
            case GLFW_KEY_KP_ENTER:
                if (const int n = stories.next(); stories.reading() && n >= 0) {
                    stories.open(n);
                    visit(n);
                }
                break;
            case GLFW_KEY_U:
                uiOn = !uiOn;
                if (!uiOn) say(tr("Panels hidden. U shows them again", "Painéis escondidos. U volta a mostrá-los"), 4);
                break;
            case GLFW_KEY_L:
                labelMode = (labelMode + 1) % 3;
                env.streetNames = labelMode < 2;
                say(labelMode == 0   ? tr("Names: landmarks and streets", "Nomes: locais e ruas")
                    : labelMode == 1 ? tr("Names: shops and cafés too", "Nomes: também lojas e cafés")
                                     : tr("Names off", "Sem nomes"));
                break;
            case GLFW_KEY_V:
                env.source = !env.source;
                say(env.source ? tr("Buildings by origin", "Edifícios por origem") : tr("Normal view", "Vista normal"));
                break;
            case GLFW_KEY_R:
                measure = measure ? 0 : 1;
                say(measure ? tr("Click two points to measure", "Clique em dois pontos para medir")
                            : tr("Measuring off", "Medição desligada"));
                break;
            case GLFW_KEY_N: env.hours = env.hours > 7 && env.hours < 21 ? 22.6f : 10.6f; break;
            case GLFW_KEY_K:
                clockRun = !clockRun;
                say(clockRun
                        ? tr("Clock running: one hour per 4 seconds", "Relógio a andar: uma hora em cada 4 segundos")
                        : tr("Clock stopped", "Relógio parado"));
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
                say(std::string(save(n, fbW, fbH, uiOn) ? tr("Saved ", "Imagem guardada: ")
                                                        : tr("This folder is read-only, could not save ",
                                                             "Esta pasta é só de leitura, não foi possível guardar ")) +
                    n);
                break;
            }
#endif
            default: break;
        }
    }
    void click(vec2 p) {
        int to;
        if (uiOn && stories.click(p, to)) return visit(to);
        if (uiOn && !page) {
            int place;
            switch (tools.click(p, place)) {
                case Toolbar::PLACES:
                    if (place >= 0) go(place);
                    return;
                case Toolbar::STORIES: return key(GLFW_KEY_I, 0);
                case Toolbar::WALK: return key(GLFW_KEY_F, 0);
                case Toolbar::NAMES: return key(GLFW_KEY_L, 0);
                case Toolbar::SOURCE: return key(GLFW_KEY_V, 0);
                case Toolbar::MEASURE: return key(GLFW_KEY_R, 0);
                case Toolbar::LIMIT: return limitTo(pace.next(1));
                case Toolbar::HOUR:
                case Toolbar::MOUSE: return;
                case Toolbar::NONE: break;
            }
        }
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
        if (fly && landing) return;  // on the way down to the street
        float s = .0042f * cam.fov / 62;
        cam.yaw += dx * s;
        cam.pitch = clampv(cam.pitch - dy * s, -1.55f, 1.4f);
        fly = false;
    }

    // Flying goes over the houses, not through them.
    float above(vec2 m, const Building& h) const { return std::max(world.solid.roof(m), h.base + 2) + .7f; }
    bool airy(vec3 p) const {
        const Building* h = world.buildingAt(toMap(p), .35f);
        return !h || p.y > above(toMap(p), *h) - .05f;
    }
    vec3 aloft(vec3 a, vec3 b) const {
        const int n = clampv(int(length(b - a) / .5f) + 1, 1, 60);
        const vec3 step = (b - a) / float(n);
        for (int k = 0; k < n; k++) {
            const vec3 q = a + step;
            const vec2 m = toMap(q);
            const Building* h = world.buildingAt(m, .6f);
            if (!h || q.y >= above(m, *h)) {
                a = q;
                continue;
            }
            if (!airy(a)) {  // squeezed between two houses: any way but into a wall, unless one is in it already
                const Building *in = world.buildingAt(m, .05f), *was = world.buildingAt(toMap(a), 0);
                if (!in || q.y >= above(m, *in) || (was && a.y < above(toMap(a), *was))) a = q;
                continue;
            }
            const float top = above(m, *h);
            const vec3 up(q.x, top, q.z), side = toWorld(beside(h->fp, m, .62f), q.y), lift(a.x, q.y, a.z);
            if (top - a.y < 2.5f && world.buildingAt(toMap(a), .55f) && airy(up)) a = up;  // on a roof: along its slope
            else if (length(side - a) < length(step) * 1.5f + .1f && airy(side)) a = side;
            else if (airy(lift)) a = lift;
        }
        return a;
    }
    static vec2 beside(const Ring& r, vec2 p, float d) {  // the closest point that lies d outside an outline
        float best = 1e9f;
        vec2 at = p, n(0, 0);
        for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++) {
            float t;
            const float q = distToSegment(p, r[j], r[i], &t);
            if (q < best) {
                best = q;
                at = mix(r[j], r[i], t);
                n = perpR(normalize(r[i] - r[j]));
            }
        }
        const vec2 o = p - at;
        if (!inside(r, p) && length(o) > 1e-3f) n = normalize(o);
        return at + n * d;
    }

    // Where the light edition ends the town goes on, for those who come back with a computer.
    float toldAt = -1e9f;
    void atTheEnd() {
        if (!LIGHT || length(toMap(cam.eye)) < EDGE - 4 || timeS - toldAt < 25) return;
        toldAt = timeS;
        say(tr("The light version ends here. On a computer the town goes on.",
               "A versão leve acaba aqui. Num computador a vila continua."),
            6);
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
            p.y += std::sin(PI * s) * (std::min(220.f, d * .16f) + flyUp);
            vec2 m = toMap(p);
            p.y = std::max(p.y, world.land(m) + 1.6f + std::sin(PI * s) * 14);
            cam.eye = p;
            cam.yaw = lerp(from.yaw, to.yaw, s);
            cam.pitch = lerp(from.pitch, to.pitch, s);
            cam.fov = lerp(from.fov, to.fov, s);
            if (t >= 1) {
                fly = false;
                cam = to;
                if (landing) setWalk(true);
            }
            if ((fw || sd || up) && !landing) fly = false;
            drift = vec3();
            return;
        }
        if (walk) {
            OnFoot::Wish k;
            k.go = {sd, fw};
            k.yaw = cam.yaw;
            k.run = fast || (touch && axes[1] > .5f && length(vec2(axes[0], axes[1])) > .97f);
            k.duck = K(GLFW_KEY_C) || axes[2] < 0;
#ifndef __EMSCRIPTEN__
            k.duck |= K(GLFW_KEY_LEFT_CONTROL);  // in a browser Ctrl and W close the page
#endif
            k.jump = std::exchange(leap, false);
            foot.step(world, k, dt, [&](vec2 p, float half) { return r.around(p, half); });
            cam.eye = foot.eyes();
            const float angle = near ? close : lens + (foot.running() && foot.speed() > 5 ? 5.f : 0.f);
            cam.fov += (angle - cam.fov) * (1 - std::exp(-dt * (near ? 16 : 9)));
        } else {
            vec2 m = toMap(cam.eye);
            float g = world.land(m), h = std::max(2.f, cam.eye.y - g),
                  v = clampv(h * .85f, 7.f, 700.f) * speed * (fast ? 3.5f : 1.f);
            vec3 d = f * fw + rt * sd + vec3(0, 1, 0) * up;
            float l = length(d);
            if (l > 1) d = d / l;
            drift = drift + (d * v - drift) * (1 - std::exp(-dt * 9));
            if (l < .01f && length(drift) < .05f) drift = vec3();
            const vec3 before = cam.eye;
            cam.eye = aloft(before, before + drift * dt);
            if (length(cam.eye - before - drift * dt) > .02f) drift = (cam.eye - before) / std::max(dt, 1e-3f);
            m = toMap(cam.eye);
            float R = length(m);
            if (R > FAR_OUT) {
                m = m * (FAR_OUT / R);
                cam.eye.x = m.x;
                cam.eye.z = -m.y;
            }
            cam.eye.y = clampv(cam.eye.y, world.land(m) + 1.2f, FAR_OUT);
        }
    }

    static std::string fmt(const char* f, ...) {
        char b[256];
        va_list a;
        va_start(a, f);
        std::vsnprintf(b, sizeof b, f, a);
        va_end(a);
        std::string s = b;
        if (lang == Lang::Portuguese)  // 1,5 and not 1.5
            for (size_t i = 1; i + 1 < s.size(); i++)
                if (s[i] == '.' && std::isdigit((unsigned char)s[i - 1]) && std::isdigit((unsigned char)s[i + 1]))
                    s[i] = ',';
        return s;
    }
    static constexpr float WIDE = 1920;  // from here on the credit of the map fits beside the bar
    void hud(float dt) {
        Ui& u = r.ui;
        const float S = ui, W = float(fbW), H = float(fbH);
        const Color ink(255, 255, 255), dim(255, 255, 255, 178), panel(16, 24, 26, 176), red(226, 74, 58);
        bool narrow = W / S < 620;
        const bool bar = page > 0 || !posing,         // the tools at the bottom
            low = H / S < 520 && !narrow,             // a phone held sideways: the card takes the whole height
            above_ = bar && W / S < WIDE && !narrow;  // the credit of the map stands under the first panel
        const float under = touch ? 54 : 88;          // the lower edge of that panel: with fingers it has only the name
        const Stories::View v{world,
                              r.text,
                              r.viewProj,
                              cam.eye,
                              W,
                              H,
                              S,
                              (low      ? 14
                               : above_ ? under + 30
                                        : under + 12) *
                                  S,
                              H - (bar ? barHigh + 12 : 52) * S,
                              H - (touch ? 262
                                   : bar ? barHigh + 98
                                         : 138) *
                                      S,
                              touch ? vec2(-1, -1) : mouse,
                              dt,
                              !fly && cam.eye.y - world.land(toMap(cam.eye)) < 9,
                              held && walk};
        std::vector<Stories::Box> used = {{0, 0, 330 * S, (under + 12) * S}, {W - 220 * S, 0, W, 80 * S}};
        if (mini && !touch) used.push_back({W - 210 * S, H - 282 * S, W, H});
        stories.panel(u, v, used);
        if (labelMode < 2) stories.markers(u, v, used);
        labels(used);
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
                            s2 = fmt(tr("level %.1f m, rise %+.1f m", "na horizontal %.1f m, desnível %+.1f m"),
                                     length(m), e.y - mA.y);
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
        if (streetT <= 0) {
            streetT = .3f;
            street = world.in(m) ? world.streetAt(m) : "";
            parish = world.in(m) ? world.parishAt(m) : "";
        }
        float g = world.land(m);
        std::string t = !street.empty() ? street
                        : world.in(m)   ? parish
                                        : tr("Outside the model", "Fora do modelo"),
                    s = fmt(tr("%.5f° N  %.5f° W", "%.5f° N  %.5f° O"), la, -lo),
                    s3 = length(m) > EDGE ? fmt(tr("%.0f m from the library", "a %.0f m da biblioteca"), length(m))
                         : walk           ? fmt(tr("%.0f m above sea level", "%.0f m acima do nível do mar"), g)
                                          : fmt(tr("%.0f m above ground, %.0f m above sea",
                                                   "%.0f m acima do solo, %.0f m de altitude"),
                                                cam.eye.y - g, cam.eye.y);
        float pw = std::max({r.text.width(t, 19 * S), touch ? 0 : r.text.width(s, 12.5f * S, 1),
                             touch ? 0 : r.text.width(s3, 12.5f * S, 1)}) +
                   28 * S;
        if (!low || !stories.reading()) {
            u.box(14 * S, 14 * S, pw, (under - 14) * S, 10 * S, panel);
            u.text(28 * S, 40 * S, 19 * S, t, ink);
            if (!touch) {
                u.text(28 * S, 59 * S, 12.5f * S, s, dim, 0, 1);
                u.text(28 * S, 76 * S, 12.5f * S, s3, dim, 0, 1);
            }
        }
        // clock
        static const char* mon[2][12] = {{"January", "February", "March", "April", "May", "June", "July", "August",
                                          "September", "October", "November", "December"},
                                         {"janeiro", "fevereiro", "março", "abril", "maio", "junho", "julho", "agosto",
                                          "setembro", "outubro", "novembro", "dezembro"}};
        float rise, set;
        riseSet(env.month, env.day, 41.65, -8.436, rise, set);
        auto clk = [&](float h) {
            int q = int(std::lround(h * 60)) % 1440;
            return fmt("%02d:%02d", q / 60, q % 60);
        };
        std::string a = clk(env.hours),
                    b = fmt(tr("%d %s", "%d de %s"), env.day, mon[lang == Lang::Portuguese][env.month - 1]),
                    c = fmt(tr("Sun %s to %s", "Sol das %s às %s"), clk(rise).c_str(), clk(set).c_str());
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
            const char* K[] = {
                tr("Front seen from the street", "Fachada vista da rua"),
                tr("Seen only from the air, front typical or plain", "Visto só do ar, fachada típica ou lisa"),
                tr("Height measured by surveyors", "Altura medida por topógrafos")};
            const Color sw[] = {Color(38, 150, 196), Color(236, 138, 44), Color(120, 226, 120)};
            const bool list = W / S < 1180;
            float w = 0, x, y = (narrow ? under + 10 : 14) * S;
            for (auto k : K)
                w = list ? std::max(w, r.text.width(k, 14 * S) + 54 * S) : w + r.text.width(k, 14 * S) + 34 * S;
            if (!list) w += 22 * S;
            x = narrow ? 14 * S : (W - w) / 2;
            if (!narrow && x < pw + 22 * S) x = 14 * S, y = (under + (above_ ? 30 : 12)) * S;
            u.box(x, y, w, (list ? 82 : 34) * S, 10 * S, panel);
            x += 18 * S;
            for (int i = 0; i < 3; i++) {
                if (i < 2) u.box(x, y + 11 * S, 12 * S, 12 * S, 3 * S, sw[i]);
                else u.ring(x + 6 * S, y + 17 * S, 5 * S, 5 * S, sw[i]);
                u.text(x + 19 * S, y + 22 * S, 14 * S, K[i], ink);
                if (list) y += 24 * S;
                else x += r.text.width(K[i], 14 * S) + 34 * S;
            }
        }
        // the tools; a page has its own
        if (!page && bar) {
            Toolbar::State t;
            t.on[Toolbar::STORIES] = stories.reading();
            t.on[Toolbar::WALK] = walk || landing;
            t.on[Toolbar::NAMES] = labelMode < 2;
            t.on[Toolbar::SOURCE] = env.source;
            t.on[Toolbar::MEASURE] = measure > 0;
            t.hours = env.hours;
            t.clock = a;
            t.limit = paceText();
            for (int k = 1; k <= NPLACES; k++)
                t.places.push_back(tr(PLACES[k % NPLACES].en, PLACES[k % NPLACES].pt));  // the overview comes last
            t.held = held;
            t.mouse = held || drag ? vec2(-1, -1) : mouse;
            tools.draw(u, r.text, t, W, H, S);
            barHigh = (H - tools.top) / S;
        } else tools.hide();
        // minimap
        if (mini && !narrow && !touch) {
            const bool above = page > 0 ? W / S < 1565 : tools.right > W - 214 * S;  // the bar would touch it
            float R = 84 * S, x = W - R - 20 * S, y = H - R - (above ? barHigh + 20 : 20) * S,
                  span = walk || cam.eye.y - g < 40 ? 260.f : clampv((cam.eye.y - g) * 2.2f, 330.f, EDGE * 1.03f);
            u.ring(x, y, R + 4 * S, R + 4 * S, Color(16, 24, 26, 210));
            vec2 centre = span > EDGE * .7f || length(m) > EDGE ? mid : m;
            if (length(m) > EDGE) span = EDGE * 1.03f;
            u.minimap(x, y, R, centre, span, cam.yaw, H);
            stories.onMap(u, centre, span, cam.yaw, x, y, R, S);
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
        if (!low || !stories.reading()) {  // the credit the map's licence asks for, wherever there is room
            const std::string credit =
                tr("Map © OpenStreetMap contributors, Overture Maps, Microsoft; land use © DGT, relief © EU Copernicus",
                   "Mapa © colaboradores do OpenStreetMap, Overture Maps, Microsoft; uso do solo © DGT, relevo © UE "
                   "Copernicus");
            const float size = 11.5f * S;
            const size_t cut = r.text.width(credit, size, 1) > W - 30 * S ? credit.find("; ") : credit.size();
            float y = !bar || W / S >= WIDE ? H - 18 * S : (under + (narrow && env.source ? 110 : 18)) * S;
            u.text(18 * S, y, size, credit.substr(0, cut), Color(255, 255, 255, 200), .3f, 1);
            if (cut < credit.size())
                u.text(18 * S, y + (bar && W / S < WIDE ? 15 : -15) * S, size, credit.substr(cut + 2),
                       Color(255, 255, 255, 200), .3f, 1);
        }
        if (held) {  // what a click or E is meant for
            u.ring(W / 2, H / 2, 3.4f * S, 3.4f * S, Color(12, 18, 20, 120));
            u.ring(W / 2, H / 2, 2.1f * S, 2.1f * S, stories.links(mouse) ? Color(120, 226, 120) : ink.withA(225));
        }
        if (bar && !touch && !help) {  // how to move, over the bar that has the keys of the tools
            const std::string k =
                walk
                    ? tr("WASD walk, Shift run, Space jump, C crouch, right button closer, E story, H all the keys",
                         "WASD andar, Shift correr, Espaço saltar, C baixar, botão direito aproximar, E história, H "
                         "todas as teclas")
                    : tr("WASD fly, Q E down and up, drag to look around, wheel closer, H all the keys",
                         "WASD voar, Q E descer e subir, arrastar para olhar em volta, roda aproximar, H todas as teclas");
            const float w = r.text.width(k, 12.5f * S, 1);
            if (w < W - 44 * S) {
                u.box((W - w) / 2 - 10 * S, H - (barHigh + 26) * S, w + 20 * S, 21 * S, 7 * S, Color(16, 24, 26, 140));
                u.text((W - w) / 2, H - (barHigh + 11) * S, 12.5f * S, k, Color(255, 255, 255, 225), 0, 1);
            }
        }
        if (help) {
            const char* L[][2] = {
                {"F", tr("Walk or fly", "Andar a pé ou voar")},
                {"W A S D", tr("Move (arrow keys too)", "Mover (também com as setas)")},
                {tr("Mouse", "Rato"),
                 tr("Look around; in the air with a button down", "Olhar em volta; no ar, com um botão premido")},
                {"Shift", tr("Run, or fly faster", "Correr, ou voar mais depressa")},
                {tr("Space, C", "Espaço, C"), tr("Jump, crouch", "Saltar, baixar")},
                {tr("Right button", "Botão direito"), tr("On foot: closer", "A pé: ver mais perto")},
                {tr("Q  E, wheel", "Q  E, roda"),
                 tr("In the air: down and up, closer or away", "No ar: descer e subir, aproximar ou afastar")},
                {"E", tr("On foot: story of what is ahead", "A pé: história do que está à frente")},
                {"+  -", tr("Speed of the mouse on foot", "Velocidade do rato a pé")},
                {"B", tr("Head moves with the steps or not", "A cabeça mexe com os passos ou não")},
                {tr("1 to 9, 0", "1 a 9, 0"),
                 tr("Go to a landmark, 0 for the overview", "Ir para um local, 0 para a vista geral")},
                {tr("I, Enter", "I, Enter"),
                 tr("Stories of the places, on to the next one", "Histórias dos locais, ir para a próxima")},
                {"T, Shift T", tr("Later or earlier", "Mais tarde ou mais cedo")},
                {"Y, Shift Y", tr("A week later or earlier", "Uma semana depois ou antes")},
                {"N", tr("Night or day", "Noite ou dia")},
                {"K", tr("Let the clock run", "Pôr o relógio a andar")},
                {"L", tr("Names: streets, shops, off", "Nomes: ruas, lojas, desligados")},
                {"R", tr("Measure a distance", "Medir uma distância")},
                {"V", tr("Show what is real", "Mostrar o que é real")},
                {"M, U", tr("Minimap, hide all panels", "Minimapa, esconder todos os painéis")},
                {"X, Shift X",
                 tr("FPS limit: 60, 90, 120, 144, 240, none", "Limite de FPS: 60, 90, 120, 144, 240, nenhum")},
                {"G", tr("Drawing speed", "Velocidade de desenho")},
                {"P", tr("Save a picture", "Guardar uma imagem")},
                {"F11", tr("Full screen", "Ecrã inteiro")},
                {"Esc", tr("Free the mouse, quit", "Libertar o rato, sair")}};
            int n = int(sizeof L / sizeof *L) - (page > 0 ? 3 : 0);
            float w = 420 * S, h = (n * 23 + 58) * S, x = (W - w) / 2, y = (H - h) / 2;
            u.box(x, y, w, h, 14 * S, Color(16, 24, 26, 236));
            const std::string v = std::string(tr("Version ", "Versão ")) + VV_VERSION;
            u.text(x + 22 * S, y + 34 * S, 18 * S, tr("Controls", "Controlos"), ink);
            u.text(x + w - 22 * S - r.text.width(v, 12 * S, 1), y + 34 * S, 12 * S, v, dim, 0, 1);
            for (int i = 0; i < n; i++) {
                u.text(x + 22 * S, y + (62 + i * 23) * S, 13 * S, L[i][0], ink);
                u.text(x + 142 * S, y + (62 + i * 23) * S, 13 * S, L[i][1], dim, 0, 1);
            }
        }
        if (stories.reading()) toast = std::min(toast, .4f);
        word(dt, bar);
    }
    void word(float dt, bool bar = true) {  // a word on what has just been done
        if (toast <= 0) return;
        toast -= dt;
        const float S = ui, W = float(fbW),
                    up = touch ? (float(fbH) < 520 * S ? 196 : 326)  // over the hints of the page, or between them
                         : bar ? barHigh + 64
                               : 92;
        float al = std::min(1.f, toast * 2), w = r.text.width(toastText, 15 * S) + 30 * S, y = float(fbH) - up * S;
        r.ui.box((W - w) / 2, y, w, 34 * S, 17 * S, Color(16, 24, 26, int(210 * al)));
        r.ui.text((W - w) / 2 + 15 * S, y + 22 * S, 15 * S, toastText, Color(255, 255, 255, int(255 * al)));
    }
    void heights() {  // the surveyed points around the camera, each with its height
        const float S = ui;
        struct Point {
            float d;
            const World::Height* q;
        };
        std::vector<Point> near;
        for (auto& q : world.measured)
            if (world.in(q.p) && !world.buildingAt(q.p, 0))  // under a house the ground cannot be seen
                if (const float d = length(toWorld(q.p, q.h) - cam.eye); d < 420) near.push_back({d, &q});
        std::sort(near.begin(), near.end(), [](const Point& a, const Point& b) { return a.d < b.d; });
        int shown = 0;
        for (auto& [d, q] : near) {
            const vec3 p = toWorld(q->p, world.floorAt(q->p) + .05f);
            const vec4 c = r.viewProj.mul(p);
            if (c.w < 1) continue;
            const float x = (c.x / c.w * .5f + .5f) * fbW, y = (.5f - c.y / c.w * .5f) * fbH;
            if (x < 0 || x > fbW || y < 0 || y > fbH || !world.sees(cam.eye, p + vec3(0, .3f, 0))) continue;
            const float R = clampv(300 / d, 1.6f, 4.5f) * S;
            r.ui.ring(x, y, R + S, R + S, Color(10, 30, 14, 190));
            r.ui.ring(x, y, R, R, Color(120, 226, 120));
            if (d < 130) r.ui.text(x + R + 4 * S, y + 4 * S, 12 * S, fmt("%.2f m", q->h), Color(214, 250, 206), .3f, 1);
            if (++shown > 160) break;
        }
    }
    void labels(std::vector<Stories::Box>& used) {
        if (env.source) heights();
        if (labelMode == 2) return;
        Ui& u = r.ui;
        const float S = ui;
        vec2 m = toMap(cam.eye);
        float g = world.land(m), h = std::max(2.f, cam.eye.y - g);
        int shown = 0;
        for (auto& l : world.labels) {
            if ((l.kind == 2 && labelMode != 1) || (l.kind == 0 && stories.named(l.p))) continue;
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
            Stories::Box b{x - w / 2 - 6 * S, y - sz - 6 * S, x + w / 2 + 6 * S, y + 7 * S};
            bool hit = b.x0 < 0 || b.x1 > float(fbW);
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

    // ---- Before the town is there.
    // Two kinds of work have to be done. Any core of the processor can build the town itself. What the graphics card
    // needs, its materials and programs, has to come from the thread that draws. A program with a window does both at
    // the same time, so the window stays alive; a web page has one thread only and does them in turn.
    StartScreen start;
    std::vector<World::Step> steps;
    std::atomic<size_t> step{0};      // of the town, that are done
    std::atomic<double> stepFrom{0};  // when the present one began
    std::atomic<bool> badMap{false};
    std::string mapError, cardError;
    bool cardFailed = false, mixed = false;
    int texCount = 0;
    double begunAt = 0, readyAt = 0;
    float drawnHours = 0;
    std::mutex spentLock;
    std::vector<std::pair<std::string, double>> spent;  // seconds that each part of the start took
    static constexpr int MIXES = TEX_LAYERS + LEAF_LAYERS;
    static constexpr float MIX = 3.8f, COMPILE = .6f, LIGHT = .6f;  // seconds of these on an ordinary computer

    void choose(int language) {
        lang = language ? Lang::Portuguese : Lang::English;
        start.choosing = false;
        start.chosen(glfwGetTime());
    }
    void took(const char* what, double began) {
        const std::lock_guard<std::mutex> hold(spentLock);
        auto at = std::find_if(spent.begin(), spent.end(), [&](auto& s) { return s.first == what; });
        if (at == spent.end()) at = spent.insert(at, {what, 0});
        at->second += glfwGetTime() - began;
    }
    void begin() {
        steps = world.steps();
        steps.insert(steps.begin(), {tr("Opening the files", "A abrir os ficheiros"), .08f,
                                     [this] { badMap = !world.load(mapError) || !r.people.load(mapError); }});
#ifdef __EMSCRIPTEN__
        // A page has little memory: what is finished goes to the card before the next part is made.
        const auto name = [this](int k) { return steps[steps.size() - size_t(k)].name; };
        steps.insert(steps.end() - 1, {name(2), .04f, [this] { r.takeTown(world); }});
        steps.insert(steps.end() - 5, {name(6), .03f, [this] {
                                           world.packSurfaces();
                                           r.takeSurfaces(world);
                                       }});
#endif
        begunAt = stepFrom = glfwGetTime();
    }
    bool buildStep() {  // a part of the town; false when nothing is left
        const size_t k = step;
        if (k >= steps.size() || badMap) return false;
        const double began = glfwGetTime();
        steps[k].run();
        took(steps[k].name, began);
        stepFrom = glfwGetTime();
        step = k + 1;
        return true;
    }
    static const char* mixing() { return tr("Mixing materials", "A misturar os materiais"); }
    static const char* compiling() { return tr("Preparing the graphics card", "A preparar a placa gráfica"); }
    static const char* lighting() { return tr("Lighting the town", "A iluminar a vila"); }
    // What will be needed round the viewer, and before that round the place that a flight goes to.
    Crew crew;
    void lookAhead() {
        world.solid.collect();
        const vec3 eye = fly ? to.eye : cam.eye;
        const vec2 at = toMap(eye);
        const float h = eye.y - world.land(at);
        while (crew.idle()) {
            Chore c = h < 60 ? world.solid.next(at, 70) : nullptr;  // whoever walks needs that first of all
            if (!c) c = r.next(world, eye);
            if (!c && h < 210) c = world.solid.next(at, Walkers::reachOf(h) + 60);
            if (!c && h < 210) c = r.nextWay(world, eye);
            if (!c) break;
            crew.give(std::move(c));
        }
        crew.work(fly ? .007 : .0035);
    }
    bool cardStep() {  // a part for the graphics card; false when nothing is left, or while its driver is busy
        if (mixed || cardFailed) return false;
        const double began = glfwGetTime();
        const char* what = compiling();
        bool some = true;
        if (r.startPrograms()) {
        } else if (texCount < MIXES) {
            what = mixing();
            r.textureStep();
            texCount++;
        } else if (const size_t waiting = r.programsLeft()) {
            cardFailed = r.finishPrograms(cardError) < 0;
            some = r.programsLeft() < waiting;
        } else {
            what = mixing();
            if (r.textureStep()) texCount++;
            else mixed = true;
        }
        took(what, began);
        return some;
    }
    bool failed() const { return badMap || cardFailed; }
    bool built() const { return step >= steps.size(); }
    const char* stage() const {
        const size_t k = step;  // read once: it may go on meanwhile
        if (k < steps.size()) return steps[k].name;
        if (mixed) return lighting();
        return texCount >= MIXES && r.programsLeft() ? compiling() : mixing();
    }
    // How much is done, in seconds of an ordinary computer. `next` receives what the present stage adds to it.
    float done(float& all, float* next = nullptr) const {
        const size_t k = step;
        float town = 0, before = 0;
        for (size_t i = 0; i < steps.size(); i++) {
            town += steps[i].seconds;
            if (i < k) before += steps[i].seconds;
        }
        const float mix = MIX * (.52f * std::min(1.f, float(texCount) / float(MIXES)) +
                                 .48f * clampv(float(texCount - MIXES) / float(CAR_TYPES + 2), 0.f, 1.f)),
                    card = COMPILE * r.programsDone();
        all = town + MIX + COMPILE + LIGHT;
        if (next)
            *next = k < steps.size()                        ? steps[k].seconds
                    : mixed                                 ? LIGHT
                    : texCount >= MIXES && r.programsLeft() ? COMPILE - card
                                                            : MIX - mix;
        return before + (mixed ? MIX : mix) + card;
    }
    static double toll(double taken, float work) {  // seconds that this computer takes for one of those
        return work < .5f ? .7 : clampv(taken / double(work), .02, 20.);
    }
    void welcome() {
        if (touch) setWalk(true);  // fingers begin on foot, in front of the library
        say(touch
                ? tr("Tap a number to read the story of that place", "Toque num número para ler a história desse local")
                : tr("Press F to walk. Click a number to read the story of that place.",
                     "Prima F para andar a pé. Clique num número para ler a história desse local."),
            9);
    }
    int handed = 0;
    bool hand() {  // the finished town to the graphics card, a part a call; false after the last one
        static const char* const PART[] = {
            "town", "trees, cars and walkers", "people", "names", "ground", "light around", "far country"};
        note(PART[handed]);
        return r.uploadPart(world, handed++);
    }
    void show() {
        const double began = glfwGetTime();
        if (!handed) r.upload(world);
        // where little memory is, close-up detail is only made while one goes about
        const size_t bytes = LIGHT ? 0 : r.prepare(world, placeCam(1).eye);
        crew.open();
        if (bytes) logf("%.1f MB of close-up detail made ready\n", double(bytes) / 1e6);
        took(lighting(), began);
        stories.load();
        start.close();
        ready = true;
        readyAt = glfwGetTime();
        cam = placeCam(1);
        logf(
            "%d buildings, %d with the front as seen from the street, %d seen only from the air, %.1f km of streets, %d trees, %zu triangles before close-up detail\n",
            world.stats.seen + world.stats.aerial, world.stats.seen, world.stats.aerial, world.stats.roadKm,
            world.stats.trees, world.stats.tris);
    }
#ifdef __EMSCRIPTEN__
    // The page draws the start screen (web/index.html). While a step runs, the page cannot do anything else, so it
    // hears one picture ahead what comes, how far that will move the bar and how long it may take.
    const char* told = nullptr;
    void tell() {
        float all, next;
        const float d = done(all, &next);
        told = stage();
        pageStage(told, d / all, (d + next) / all, next * toll(glfwGetTime() - begunAt, d));
    }
    // The page is built in short steps. The next one follows at once and does not wait for the screen, except after a
    // new line of text, which should be seen; and when only the graphics card is still at work.
    enum class Next { Now, Seen, Later } next = Next::Seen;
    void load() {
        next = Next::Seen;
        if (steps.empty()) begin();
        if (failed()) return;
        if (told != stage()) return tell();
        const double began = glfwGetTime();
        if (built() && mixed) {
            if (handed < 7 && hand()) return;
            show();
            r.warm = 0;
            return welcome();
        }
        next = Next::Later;
        while (r.startPrograms() || buildStep() || cardStep()) {
            next = Next::Now;
            if (told != stage() || glfwGetTime() - began > .03) break;
        }
        if (told == stage() && !mixed && built()) tell();  // many small steps: a better guess from time to time
    }
#else
    std::thread builder;
    bool lightingShown = false;
    void drawStart() {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, fbW, fbH);
        glClearColor(.075f, .1f, .105f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        const float W = float(fbW), H = float(fbH);
        if (start.choosing) start.choice(r.ui, W, H, ui, glfwGetTime());
        else if (failed()) {
            const std::string& e = badMap ? mapError : cardError;
            r.ui.text((W - r.text.width(e, 15 * ui)) / 2, H / 2, 15 * ui, e, Color(255, 180, 170));
        } else {
            if (steps.empty()) {
                begin();
                builder = std::thread([this] {
                    while (buildStep()) {}
                });
            }
            const double now = glfwGetTime(), since = stepFrom;
            const size_t k = step;
            float all, town = 0, d = done(all);
            for (size_t i = 0; i < k; i++) town += steps[i].seconds;
            if (k < steps.size())  // the step at work counts by the time it usually takes
                d += steps[k].seconds *
                     float(clampv((now - since) / (steps[k].seconds * toll(since - begunAt, town)), 0., .95));
            const float share = clampv(d / all, .001f, 1.f);
            start.loading(r.ui, W, H, ui, stage(), share, float(now - begunAt) * (1 - share) / share, now);
            lightingShown = built() && mixed;
        }
        r.flushUi(fbW, fbH);
    }
    void load() {  // after a picture has been shown
        if (steps.empty() || failed()) return;
        const double began = glfwGetTime();
        while (glfwGetTime() - began < .03 && cardStep()) {}
        if (!lightingShown) return;  // this one takes a moment, so it is announced first
        builder.join();
        show();
        welcome();
        pace.limit = asked;
        follow();
    }
    bool loadAll() {  // without a window to look at
        begin();
        while (r.startPrograms()) {}
        while (buildStep()) {}
        while (!mixed && !failed())
            if (!cardStep()) std::this_thread::sleep_for(std::chrono::milliseconds(3));
        if (failed()) return false;
        show();
        return true;
    }
#endif
    // The time between two pictures. The clock wobbles a little where the screen does not, and houses that pass by
    // would shake with it.
    double last = 0, shownAt = 0, beat = 1 / 60.;
    float passed() {
#ifdef __EMSCRIPTEN__
        const double now = pageTime();  // when the browser began this picture
#else
        const double now = glfwGetTime();
#endif
        const double real = now - last;
        last = now;
        if (real > .1 || real < 0 || std::fabs(now - shownAt) > .15) {
            shownAt = now;
            return float(clampv(real, 0., .1));
        }
        beat += (real - beat) * .06;
        double usual = beat;
        if (const double one = pace.between(); one > 0) usual = one * std::max(1., std::round(real / one));
        const double step = std::max(0., usual + (now - shownAt - usual) * .15);
        shownAt += step;
        return float(step);
    }
    void frame() {
        const float dt = passed();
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
#ifdef __EMSCRIPTEN__
            load();
#else
            drawStart();
#endif
            return;
        }
        timeS += dt;
        lookAhead();
        counted++;
        if (const double since = glfwGetTime() - countFrom; since > .5) {
            fps = counted / since;
            countFrom += since;
            counted = 0;
        }
        if (clockRun) {
            env.hours += dt / 4;
            if (env.hours >= 24) env.hours -= 24;
        }
        if (held && stories.reading()) {  // a card has things to click on
            regain = true;
            hold(false);
        } else if (regain && !stories.reading()) {
            regain = false;
            if (walk || landing) hold(true);
        }
        if (held) mouse = vec2(float(fbW), float(fbH)) / 2;
        move(dt);
        atTheEnd();
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        const float jump = std::fabs(env.hours - drawnHours);
        if (std::min(jump, 24 - jump) > .9f) r.restart();  // nothing of the old light may linger in the new picture
        drawnHours = env.hours;
        env.onFoot = walk;
        const double begun = glfwGetTime();
        r.perPart = stats;
        r.watch(true);
        r.draw(world, lensed(), env, fbW, fbH, timeS, dt, false);
        if (uiOn) hud(dt);
        else tools.hide(), word(dt);
#ifdef __EMSCRIPTEN__
        if (stories.news()) pageSay(stories.spoken().c_str());  // for those who have the screen read to them
#endif
        if (stats) {
            std::string now = fmt(tr("%.0f FPS now, %d x %d, %.1f million triangles, quality %d",
                                     "%.0f FPS agora, %d x %d, %.1f milhões de triângulos, qualidade %d"),
                                  fps, int(std::lround(float(fbW) * r.sharp)), int(std::lround(float(fbH) * r.sharp)),
                                  double(r.trisDrawn) * 1e-6, r.q.level);
            now += fmt(tr(", processor %.1f ms", ", processador %.1f ms"), workMs);
            if (r.cardMs > 0) now += fmt(tr(", graphics card %.1f ms", ", placa gráfica %.1f ms"), double(r.cardMs));
            r.ui.text((float(fbW) - r.text.width(now, 13 * ui)) / 2, 26 * ui, 13 * ui, now, Color(255, 255, 255), .35f);
            const std::string head = tr("Start:", "Arranque:");
            std::string l = head;
            const float room = float(fbW) - 640 * ui;  // between the panels in the corners
            double sum = 0;
            for (auto& [n, s] : spent) {
                sum += s;
                if (s >= .4) l += fmt(" %s %.1f s,", n.c_str(), s);
            }
            const std::string end =
                fmt(tr(" in all %.1f s of work, ready after %.1f s", " ao todo %.1f s de trabalho, pronto em %.1f s"),
                    sum, readyAt - begunAt);
            l = (r.text.width(l + end, 11 * ui) > room ? head : l) + end;
            r.ui.text((float(fbW) - r.text.width(l, 11 * ui)) / 2, 44 * ui, 11 * ui, l, Color(255, 255, 255), .35f);
            if (r.cardMs > 0) {
                const char* const PART[Renderer::PARTS] = {
                    tr("Shadows", "Sombras"),  tr("mirror", "espelho"),
                    tr("houses", "casas"),     tr("trees, cars, people", "árvores, carros, pessoas"),
                    tr("grass", "relva"),      tr("ground", "chão"),
                    tr("sky", "céu"),          tr("air", "ar"),
                    tr("finish", "acabamento")};
                std::string s;
                for (int k = 0; k < Renderer::PARTS; k++)
                    s += (k ? ", " : "") + fmt("%s %.1f", PART[k], double(r.partMs[k]));
                s += " ms";
                r.ui.text((float(fbW) - r.text.width(s, 11 * ui)) / 2, 60 * ui, 11 * ui, s, Color(255, 255, 255), .35f);
            }
        }
#ifndef __EMSCRIPTEN__
        if (const double since = glfwGetTime() - readyAt; since < .7)  // the start screen fades away
            r.ui.box(0, 0, float(fbW), float(fbH), 0, Color(19, 26, 27, int(255 * (1 - since / .7))));
#endif
        r.flushUi(fbW, fbH);
        r.watch(false);
        workMs = lerp(workMs, (glfwGetTime() - begun) * 1000, .05);
    }
    double workMs = 0;  // of this program in a frame, without the graphics card
    double fps = 0, countFrom = 0;
    int counted = 0;  // pictures since then
    // Draws fewer pixels when the graphics card cannot keep up, and more again when it can. Where the card tells how
    // long a picture takes, that decides: a window in the background is slow as well, but not for that reason.
    double paceFrom = 0, paceLast = 0;
    int paceFrames = 0, slow = 0, quick = 0;
    float most = 1, share = 1, base = 1;  // the most that worked, what is drawn now; `base` is what the page allows
    double rate = 60;                     // pictures a second that the screen can show
    void keepPace(double now) {
        const bool gap = now - paceLast > .4;  // the window was hidden: this stretch does not count
        paceLast = now;
        if (now - readyAt < 4 || gap) {
            paceFrom = now;
            paceFrames = 0;
            r.sharp = base * share;
            return;
        }
        paceFrames++;
        if (now - paceFrom < 2.5) return;
        const double v = paceFrames / (now - paceFrom);
        paceFrom = now;
        paceFrames = 0;
        const bool modest = r.q.level < 1;
        // Who asks for more pictures than usual gets them, if need be somewhat softer ones.
        const int asked = page > 0 && pace.screen() ? std::min(pace.limit, pace.screen()) : pace.limit;
        const float more = std::max(1.f, float(asked) / float(Pace::USUAL));
        if (r.cardMs > 0) {
            const float room = modest ? 24.f : 14.6f, need = r.cardMs;  // milliseconds for a picture
            const double few = modest ? 34 : 52;
            if (need > room * 1.18f && v < few)
                share = std::max(.45f, share * clampv(std::sqrt(room / need), .72f, .94f));
            else if (more > 1 && need * more > room * 1.18f && v < few * double(more))
                share = std::min(share, std::max(.7f, share * clampv(std::sqrt(room / more / need), .72f, .94f)));
            else if (need * more < room * .72f)
                share = std::min(1.f, share * std::min(1.25f, std::sqrt(room / more * .9f / need)));
        } else {
            rate = std::max(rate, v);
            slow = v < std::min(modest ? 24. : 36., rate * .7) ? slow + 1 : 0;
            quick = v > std::min(modest ? 40. : 54., rate * .9) && share < most ? quick + 1 : 0;
            if (slow > 1 && share > .5f) {
                if (share < 1) most = share * .82f;
                share = std::max(.45f, share * .82f);
                slow = 0;
            } else if (quick > 3) {
                share = std::min(most, share / .82f);
                quick = 0;
            }
        }
        r.sharp = base * share;
    }
#ifndef __EMSCRIPTEN__
    int winX = 80, winY = 80, winW = 1440, winH = 860;  // the window before it filled the screen
    void fullScreen() {
        if (glfwGetWindowMonitor(win)) {
            glfwSetWindowMonitor(win, nullptr, winX, winY, winW, winH, 0);
            return follow();
        }
        glfwGetWindowPos(win, &winX, &winY);
        glfwGetWindowSize(win, &winW, &winH);
        GLFWmonitor* on = screenHere();
        if (const GLFWvidmode* m = on ? glfwGetVideoMode(on) : nullptr)
            glfwSetWindowMonitor(win, on, 0, 0, m->width, m->height, m->refreshRate);
        follow();
    }
    GLFWmonitor* screenHere() const {  // the one that holds the middle of the window
        if (GLFWmonitor* whole = glfwGetWindowMonitor(win)) return whole;
        int n = 0;
        GLFWmonitor** all = glfwGetMonitors(&n);
        if (n < 2) return glfwGetPrimaryMonitor();
        int left, top, w, h;
        glfwGetWindowPos(win, &left, &top);
        glfwGetWindowSize(win, &w, &h);
        for (int k = 0; k < n; k++) {
            int x, y;
            glfwGetMonitorPos(all[k], &x, &y);
            const GLFWvidmode* m = glfwGetVideoMode(all[k]);
            const int cx = left + w / 2, cy = top + h / 2;
            if (m && cx >= x && cx < x + m->width && cy >= y && cy < y + m->height) return all[k];
        }
        return glfwGetPrimaryMonitor();
    }
    // Keeps the pace on the screen that the window is on.
    int asked = Pace::USUAL;  // the limit for the town; the start screen never needs more than the usual one
    int screenRate = 0;
    int rateHere() const {
        GLFWmonitor* on = screenHere();
        const GLFWvidmode* m = on ? glfwGetVideoMode(on) : nullptr;
        return m ? m->refreshRate : 0;
    }
    void follow() {
        screenRate = rateHere();
        glfwSwapInterval(pace.interval(screenRate));
    }
    void moved() {
        if (rateHere() != screenRate) follow();
    }
    // A picture that is drawn without a window.
    struct Canvas {
        int W, H;
        GLuint fb[2], rb[2], tx;
        std::vector<uint8_t> px;
        Canvas(int w, int h) : W(w), H(h), px(size_t(w) * size_t(h) * 3) {
            glGenFramebuffers(2, fb);
            glGenRenderbuffers(2, rb);
            glGenTextures(1, &tx);
            glBindFramebuffer(GL_FRAMEBUFFER, fb[1]);
            glBindTexture(GL_TEXTURE_2D, tx);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, W, H, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tx, 0);
            glBindFramebuffer(GL_FRAMEBUFFER, fb[0]);
            glBindRenderbuffer(GL_RENDERBUFFER, rb[0]);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, W, H);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[0]);
            glBindRenderbuffer(GL_RENDERBUFFER, rb[1]);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, W, H);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb[1]);
        }
        ~Canvas() {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glDeleteFramebuffers(2, fb);
            glDeleteRenderbuffers(2, rb);
            glDeleteTextures(1, &tx);
        }
        void begin() const { glBindFramebuffer(GL_FRAMEBUFFER, fb[0]); }
        const std::vector<uint8_t>& read() {  // the lowest row first
            glBindFramebuffer(GL_READ_FRAMEBUFFER, fb[0]);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb[1]);
            glBlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glBindFramebuffer(GL_FRAMEBUFFER, fb[1]);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, W, H, GL_RGB, GL_UNSIGNED_BYTE, px.data());
            return px;
        }
    };
    // Renders one picture of any size, averaged over several frames.
    bool save(const std::string& file, int W, int H, bool withUi) {
        Canvas canvas(W, H);
        const int ow = std::exchange(fbW, W), oh = std::exchange(fbH, H);
        const float ou = std::exchange(ui, std::max(1.f, float(H) / 900.f));
        canvas.begin();
        r.restart();
        for (int k = 0; k < (live > 0 ? 1 : samples); k++) r.draw(world, cam, env, W, H, timeS, .016f, true);
        for (int k = 0; k < int(live * 60); k++) r.draw(world, cam, env, W, H, timeS += 1 / 60.f, 1 / 60.f, false);
        posing = true;
        if (withUi) hud(0);
        posing = false;
        r.flushUi(W, H);
        fbW = ow;
        fbH = oh;
        ui = ou;
        stbi_flip_vertically_on_write(1);
        return stbi_write_png(file.c_str(), W, H, 3, canvas.read().data(), W * 3) != 0;
    }
    // Films a walk: every picture in turn as raw RGB, the upper row first, into a file or a pipe. With `every` above 1
    // only some of the pictures are drawn, to look at the walk before it is filmed.
    bool film(const Route& way, const std::string& file, int W, int H, int rate, int every) {
        std::FILE* out = std::fopen(file.c_str(), "wb");
        if (!out) return false;
        Canvas canvas(W, H);
        const auto ground = [&](vec2 p) { return world.footAt(p); };
        const float dt = way.step / float(rate);
        env.onFoot = true;
        r.patient = true;
        r.q.post.shutter = way.shutter;
        world.solid.prepare(way.at(0, ground).p, 60);
        float feet = ground(way.at(0, ground).p), swing = 0, phase = 0;
        vec2 aside;
        const int before = 4 * rate, count = int(std::lround(way.seconds() * float(rate)));
        const double began = glfwGetTime();
        bool ok = true, wasMet = false, wasHit = false;
        for (int k = -before; k < count && ok; k++) {  // the town has been going on for a while when the film begins
            const Route::Moment m = way.at(std::max(0.f, float(k) / float(rate)), ground);
            world.solid.prepare(m.p, 40);
            const vec2 room = r.around(m.p, .8f) - m.p;  // somebody stands there: past him
            aside = aside + (room - aside) * (1 - std::exp(-5 * dt));
            const vec2 p = m.p + aside;
            const bool met = length(room) > .01f, hit = !world.solid.room(p, OnFoot::R);
            if (k >= 0 && (k % rate == 0 || (met && !wasMet) || (hit && !wasHit))) {
                std::string more = hit ? "  THROUGH SOMETHING" : "";
                if (met) more += fmt("  somebody in the way, %.1f %.1f makes room", double(room.x), double(room.y));
                logf("%5.2f s  %.1f %.1f  %.1f m/s  heading %.0f%s\n", double(k) / rate, double(p.x), double(p.y),
                     double(m.speed), double(m.yaw * 180 / PI), more.c_str());
            }
            wasMet = met, wasHit = hit;
            feet += (ground(p) - feet) * (1 - std::exp(-12 * dt));
            const float speed = k < 0 ? 0 : m.speed;
            swing += (std::min(speed / OnFoot::WALK, 1.5f) - swing) * (1 - std::exp(-6 * dt));
            phase = std::fmod(phase + speed * dt * 2 * PI / (1.7f + .33f * speed), 2 * PI);
            const vec2 right(std::cos(m.yaw), -std::sin(m.yaw));
            cam.eye = toWorld(p + right * (std::sin(phase) * .009f * swing),
                              feet + OnFoot::EYES - std::cos(phase * 2) * .013f * swing);
            cam.yaw = m.yaw;
            cam.pitch = m.pitch;
            cam.fov = m.fov;
            timeS += dt;
            const float now = float(k) / float(rate);  // a few pictures before the first one, for the blending
            if (now >= way.part.y || now < way.part.x - (every > 1 ? 0.f : .3f) ||
                (every > 1 ? k < 0 || k % every : k < -12)) {
                r.pass(world, cam, env, timeS, dt);
                continue;
            }
            canvas.begin();
            if (every > 1) r.restart();
            r.draw(world, cam, env, W, H, timeS, dt, false);
            if (k < 0 || now < way.part.x) continue;
            const std::vector<uint8_t>& px = canvas.read();
            for (int y = H - 1; y >= 0 && ok; y--)
                ok = std::fwrite(px.data() + size_t(y) * size_t(W) * 3, 3, size_t(W), out) == size_t(W);
            if (k % 10 == 0) logf("picture %d of %d, %.0f s\n", k + 1, count, glfwGetTime() - began);
        }
        std::fclose(out);
        return ok;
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
        "Scale check over %d map points up to %.0f m from the library\n  largest error against the WGS84 geodesic: %.1f cm (%.4f %%)\n",
        n, MODEL_RADIUS, worst * 100, worstPct);
    struct P {
        const char* n;
        double la, lo;
    };
    P p[] = {{"Library", 41.64925280, -8.43605065},
             {"Town hall", 41.6485621, -8.4363736},
             {"New church", 41.6478752, -8.4360151},
             {"Fire station", 41.6517650, -8.4385957},
             {"Secondary school", 41.6462367, -8.4340699}};
    for (int i = 1; i < 5; i++) {
        vec2 a = w.proj.toMap(p[0].la, p[0].lo), b = w.proj.toMap(p[i].la, p[i].lo);
        logf("  Library to %-24s model %8.2f m   geodesic %8.2f m\n", p[i].n, double(length(b - a)),
             geodesicMetres(p[0].la, p[0].lo, p[i].la, p[i].lo));
    }
    // the finished ground against the heights that surveyors measured
    const auto steps = w.steps();
    steps[0].run();
    steps[1].run();
    std::vector<double> off;
    double sum = 0, squares = 0;
    for (auto& q : w.measured)
        if (q.fine && w.in(q.p)) {
            const double d = double(w.ter.at(q.p) - q.h);
            sum += d, squares += d * d;
            off.push_back(std::fabs(d));
        }
    double rms = 0;
    if (!off.empty()) {
        std::sort(off.begin(), off.end());
        rms = std::sqrt(squares / double(off.size()));
        logf(
            "Height check over %zu points of the 1:1000 survey\n  mean difference %+.2f m, root mean square %.2f m, half within %.2f m, nine in ten within %.2f m, largest %.2f m\n",
            off.size(), sum / double(off.size()), rms, off[off.size() / 2], off[off.size() * 9 / 10], off.back());
    }
    // nobody gets into a house, neither on foot nor from the air, and neither do the people of the town
    for (size_t k = 2; k < steps.size(); k++) steps[k].run();
    w.solid.prepare({0, 0}, 2 * EDGE);
    Rng g(7);
    const vec2 lo(-EDGE, -EDGE), hi(EDGE, EDGE);
    auto within = [&](vec2 p, float z) {
        const Building* b = w.buildingAt(p, 0);
        return b && b->kind != BK::Ruin && z < std::max(w.solid.roof(p), b->base + 2);
    };
    double km[3] = {0, 0, 0};
    int inside_ = 0, walls = 0;
    for (int t = 0; t < 6000; t++) {
        const bool air = t % 3 == 2;
        vec2 p(g.range(lo.x, hi.x), g.range(lo.y, hi.y));
        if (!w.in(p, 4) || w.buildingAt(p, 1)) continue;
        if (!air) p = w.solid.nearest(p, App::ROOM, 4);
        if (!air && !w.solid.room(p, App::ROOM - .03f)) continue;
        float a = g.range(0, 2 * PI);
        vec3 eye = toWorld(p, w.footAt(p) + (air ? g.range(1, 14) : OnFoot::EYES));
        if (air && within(p, eye.y)) continue;
        OnFoot body;
        OnFoot::Wish wish;
        if (!air) body.stand(w, p);
        vec2 since = p;
        for (int k = 0; k < (air ? 400 : 1200); k++) {
            if (k % 40 == 0) a += g.range(-1.2f, 1.2f);
            const vec2 q = toMap(eye);
            if (air) eye = app.aloft(eye, eye + vec3(std::cos(a) * .5f, g.range(-.12f, .12f), -std::sin(a) * .5f));
            else {  // runs, walks and jumps about
                if (k % 90 == 0) {
                    wish.go = {g.range(-1, 1), g.range(-.3f, 1)};
                    wish.run = g.chance(.5f);
                    since = body.p;
                }
                wish.yaw = a;
                wish.jump = g.chance(.02f);
                body.step(w, wish, 1 / 60.f, nullptr);
                eye = toWorld(body.p, body.feet + OnFoot::EYES);
                if (k % 90 == 89 && length(body.p - since) < .3f) {  // is there a way out at all?
                    float far = 0;
                    for (int s = 0; s < 8; s++) {
                        OnFoot other = body;
                        OnFoot::Wish away;
                        away.go = {0, 1};
                        away.yaw = float(s) * PI / 4;
                        for (int z = 0; z < 90; z++) {
                            away.jump = z == 20;
                            other.step(w, away, 1 / 60.f, nullptr);
                            far = std::max(far, length(other.p - body.p));
                        }
                    }
                    if (far < .6f) {
                        if (walls++ < 5) logf("  stuck at %.1f east, %.1f north\n", double(body.p.x), double(body.p.y));
                        break;
                    }
                }
            }
            if (!w.in(toMap(eye), air ? 2.f : -1.f)) break;
            km[air] += double(length(toMap(eye) - q)) / 1000;
            if (within(toMap(eye), eye.y)) {
                if (inside_++ < 5)
                    logf("  inside a building at %.1f east, %.1f north, %.1f m up%s\n", double(eye.x), double(-eye.z),
                         double(eye.y - w.floorAt(toMap(eye))), air ? ", flying" : "");
                break;
            }
        }
    }
    // along the fronts of the houses, pressed against them at an angle: the eyes must not shake
    std::vector<float> shakes;
    for (auto& b : w.buildings) {
        if (b.kind == BK::Canopy || b.kind == BK::Ruin) continue;
        for (size_t i = 0; i < b.fp.size(); i++) {
            const vec2 p = b.fp[i], q = b.fp[(i + 1) % b.fp.size()], d = normalize(q - p), out = perpR(d);
            const float L = length(q - p);
            const vec2 at = p + d * 1.2f + out * .6f;
            if (L < 8 || !w.in(at, 4) || !w.solid.room(at, App::ROOM)) continue;
            OnFoot body;
            body.sway = false;
            body.stand(w, at);
            OnFoot::Wish wish;
            wish.go = {0, 1};
            const vec2 go = d * std::cos(.44f) - out * std::sin(.44f);
            wish.yaw = std::atan2(go.x, go.y);
            float least = 1e9f, most = -1e9f;
            for (int k = 0; k < 400 && dot(body.p - p, d) < L - 1; k++) {
                body.step(w, wish, 1 / 60.f, nullptr);
                if (k < 30) continue;
                const float o = dot(toMap(body.eyes()) - p, out);
                least = std::min(least, o);
                most = std::max(most, o);
            }
            if (most > least) shakes.push_back(most - least);
        }
    }
    std::sort(shakes.begin(), shakes.end());
    const float shake = shakes.empty() ? 1 : shakes[shakes.size() * 9 / 10];
    logf(
        "Gliding check\n  along %zu fronts of houses: nine in ten times the eyes stay within %.0f mm of a straight line\n",
        shakes.size(), double(shake) * 1000);
    if (!app.r.people.load(e)) {
        logf("%s\n", e.c_str());
        return 1;
    }
    Traffic cars;
    Walkers people;
    cars.build(w);
    people.build(w, app.r.people);
    std::map<float, vec2> last;
    for (vec2 at : {vec2(0, -30), vec2(40, 230), vec2(-60, -170)}) {
        Walkers::Scene s{toWorld(at, w.floorAt(at) + 1.7f), 1.7f, 11, 0, .05f, 6, 1, nullptr, false};
        for (int k = 0; k < 900; k++, s.time += s.dt) {
            cars.step(w, s.eye, s.height, s.hours, s.dt, false, people.crossing);
            people.step(w, s, cars.bodies);
            for (auto& f : people.shown)
                for (auto& o : f) {
                    const vec2 p = toMap(o.p);
                    auto i = last.find(o.seed);
                    if (i != last.end() && length(i->second - p) < 1) km[2] += double(length(i->second - p)) / 1000;
                    last[o.seed] = p;
                    if (within(p, o.p.y + 1) && inside_++ < 5)
                        logf("  somebody walks into a building at %.1f east, %.1f north\n", double(p.x), double(p.y));
                }
        }
    }
    logf(
        "Collision check\n  %.1f km on foot, %.1f km in the air and %.1f km walked by the people of the town: %d times inside a building, %d times stuck in something\n",
        km[0], km[1], km[2], inside_, walls);
    int parked = 0, close = 0;  // cars that stand in one another or in a house
    float wheel = 0;            // how far a wheel is from the ground it should stand on
    std::vector<Berth> berths;
    for (int t = 0; t < CAR_TYPES; t++)
        for (auto& c : w.chunks)
            for (uint32_t i = c.inst[size_t(I_CARS + t)].first, k = 0; k < c.inst[size_t(I_CARS + t)].count; k++) {
                const Inst& o = w.inst[i + k];
                const Berth s = berthOf(CarType(t), toMap(o.p), o.yaw);
                bool clear = true;
                for (auto& q : berths) clear &= !s.meets(q, 0);
                for (auto& b : w.buildings)
                    clear &=
                        b.kind == BK::Canopy || b.kind == BK::Frame || length(b.c - s.c) > b.rad + 9 || !s.stands(b.fp);
                berths.push_back(s);
                parked++, close += !clear;
                const CarFacts& f = carFacts(CarType(t));
                const vec2 v = perpL(s.u);
                const float up = std::sqrt(std::max(.1f, 1 - o.a * o.a - o.b * o.b));
                for (float x : {f.front, f.rear})
                    for (float y : {.12f - s.w, s.w - .12f}) {
                        const vec2 d = s.u * x + v * y;
                        wheel = std::max(wheel, std::fabs(w.paveAt(s.c + d) - o.p.y + (o.a * d.x - o.b * d.y) / up));
                    }
            }
    logf(
        "Parked cars\n  %d, of which %d stand in another one or in a house; every wheel is within %.0f cm of the ground\n",
        parked, close, wheel * 100);
    Traffic roads;
    roads.build(w);
    int seen = 0, touch = 0;
    for (vec2 eye : {vec2(0, 0), vec2(-150, 330), vec2(-150, -230)}) {
        Traffic t = roads;
        for (int k = 0; k < 1800; k++) {  // a minute each
            t.step(w, toWorld(eye, 90), 5, 11, .0334f, k == 0, {});
            if (k % 15) continue;
            std::vector<Berth> now;
            for (auto& o : t.bodies) now.push_back({o.p, o.d, o.half, o.wide});
            for (auto& o : now) {
                bool in = false;
                for (auto& q : now) in |= &q != &o && length(q.c - o.c) < q.l + o.l + 3 && o.meets(q, -.03f);
                for (auto& q : berths) in |= length(q.c - o.c) < q.l + o.l + 3 && o.meets(q, -.03f);
                seen++, touch += in;
            }
        }
    }
    const float often = 100.f * float(touch) / float(std::max(seen, 1));
    logf("Driving cars\n  looked at %d times: %.2f %% of them touch another car\n", seen, often);
    return worst < .25 && rms < .75 && !inside_ && walls < 5 && shake < .02f && !close && wheel < .1f && often < .3f
               ? 0
               : 2;
}

static void onKey(GLFWwindow*, int k, int, int a, int m) {
    if (a == GLFW_PRESS || (a == GLFW_REPEAT && (k == GLFW_KEY_T || k == GLFW_KEY_Y))) app.key(k, m);
}
static void onButton(GLFWwindow* w, int b, int a, int) {
    if (b > 1) return;
    double x, y;
    glfwGetCursorPos(w, &x, &y);
    if (app.start.choosing) {
        const int on = app.start.under(app.mouse);
        if (a == GLFW_RELEASE && on >= 0) app.choose(on);
        return;
    }
    if (app.touch) return;  // the page tells where a finger tapped
    if (app.held) {
        if (b == GLFW_MOUSE_BUTTON_RIGHT) app.near = a == GLFW_PRESS;
        else if (a == GLFW_PRESS) app.click(app.mouse);
        return;
    }
    if (a == GLFW_PRESS) {
        app.drag = true;
        app.onCard = app.uiOn && (app.stories.covers(app.mouse) || app.tools.covers(app.mouse));
        app.sliding =
            b == GLFW_MOUSE_BUTTON_LEFT && app.uiOn && !app.stories.covers(app.mouse) && app.tools.grab(app.mouse);
        if (app.sliding) app.env.hours = app.tools.hourAt(app.mouse);
        app.mx = x;
        app.my = y;
        app.still = 0;
    } else {
        if (app.drag && app.still < 5) {
            int ww, wh;
            windowSize(w, ww, wh);
            const vec2 at(float(x * app.fbW / std::max(1, ww)), float(y * app.fbH / std::max(1, wh)));
            // on foot a click into the town takes the mouse again
            if (app.walk && b == GLFW_MOUSE_BUTTON_LEFT && !app.measure && !app.stories.reading() &&
                !(app.uiOn && (app.stories.covers(at) || app.tools.covers(at))))
                app.hold(true);
            else app.click(at);
        }
        app.drag = app.sliding = false;
    }
}
static void onMove(GLFWwindow* w, double x, double y) {
    if (app.held) {
#ifndef __EMSCRIPTEN__
        app.turn(float(x - app.mx), float(y - app.my), glfwRawMouseMotionSupported());
        app.mx = x;
        app.my = y;
#endif
        return;  // in a browser the page tells how far the mouse moved
    }
    int ww, wh;
    windowSize(w, ww, wh);
    app.mouse = {float(x * app.fbW / std::max(1, ww)), float(y * app.fbH / std::max(1, wh))};
    static bool pointing = false;
#ifdef __EMSCRIPTEN__
    const bool on = !app.drag && app.uiOn && app.stories.links(app.mouse);
    if (pointing != on) pageCursor(pointing = on);
#else
    static GLFWcursor* const hand = glfwCreateStandardCursor(GLFW_HAND_CURSOR);
    const int language = app.start.choosing ? app.start.under(app.mouse) : -1;
    if (language >= 0) app.start.marked = language;
    const bool on =
        language >= 0 || (!app.drag && app.uiOn && (app.stories.links(app.mouse) || app.tools.links(app.mouse)));
    if (pointing != on) glfwSetCursor(w, (pointing = on) ? hand : nullptr);
#endif
    if (app.sliding) app.env.hours = app.tools.hourAt(app.mouse);
    if (app.drag && app.ready && !app.onCard) {
        app.look(float(x - app.mx), float(y - app.my));
        app.still += float(std::fabs(x - app.mx) + std::fabs(y - app.my));
    }
    app.mx = x;
    app.my = y;
}
static void onWheel(GLFWwindow*, double, double y) {
    if (!app.ready || (app.uiOn && app.stories.wheel(app.mouse, y))) return;
    if (app.walk) {
        if (app.near) app.close = clampv(app.close - float(y) * 2.5f, 9.f, 45.f);
        else if (!app.held) app.lens = clampv(app.lens - float(y) * 3, 22.f, 80.f);
        return;
    }
    app.fly = false;
    vec2 m = toMap(app.cam.eye);
    float g = app.world.land(m);
    float s = clampv((app.cam.eye.y - g) * .14f, 1.5f, 160.f) * float(clampv(y, -3., 3.));
    vec3 e = app.cam.eye + app.cam.dir() * s;
    vec2 q = toMap(e);
    if (length(q) < FAR_OUT && e.y > app.world.land(q) + 1.5f && e.y < FAR_OUT) app.cam.eye = app.aloft(app.cam.eye, e);
}

static void onChar(GLFWwindow*, unsigned c) {
    if (app.ready && (c == '+' || c == '-')) app.faster(c == '+' ? 1.15f : 1 / 1.15f);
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
EMSCRIPTEN_KEEPALIVE void vv_held(int on) {
    if (app.held != bool(on)) app.gotMouse(on);
}
EMSCRIPTEN_KEEPALIVE void vv_turn(float x, float y, int raw) {
    if (app.ready && app.held) app.turn(x, y, raw);
}
EMSCRIPTEN_KEEPALIVE void vv_jump() { app.leap = app.walk; }
EMSCRIPTEN_KEEPALIVE void vv_settings(float mouse, int still, int fps) {
    app.mouseSpeed = clampv(mouse, .15f, 8.f);
    app.foot.sway = !still;
    app.pace.limit = clampv(fps, 0, Pace::MOST);
}
EMSCRIPTEN_KEEPALIVE void vv_fps(int limit) {
    if (app.ready) app.limitTo(limit);
}
EMSCRIPTEN_KEEPALIVE int vv_limit() { return app.pace.limit; }
EMSCRIPTEN_KEEPALIVE int vv_choice(int k) {  // the limits one can choose from, 0 for none; -1 after the last one
    const std::vector<int> all = app.pace.choices();
    return k >= 0 && k < int(all.size()) ? all[size_t(k)] : -1;
}
EMSCRIPTEN_KEEPALIVE void vv_dolly(float s) { onWheel(nullptr, 0, s); }
EMSCRIPTEN_KEEPALIVE void vv_tap(float x, float y) {
    if (app.ready) app.click({x, y});
}
// The most of the resolution that may be drawn, less on small screens with many dots.
EMSCRIPTEN_KEEPALIVE void vv_sharp(float share) { app.base = clampv(share, .3f, 1.f); }
EMSCRIPTEN_KEEPALIVE void vv_touch(int on) { app.touch = on; }
EMSCRIPTEN_KEEPALIVE void vv_bar(float high) { app.barHigh = high; }  // the bar of the page can have two rows
EMSCRIPTEN_KEEPALIVE void vv_language(int portuguese) { app.choose(portuguese); }
EMSCRIPTEN_KEEPALIVE int vv_state() {
    return app.failed() ? -1
           : app.ready && !app.r.warming()
               ? 1 | (app.walk || app.landing ? 2 : 0) | (app.env.source ? 4 : 0) | (app.measure ? 8 : 0) |
                     (app.labelMode << 4) | (app.stories.reading() ? 64 : 0)
               : 0;
}
}
EM_JS(int, pageHidden, (), { return document.hidden; });
static void tick() {
    if (app.ready && !app.pace.wants(pageTime())) return;
    app.frame();
    static int how = EM_TIMING_RAF;
    int now = EM_TIMING_RAF;
    if (app.ready) app.keepPace(glfwGetTime());
    else if (app.next == App::Next::Later) now = EM_TIMING_SETTIMEOUT;
    else if (app.next == App::Next::Now || pageHidden()) now = EM_TIMING_SETIMMEDIATE;
    if (now != how) emscripten_set_main_loop_timing(now, now == EM_TIMING_SETTIMEOUT ? 5 : 1);
    how = now;
}
#endif

#ifdef __EMSCRIPTEN__
static int run(int argc, char** argv);
extern "C" {
// The page decides when to begin and how large the picture is, in device pixels.
EMSCRIPTEN_KEEPALIVE void vv_start(int level, int w, int h, float scale) {
    app.r.q = Quality::of(level);
    if (level < -1) app.env.traffic = false;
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
    int W = 1440, H = 860, fps = -1;
    bool doCheck = false, noUi = false, full = false, sized = false, picked = false, spoken = false, mouse = false;
#ifndef __EMSCRIPTEN__
    lang = systemLang();
#endif
    useConsole();
    std::vector<std::string> batch;
    std::string route, reel;
    int every = 1;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--check") doCheck = true;
        else if (a == "--shot") shot = next();
        else if (a == "--view") view = next();
        else if (a == "--story") view = "s" + next();
        else if (a == "--cam") camArg = next();
        else if (a == "--size") sized = std::sscanf(next().c_str(), "%dx%d", &W, &H) == 2;
        else if (a == "--time") {
            int h = 12, m = 0;
            std::sscanf(next().c_str(), "%d:%d", &h, &m);
            app.env.hours = h + m / 60.f;
        } else if (a == "--date") std::sscanf(next().c_str(), "%d-%d", &app.env.month, &app.env.day);
        else if (a == "--source") app.env.source = true;
        else if (a == "--no-ui") noUi = true, app.env.streetNames = false;
        else if (a == "--fullscreen") full = true;
        else if (a == "--mouse") app.mouseSpeed = clampv(float(std::atof(next().c_str())), .15f, 8.f), mouse = true;
        else if (a == "--fps") fps = clampv(std::atoi(next().c_str()), 0, Pace::MOST);
        else if (a == "--quality") app.r.q = Quality::of(std::atoi(next().c_str())), picked = true;
        else if (a == "--lang") spoken = readLang(next(), lang);
        else if (a == "--batch") batch.push_back(next());
        else if (a == "--samples") app.samples = clampv(std::atoi(next().c_str()), 1, 1024);
        else if (a == "--live") app.live = float(std::atof(next().c_str()));
        else if (a == "--film") route = next(), reel = next();
        else if (a == "--every") every = std::max(1, std::atoi(next().c_str()));
        else if (a == "--version") {
            logf("%s\n", VERSION);
            return 0;
        } else {
            logf(
                "Vila Verde 3D render, the town at real size\n  (no arguments)        open the model\n  --check               compare distances and heights with geodesy and survey\n  --shot FILE.png       render one picture and quit, with:\n      --view N          a numbered place, 0 to 9\n      --story N         a story of a place, 1 and up; 0 for the list of all\n      --cam E,N,H,YAW,PITCH[,FOV]   metres east and north of the library, metres above ground, degrees\n      --size 1920x1080  --time 18:30  --date 6-13  --source  --no-ui\n  --quality 0|1|2       0 for modest hardware, 2 for fast graphics cards; chosen by the card if left out\n  --lang en|pt          language of the screen, without asking\n  --samples N           frames averaged into a saved picture (24)\n  --live SECONDS        let the town move for so long before the picture is taken, instead of averaging\n  --film ROUTE.txt OUT  film a walk: raw RGB pictures one after another, 30 a second or as many as --fps says\n      --every N         draw only every Nth of them\n  --fullscreen          fill the screen, like F11\n  --fps 144             the most pictures a second, 60 if left out, 0 for no limit\n  --mouse 1.5           speed of the mouse on foot, 1 if left out\n  --version\n");
            return a == "--help" || a == "-h" ? 0 : 1;
        }
    }
    if (doCheck) return check();
    glfwSetErrorCallback([](int, const char* m) { std::fprintf(stderr, "window system: %s\n", m); });
    if (!glfwInit()) {
        complain(tr("Could not start the window system.", "Não foi possível abrir uma janela."));
        return 1;
    }
#ifdef __EMSCRIPTEN__
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_DEPTH_BITS, 0);  // everything is drawn into pictures of its own first
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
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
    bool offscreen = !shot.empty() || !batch.empty() || !route.empty();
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
    app.win = glfwCreateWindow(offscreen ? 64 : W, offscreen ? 64 : H, "Vila Verde 3D render", mon, nullptr);
    if (!app.win) {
        complain(tr(
            "This program needs a graphics card with OpenGL 3.3 or newer. Updating its driver may help.",
            "Este programa precisa de uma placa gráfica com OpenGL 3.3 ou mais recente. Atualizar o controlador da placa pode ajudar."));
        return 1;
    }
    glfwMakeContextCurrent(app.win);
#ifdef _WIN32
    if (deskW > 0) glfwSetWindowPos(app.win, deskX + std::max(0, deskW - W) / 2, deskY + std::max(60, deskH - H) / 2);
#endif
#ifndef __EMSCRIPTEN__
    if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress)) {
        complain(tr("Could not load OpenGL. Updating the driver of the graphics card may help.",
                    "Não foi possível usar o OpenGL. Atualizar o controlador da placa gráfica pode ajudar."));
        return 1;
    }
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
    glfwSetCharCallback(app.win, onChar);
#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop(tick, 0, 1);
#else
    if (offscreen) {
        if (!app.loadAll()) {
            logf("%s\n", (app.badMap ? app.mapError : app.cardError).c_str());
            return 1;
        }
        auto one = [&](const std::string& file, const std::string& v, const std::string& c) {
            app.stories.close();
            if (v[0] == 's') {  // the story of a place, its card open
                app.fbW = W, app.fbH = H, app.ui = std::max(1.f, float(H) / 900.f);
                app.stories.open(std::atoi(v.c_str() + 1) - 1);
                if (app.stories.reading()) app.visit(std::atoi(v.c_str() + 1) - 1), app.cam = app.to, app.fly = false;
                else app.stories.list();
            } else if (!v.empty()) app.cam = app.placeCam(clampv(std::atoi(v.c_str()), 0, NPLACES - 1));
            if (!c.empty()) {
                float q[6] = {0, 0, 50, 0, 0, 62};
                std::sscanf(c.c_str(), "%f,%f,%f,%f,%f,%f", q, q + 1, q + 2, q + 3, q + 4, q + 5);
                app.cam.eye = toWorld({q[0], q[1]},
                                      (length(vec2(q[0], q[1])) < EDGE ? app.world.groundAt({q[0], q[1]}) : 80) + q[2]);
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
        if (!route.empty()) {
            bool read;
            std::string wrong;
            Route way;
            if (!way.read(readFile(route, &read), wrong) || !read) {
                complain(read ? wrong : "Could not read " + route);
                return 1;
            }
            logf("A walk of %.0f m in %.1f s\n", double(way.metres()), double(way.seconds()));
            if (!app.film(way, reel, W, H, fps > 0 ? fps : 30, every)) complain("Could not write " + reel);
        }
        glfwTerminate();
        return 0;
    }
    app.asked = fps >= 0 ? fps : clampv(int(kept("fps", Pace::USUAL)), 0, Pace::MOST);
    if (!mouse) app.mouseSpeed = clampv(float(kept("mouse", 1)), .15f, 8.f);
    app.follow();
    glfwSetWindowPosCallback(app.win, [](GLFWwindow*, int, int) { app.moved(); });
    app.start.choosing = !spoken;
    app.start.marked = lang == Lang::Portuguese;
    app.start.open(app.r.text, uint64_t(std::time(nullptr)));
    while (!glfwWindowShouldClose(app.win)) {
        app.frame();
        glfwSwapBuffers(app.win);
        if (app.ready) app.keepPace(glfwGetTime());
        else app.load();
        rest(app.pace.wait(glfwGetTime()));
        glfwPollEvents();
    }
    if (app.builder.joinable()) {  // closed while the town was still being built: nothing to keep
        std::fflush(nullptr);
        std::_Exit(0);
    }
    glfwTerminate();
#endif
    return 0;
}
