// GLSL for the sky: clouds marched through a volume of noise into a panorama, the light map that surfaces mirror, the
// shadows of the clouds on the ground, and the background itself.
#pragma once
namespace vv {
namespace glsl {

inline const char* const FULL_VS = R"GLSL(
    out vec2 vQ;
    void main() {
        vQ = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2)) * 2. - 1.;
        gl_Position = vec4(vQ, 1., 1.);
    })GLSL";

inline const char* const SKY_LIB = R"GLSL(
#define PI 3.14159265
    uniform vec3 uSun, uSunCol, uSkyMean, uGndCol;
    uniform float uCloud, uTime, uNight;
    uniform sampler2D uSkyLut, uNoise;
    float sat(float x) { return clamp(x, 0., 1.); }
    float ss(float a, float b, float x) {
        float t = clamp((x - a) / (b - a), 0., 1.);
        return t * t * (3. - 2. * t);
    }
    float h21(vec2 p) {
        p = fract(p * vec2(123.34, 456.21));
        p += dot(p, p + 45.32);
        return fract(p.x * p.y);
    }
    vec3 air(vec3 d) {  // clear sky, see Air::look
        vec2 a = normalize(d.xz + 1e-5), b = normalize(uSun.xz + 1e-5);
        float phi = acos(clamp(dot(a, b), -1., 1.)) / PI, el = asin(clamp(d.y, -1., 1.)) / (.5 * PI);
        vec2 s = vec2(96., 80.), t = vec2(sqrt(phi), .5 + .5 * sign(el) * sqrt(abs(el)));
        return textureLod(uSkyLut, (t * (s - 1.) + .5) / s, 0.).rgb;
    }
    vec3 below(vec3 d, vec3 horizon) {  // past the edge of the model: haze over open country
        return mix(horizon, uGndCol * .55 + horizon * .3, ss(0., -.5, d.y));
    }
)GLSL";

inline const char* const CLOUD_LIB = R"GLSL(
    uniform sampler3D uVol;
    uniform vec2 uWind;
    const float LOW = 1.15, THICK = 1.05;  // cloud base and depth, km
    float remap(float v, float a, float b) { return sat((v - a) / (b - a)); }
    float dens(vec3 p, bool fine) {
        float h = (p.y - LOW) / THICK;
        if (h < 0. || h > 1.) return 0.;
        vec2 w = p.xz + uWind;
        float c = textureLod(uNoise, w * .031, 0.).r * .55 + textureLod(uNoise, w * .083 + .37, 0.).g * .45;
        c = ss(.66 - .4 * uCloud, .9 - .3 * uCloud, c);
        if (c < .01) return 0.;
        vec4 n = textureLod(uVol, vec3(w.x, p.y * 1.15, w.y) * .31, 0.);
        float worley = n.g * .625 + n.b * .25 + n.a * .125;
        float b = remap(n.r, worley - 1., 1.);
        float top = .35 + .65 * c;  // the wide ones grow taller
        float g = ss(0., .09, h) * ss(top, top * .42, h);
        float d = remap(b * g, 1. - c * .92, 1.) * (.5 + .5 * c);
        if (fine && d > 0.) {
            vec4 m = textureLod(uVol, vec3(w.x, p.y, w.y) * 1.9 + n.gba * .12, 0.);
            float e = m.g * .55 + m.b * .3 + m.a * .15;
            e = mix(e, 1. - e, sat(h * 7.));
            d = remap(d, e * .34, 1.);
        }
        return d;
    }
)GLSL";

// One texel of the panorama: colour of the cloud in front of the sky, and how much of the sky it lets through.
inline const char* const CLOUD_FS = R"GLSL(
    in vec2 vQ;
    layout(location = 0) out vec4 oC;
    uniform int uSteps;
    float hg(float c, float g) { return (1. - g * g) / (4. * PI * pow(1. + g * g - 2. * g * c, 1.5)); }
    void main() {
        vec2 q = vQ * .5 + .5;
        float az = q.x * 2. * PI, el = q.y * q.y * .5 * PI;
        vec3 d = vec3(sin(az) * cos(el), sin(el), -cos(az) * cos(el));
        // the layer bends down with the Earth: distances to two spheres
        const float R = 6360.;
        float b = R * d.y, t0 = -b + sqrt(b * b + LOW * (2. * R + LOW)),
              t1 = -b + sqrt(b * b + (LOW + THICK) * (2. * R + LOW + THICK));
        t1 = min(t1, t0 + 14.);
        vec3 col = vec3(0);
        float T = 1., reach = 0., mass = 0.;
        if (t0 < 60. && uCloud > .02) {
            float n = float(uSteps), dt = (t1 - t0) / n, t = t0 + dt * h21(gl_FragCoord.xy * .37 + 3.1);
            float c = dot(d, uSun), low = uSun.y;
            vec3 E = uSunCol * PI * ss(-.06, .04, low);
            vec3 L = normalize(vec3(uSun.x, max(uSun.y, .06), uSun.z));
            for (int i = 0; i < uSteps; i++) {
                vec3 p = d * t;
                p.y += dot(p.xz, p.xz) / (2. * R);
                float s = dens(p, true);
                if (s > .002) {
                    float od = 0., l = .035;
                    vec3 z = p;
                    for (int k = 0; k < 6; k++) {
                        z += L * l;
                        od += dens(z, false) * l;
                        l *= 1.75;
                    }
                    od *= 34.;
                    // several orders of scattering, each softer and less directed than the one before
                    float sun = 0., a = 1., e = 1., f = 1.;
                    for (int k = 0; k < 4; k++) {
                        sun += a * exp(-od * e) * mix(hg(c, .78 * f), hg(c, -.22 * f), .34);
                        a *= .62;
                        e *= .38;
                        f *= .55;
                    }
                    float h = sat((p.y - LOW) / THICK);
                    vec3 S = E * sun * (1. - .55 * exp(-s * 9.)) + uSkyMean * (.42 + .55 * h) + uGndCol * .16 * (1. - h);
                    float k = s * 38., x = exp(-k * dt);
                    col += T * S * (1. - x);
                    reach += T * (1. - x) * t;
                    mass += T * (1. - x);
                    T *= x;
                    if (T < .01) break;
                }
                t += dt;
            }
        }
        if (mass > 0.) {  // the air in front of the cloud
            float far = reach / mass, x = exp(-far / 34.);
            col = col * x + air(normalize(vec3(d.x, max(d.y, .02), d.z))) * mass * (1. - x);
        }
        float edge = ss(.0, .035, d.y);
        oC = vec4(col * edge, mix(1., T, edge));
    })GLSL";

inline const char* const PANO_LIB = R"GLSL(
    uniform sampler2D uPanoA, uPanoB;
    uniform float uFade;
    vec4 cubic(sampler2D t, vec2 uv) {  // smooth enlargement in four reads
        vec2 n = vec2(textureSize(t, 0)), x = uv * n - .5, f = fract(x), i = x - f;
        vec2 w0 = f * (f * (3. - f) - 3.) + 1., w1 = f * f * (3. * f - 6.) + 4., w2 = f * (f * (3. - 3. * f) + 3.) + 1.,
             w3 = f * f * f, g0 = w0 + w1, g1 = w2 + w3;
        vec2 a = (i + w1 / g0 - .5) / n, b = (i + 1. + w3 / g1 + .5) / n;
        return (textureLod(t, a, 0.) * g0.x * g0.y + textureLod(t, vec2(b.x, a.y), 0.) * g1.x * g0.y +
                textureLod(t, vec2(a.x, b.y), 0.) * g0.x * g1.y + textureLod(t, b, 0.) * g1.x * g1.y) /
               36.;
    }
    vec4 clouds(vec3 d) {
        if (d.y <= 0.) return vec4(0, 0, 0, 1);
        vec2 uv = vec2(fract(atan(d.x, -d.z) / (2. * PI)), sqrt(asin(d.y) / (.5 * PI)));
        return mix(cubic(uPanoA, uv), cubic(uPanoB, uv), uFade);
    }
)GLSL";

// Equal-angle picture of everything a surface can mirror when nothing stands around it; its small versions serve for
// rough surfaces.
inline const char* const ENV_FS = R"GLSL(
    in vec2 vQ;
    layout(location = 0) out vec4 oC;
    void main() {
        float az = (vQ.x * .5 + .5) * 2. * PI, el = vQ.y * .5 * PI;
        vec3 d = vec3(sin(az) * cos(el), sin(el), -cos(az) * cos(el));
        vec3 c = air(vec3(d.x, max(d.y, .012), d.z));
        vec4 k = clouds(d);
        c = c * k.a + k.rgb;
        oC = vec4(min(mix(c, below(d, c), step(d.y, 0.)), vec3(60)), 1);
    })GLSL";

inline const char* const CSHADOW_FS = R"GLSL(
    in vec2 vQ;
    layout(location = 0) out vec4 oC;
    void main() {
        // The whole country in one picture, finest in the middle; cloudShade() in shaders.h reads it back.
        float open = 1. - min(length(vQ), .98);
        vec3 L = normalize(vec3(uSun.x, max(uSun.y, .09), uSun.z)), p = vec3(vQ.x, 0., vQ.y) * (3.2 / open);
        float t0 = LOW / L.y, t1 = (LOW + THICK) / L.y, dt = (t1 - t0) / 12., od = 0.;
        for (int i = 0; i < 12; i++) od += dens(p + L * (t0 + dt * (float(i) + .5)), false);
        oC = vec4(exp(-od * dt * 9.));
    })GLSL";

inline const char* const SKY_FS = R"GLSL(
    in vec2 vQ;
    uniform mat4 uInv;
    layout(location = 0) out vec4 oC;
    layout(location = 1) out vec4 oG;
    layout(location = 2) out vec2 oV;
    void main() {
        vec4 a = uInv * vec4(vQ, 1, 1), e = uInv * vec4(vQ, -1, 1);
        vec3 d = normalize(a.xyz / a.w - e.xyz / e.w);
        vec3 c = air(vec3(d.x, max(d.y, .004), d.z));
        vec4 k = clouds(d);
        float s = dot(d, uSun);
        if (d.y > 0.) {
            // sun: a disc darker at its rim, spread a little by the lens
            float r = acos(clamp(s, -1., 1.)) / .00545;
            vec3 disc =
                uSunCol * (r < 1. ? 260. * (1. - .55 * (1. - sqrt(max(0., 1. - r * r)))) : 260. * exp(-(r - 1.) * 5.));
            if (uNight > .2) {
                vec2 u = vec2(atan(d.x, -d.z) * 210., asin(d.y) * 260.), q = floor(u), o = fract(u) - .5;
                float m = h21(q + 3.);
                c += mix(vec3(1., .86, .72), vec3(.75, .86, 1.), h21(q + 9.)) * step(.991, h21(q)) *
                     exp(-dot(o, o) * 60.) * (.02 + .6 * m * m * m * m) * .22 * uNight * ss(.02, .3, d.y);
            }
            c = (c + disc) * k.a + k.rgb;
        } else c = below(d, c * k.a + k.rgb);
        oC = vec4(c, 1);
        oG = vec4(.5, .5, 0, 0);
        oV = vec2(0);
    })GLSL";

// ---------------------------------------------------------------- light among the houses
// Eight storeys of air over the whole model: the share of the sky that is left for a wall there, and the side it is on.
// Weighted with the last channel, which is zero inside buildings.
inline const char* const SEEN_FS = R"GLSL(
#define PI 3.14159265
    in vec2 vQ;
    uniform sampler2D uTop, uGndH;  // roofs and terrain, tree tops; ground
    uniform vec4 uStorey;
    uniform vec2 uSpan;  // metres across the map, and to the first look around
    layout(location = 0) out vec4 o0;
    layout(location = 1) out vec4 o1;
    layout(location = 2) out vec4 o2;
    layout(location = 3) out vec4 o3;
    vec4 wall(vec4 t) {
        vec4 a = atan(max(t, 0.));
        return 1. - (a + sin(a) * cos(a)) / (.5 * PI);
    }
    void main() {
        vec2 uv = vQ * .5 + .5, own = textureLod(uTop, uv, 0.).rg;
        vec4 z = textureLod(uGndH, uv, 0.).r + uStorey, a = vec4(0), mx = vec4(0), my = vec4(0);
        for (int i = 0; i < 8; i++) {
            float an = (float(i) + .3) * PI / 4., r = uSpan.y;
            vec2 d = vec2(cos(an), sin(an));
            vec4 hs = vec4(0), ht = vec4(0);
            for (int k = 0; k < 8; k++) {
                vec2 h = textureLod(uTop, uv + d * r / uSpan.x, 0.).rg;
                hs = max(hs, (h.r - z) / r);
                ht = max(ht, (h.g - z) / r);
                r *= 1.68;
            }
            vec4 w = mix(wall(hs), wall(max(hs, ht)), .72) / 8.;
            a += w;
            mx += w * d.x;
            my += w * d.y;
        }
        a *= 1. - .4 * step(z, vec4(own.g)) * step(own.r + 1., own.g);
        vec4 ok = mix(vec4(.012), vec4(1), step(vec4(own.r), z + .7));
        mx = mx * 1.5 + .5;
        my = my * 1.5 + .5;
        o0 = vec4(vec3(a.x, mx.x, my.x) * ok.x, ok.x);
        o1 = vec4(vec3(a.y, mx.y, my.y) * ok.y, ok.y);
        o2 = vec4(vec3(a.z, mx.z, my.z) * ok.z, ok.z);
        o3 = vec4(vec3(a.w, mx.w, my.w) * ok.w, ok.w);
    })GLSL";

// Light that the ground throws back: its colour times the sun and sky it gets.
inline const char* const BOUNCE_FS = R"GLSL(
    in vec2 vQ;
    uniform sampler2D uTop, uGndH, uAlbedo;
    uniform vec2 uSpan;
    uniform float uSheet;
    uniform sampler3D uVis;
    uniform vec3 uSun, uSunCol, uSkyE;
    layout(location = 0) out vec4 oC;
    void main() {
        vec2 uv = vQ * .5 + .5, d = normalize(vec2(uSun.x, -uSun.z) + 1e-5);
        float tn = uSun.y / max(length(uSun.xz), 1e-3), g = textureLod(uGndH, uv, 0.).r + .3, lit = 1., r = 2.5;
        for (int k = 0; k < 26; k++) {
            vec2 h = textureLod(uTop, uv + d * r / uSpan.x, 0.).rg;
            lit = min(lit, clamp((g + r * tn - max(h.r, mix(g, h.g, .8))) / (r * .025 + .7) + .5, 0., 1.));
            r *= 1.21;
        }
        vec4 v = textureLod(uVis, vec3(uv, (.5 + 8. * uSheet) / 16.), 0.), c = textureLod(uAlbedo, uv, 0.);
        vec3 E = uSunCol * max(uSun.y, 0.) * lit + uSkyE * pow(clamp(v.r / max(v.a, .01), 0., 1.), .38);
        oC = vec4(c.rgb * c.rgb * E, 1.) * (c.a + .004);
    })GLSL";

}  // namespace glsl
}  // namespace vv
