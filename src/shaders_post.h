// GLSL for everything that happens to a finished picture: corners in shadow, sunbeams, haze, blending of frames, glow
// and the tone curve.
#pragma once
namespace vv {
namespace glsl {

inline const char* const VIEW_LIB = R"GLSL(
#define PI 3.14159265
    in vec2 vQ;
    uniform sampler2D uDepth;
    uniform mat4 uInv, uVP;
    uniform mat3 uTurn;  // world to eye directions
    uniform vec3 uEye, uSun, uSunCol;
    uniform vec4 uLens;  // tangents of the half angles of view, near and far plane
    uniform float uFrame;
    float sat(float x) { return clamp(x, 0., 1.); }
    float lum(vec3 c) { return dot(c, vec3(.2126, .7152, .0722)); }
    float ign(float k) {
        return fract(52.9829189 * fract(dot(gl_FragCoord.xy + 5.588238 * uFrame + k, vec2(.06711056, .00583715))));
    }
    float metres(float d) { return uLens.z * uLens.w / (uLens.w - d * (uLens.w - uLens.z)); }
    vec3 fromEye(vec2 uv) {  // position in front of the eye, which looks along -z; exactly in the middle of a pixel,
                             // or slanting walls would seem to have steps
        ivec2 n = textureSize(uDepth, 0), i = clamp(ivec2(uv * vec2(n)), ivec2(0), n - 1);
        float z = metres(texelFetch(uDepth, i, 0).r);
        return vec3(((vec2(i) + .5) / vec2(n) * 2. - 1.) * uLens.xy * z, -z);
    }
    vec3 facing(vec2 e) {
        vec2 f = e * 2. - 1.;
        vec3 n = vec3(f.x, 1. - abs(f.x) - abs(f.y), f.y);
        float t = max(-n.y, 0.);
        n.x += n.x >= 0. ? -t : t;
        n.z += n.z >= 0. ? -t : t;
        return normalize(n);
    }
)GLSL";

// Half size. Red: share of sky light left by nearby things (after Jimenez et al. 2016, "Practical Realtime Strategies
// for Accurate Indirect Occlusion"). Green: share of the way to the seen point that lies in the sun. Blue: distance.
inline const char* const CORNERS_FS = R"GLSL(
    uniform sampler2D uAuxG;
    uniform sampler2DArrayShadow uShadow;
    uniform mat4 uShM[4];
    uniform vec4 uAo;      // radius in metres, slices, steps, sunbeam steps
    uniform float uTexel;  // height of a pixel as a share of the picture
    layout(location = 0) out vec4 oC;
    float sunAt(vec3 P) {
        for (int i = 0; i < 4; i++) {
            vec3 s = (uShM[i] * vec4(P, 1.)).xyz;
            if (max(abs(s.x), abs(s.y)) < .98)
                return textureGrad(uShadow, vec4(s.xy * .5 + .5, float(i), s.z * .5 + .5), vec2(0), vec2(0));
        }
        return 1.;
    }
    void main() {
        vec2 uv = vQ * .5 + .5;
        float d = textureLod(uDepth, uv, 0.).r, r1 = ign(0.), r2 = ign(31.7);
        vec3 P = fromEye(uv), V = normalize(-P);
        float z = -P.z, ao = 1., beam = 1.;
        if (d < 1. && uAo.y > .5 && z < 900.) {
            // one texel only: the packed directions of ceilings must not be averaged
            vec3 N = uTurn * facing(texelFetch(uAuxG, ivec2(uv * vec2(textureSize(uAuxG, 0))), 0).rg);
            float R = uAo.x * (1. + z * .02),
                  px = min(R / (z * uLens.y * 2.), .16);  // radius as a share of the picture's height
            float aspect = uLens.y / uLens.x, open = 0.;
            int slices = int(uAo.y), steps = int(uAo.z);
            for (int i = 0; i < slices; i++) {
                float a = (float(i) + r1) * PI / float(slices);
                vec2 o = vec2(cos(a), sin(a));
                vec3 D = vec3(o, 0.), W = D - V * dot(D, V), X = normalize(cross(D, V)), M = N - X * dot(N, X);
                float len = max(length(M), 1e-4), cn = clamp(dot(M, V) / len, -1., 1.),
                      n = (dot(W, M) >= 0. ? 1. : -1.) * acos(cn);
                float h0 = cos(n + PI * .5), h1 = cos(n - PI * .5), l0 = h0, l1 = h1;
                for (int k = 0; k < steps; k++) {
                    float s = (float(k) + r2) / float(steps);
                    s = s * s;
                    vec2 q = o * vec2(aspect, 1.) * (s * px + 1.2 * uTexel);
                    vec3 a0 = fromEye(uv + q) - P, a1 = fromEye(uv - q) - P;
                    float e0 = length(a0), e1 = length(a1);
                    if (e0 > z * 1e-4) h0 = max(h0, mix(l0, dot(a0, V) / e0 - .012, sat(1.2 - e0 / R)));
                    if (e1 > z * 1e-4) h1 = max(h1, mix(l1, dot(a1, V) / e1 - .012, sat(1.2 - e1 / R)));
                }
                float b0 = -acos(clamp(h1, -1., 1.)), b1 = acos(clamp(h0, -1., 1.)), sn = sin(n);
                open += len * ((cn + 2. * b0 * sn - cos(2. * b0 - n)) + (cn + 2. * b1 * sn - cos(2. * b1 - n))) * .25;
            }
            ao = mix(sat(open / float(slices)), 1., sat((z - 500.) / 400.));
        }
        if (uAo.w > .5 && uSunCol.g > .001) {
            vec4 e = uInv * vec4(vQ, d * 2. - 1., 1.);
            vec3 W = e.xyz / e.w - uEye;
            float far = length(W), n = uAo.w, sum = 0., total = 0.;
            W /= far;
            far = min(far, 900.);
            for (int k = 0; k < int(uAo.w); k++) {
                float t = (float(k) + r2) / n;
                t = far * t * t;
                float w = (float(k) + .5) * exp(-t * .0011);
                sum += w * sunAt(uEye + W * t);
                total += w;
            }
            beam = sum / total;
        }
        oC = vec4(ao, beam, z, 1.);
    })GLSL";

inline const char* const SOFTEN_FS = R"GLSL(
    in vec2 vQ;
    uniform sampler2D uSrc;
    layout(location = 0) out vec4 oC;
    void main() {
        ivec2 p = ivec2(gl_FragCoord.xy), n = textureSize(uSrc, 0) - 1;
        vec4 c = texelFetch(uSrc, p, 0), s = vec4(0);
        float total = 0.;
        for (int y = -2; y <= 1; y++)
            for (int x = -2; x <= 1; x++) {
                vec4 q = texelFetch(uSrc, clamp(p + ivec2(x, y), ivec2(0), n), 0);
                float w = exp(-abs(q.z - c.z) / (c.z * .03 + .05));
                s += q * w;
                total += w;
            }
        oC = vec4((s / total).rg, c.z, 1.);
    })GLSL";

inline const char* const AIR_FS = R"GLSL(
    uniform sampler2D uSrc, uAuxG, uSoft, uEnv;
    uniform vec4 uHaze;    // strength per metre at the ground, height of the ground, thickness, glow around the sun
    uniform float uTouch;  // steps of the short search for contact shadows
    uniform vec2 uHalf;    // size of the softened picture
    layout(location = 0) out vec4 oC;
    void main() {
        vec2 uv = vQ * .5 + .5;
        vec4 c = textureLod(uSrc, uv, 0.), g = textureLod(uAuxG, uv, 0.);
        float d = textureLod(uDepth, uv, 0.).r;
        vec4 e = uInv * vec4(vQ, d * 2. - 1., 1.);
        vec3 W = e.xyz / e.w - uEye;
        float far = length(W), z = metres(d);
        vec3 D = W / far;
        // the half-size picture, read where the depth matches
        vec2 q = uv * uHalf - .5, f = fract(q), i = floor(q);
        vec2 soft = vec2(0);
        float total = 0.;
        for (int k = 0; k < 4; k++) {
            vec2 o = vec2(float(k & 1), float(k >> 1));
            vec4 s = textureLod(uSoft, (i + o + .5) / uHalf, 0.);
            float w = mix(1. - f.x, f.x, o.x) * mix(1. - f.y, f.y, o.y) * exp(-abs(s.z - z) / (z * .02 + .03)) + 1e-5;
            soft += s.rg * w;
            total += w;
        }
        soft /= total;
        if (d < 1.) {
            float ao = soft.r;
            ao = mix(ao, ao * ao, .35);
            float cut = 1. - g.b * (1. - ao);
            if (uTouch > .5 && g.a > .04 && z < 90.) {  // small things right next to the surface: a short way to the
                                                        // sun
                vec3 N = facing(g.rg);
                float reach = .12 + z * .012, r = ign(11.3), dark = 0., n = uTouch;
                vec3 A = uEye + W + N * (.004 + z * .0011);
                for (int k = 0; k < int(uTouch); k++) {
                    float t = reach * (float(k) + r) / n;
                    vec4 s = uVP * vec4(A + uSun * t, 1.);
                    vec2 a = s.xy / s.w * .5 + .5;
                    if (a.x < 0. || a.y < 0. || a.x > 1. || a.y > 1.) break;
                    float gap = s.w - metres(textureLod(uDepth, a, 0.).r);
                    if (gap > .002 + z * .0006 && gap < .12 + z * .01) {
                        dark = 1. - t / reach * .6;
                        break;
                    }
                }
                cut *= 1. - g.a * dark * sat((90. - z) / 40.) * .85;
            }
            c.rgb *= cut;
            float k = W.y / uHaze.z, thick = uHaze.x * exp(-max(uEye.y - uHaze.y, 0.) / uHaze.z) *
                                             (abs(k) > 1e-3 ? (1. - exp(-k)) / k : 1.) * far;
            float a = 1. - exp(-thick), m = dot(D, uSun);
            vec2 v = vec2(fract(atan(D.x, -D.z) / (2. * PI)), .5 + max(asin(clamp(D.y, -1., 1.)), .03) / PI);
            vec3 sky = textureLod(uEnv, v, 3.).rgb;
            float p = min((1. - .5776) / (4. * PI * pow(1.5776 - 1.52 * m, 1.5)), .5);
            vec3 glow = uSunCol * PI * p * uHaze.w * soft.g;
            a = max(a, smoothstep(22000., 35000., length((uEye + W).xz)));  // where the land ends
            c.rgb = mix(c.rgb, sky * (.72 + .28 * soft.g) + glow, a);
            // beams are seen even where the haze is thin
            c.rgb += uSunCol * p * soft.g * (1. - exp(-min(far, 700.) * .00016)) * uHaze.w;
        }
        oC = vec4(c.rgb, 1.);
    })GLSL";

// Blends the frame with the ones before it, moved to where the camera has gone since.
inline const char* const BLEND_FS = R"GLSL(
    in vec2 vQ;
    uniform sampler2D uNow, uWas, uDepth, uMoves;  // the last: what leaves, cars and people have moved by themselves
    uniform mat4 uBack;
    uniform vec4 uMix;  // weight of the new frame, tolerance, 1 = keep everything, light that is mid-bright
    layout(location = 0) out vec4 oC;
    float lum(vec3 c) { return dot(c, vec3(.2126, .7152, .0722)); }
    vec3 pack(vec3 c) {
        c /= 1. + lum(c) * uMix.w;
        return vec3(dot(c, vec3(.25, .5, .25)), dot(c, vec3(.5, 0, -.5)), dot(c, vec3(-.25, .5, -.25)));
    }
    vec3 unpack(vec3 y) {
        vec3 c = max(vec3(y.x + y.y - y.z, y.x + y.z, y.x - y.y - y.z), vec3(0));
        return c / max(1. - lum(c) * uMix.w, .004);
    }
    vec3 history(vec2 uv) {  // Catmull-Rom in five reads keeps it sharp
        vec2 n = vec2(textureSize(uWas, 0)), x = uv * n, i = floor(x - .5) + .5, f = x - i;
        vec2 w0 = f * (-.5 + f * (1. - .5 * f)), w1 = 1. + f * f * (-2.5 + 1.5 * f), w2 = f * (.5 + f * (2. - 1.5 * f)),
             w3 = f * f * (-.5 + .5 * f), w = w1 + w2, a = (i - 1.) / n, b = (i + w2 / w) / n, c = (i + 2.) / n;
        vec4 s = vec4(textureLod(uWas, vec2(b.x, a.y), 0.).rgb, 1.) * w.x * w0.y +
                 vec4(textureLod(uWas, vec2(a.x, b.y), 0.).rgb, 1.) * w0.x * w.y +
                 vec4(textureLod(uWas, b, 0.).rgb, 1.) * w.x * w.y +
                 vec4(textureLod(uWas, vec2(c.x, b.y), 0.).rgb, 1.) * w3.x * w.y +
                 vec4(textureLod(uWas, vec2(b.x, c.y), 0.).rgb, 1.) * w.x * w3.y;
        return max(s.rgb / s.w, vec3(0));
    }
    void main() {
        ivec2 p = ivec2(gl_FragCoord.xy), n = textureSize(uNow, 0) - 1;
        vec2 uv = vQ * .5 + .5;
        if (uMix.z > .5) {  // camera and town stand still: a plain average, as if many rays were shot
            vec3 a = texelFetch(uNow, p, 0).rgb, b = texelFetch(uWas, p, 0).rgb;
            oC = vec4(unpack(mix(pack(b), pack(a), uMix.x)), 1.);
            return;
        }
        float z = 1.;
        ivec2 o = ivec2(0);
        vec3 m1 = vec3(0), m2 = vec3(0), c = vec3(0);
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++) {
                ivec2 q = clamp(p + ivec2(x, y), ivec2(0), n);
                float d = texelFetch(uDepth, q, 0).r;
                if (d < z) {
                    z = d;
                    o = ivec2(x, y);
                }
                vec3 s = pack(texelFetch(uNow, q, 0).rgb);
                m1 += s;
                m2 += s * s;
                if (x == 0 && y == 0) c = s;
            }
        vec2 at = uv + vec2(o) / vec2(n + 1);
        vec4 q = uBack * vec4(at * 2. - 1., z * 2. - 1., 1.);
        vec2 own = texelFetch(uMoves, clamp(p + o, ivec2(0), n), 0).rg, was = q.xy / q.w * .5 + .5 + uv - at + own;
        float quick = min(length(own * vec2(n + 1)) * 4., 1.), w = mix(uMix.x, max(uMix.x, .1), quick);
        if (was.x < 0. || was.y < 0. || was.x > 1. || was.y > 1. || q.w <= 0.) w = 1.;
        m1 /= 9.;
        vec3 dev = sqrt(max(m2 / 9. - m1 * m1, 0.)) * mix(uMix.y, min(uMix.y, 1.05), quick) + 1e-4,
             h = pack(history(was)), r = h - m1, k = abs(r / dev);
        float over = max(k.x, max(k.y, k.z));
        if (over > 1.) h = m1 + r / over;
        oC = vec4(unpack(mix(h, c, w)), 1.);
    })GLSL";

// For films: while the shutter is open, everything moves on a little and leaves a trace.
inline const char* const TRACE_FS = R"GLSL(
    in vec2 vQ;
    uniform sampler2D uSrc, uDepth, uMoves;
    uniform mat4 uBack;
    uniform vec2 uOpen;  // share of the time between two pictures; a number that changes with every picture
    layout(location = 0) out vec4 oC;
    vec3 way(ivec2 p, ivec2 n) {  // of the thing seen there since the last picture, in pixels; one over its distance
        p = clamp(p, ivec2(0), n);
        float z = texelFetch(uDepth, p, 0).r;
        vec2 size = vec2(n + 1), uv = (vec2(p) + .5) / size;
        vec4 q = uBack * vec4(uv * 2. - 1., z * 2. - 1., 1.);
        return vec3((uv - q.xy / q.w * .5 - .5 - texelFetch(uMoves, p, 0).rg) * size * uOpen.x, 1. - z);
    }
    void main() {
        ivec2 p = ivec2(gl_FragCoord.xy), n = textureSize(uSrc, 0) - 1;
        vec3 me = way(p, n), lead = me;  // the nearest thing close by leads, so that its edge is soft as well
        for (int k = 0; k < 8; k++) {
            float a = float(k) * .7854;
            vec3 o = way(p + ivec2(vec2(cos(a), sin(a)) * (k % 2 == 0 ? 5. : 12.)), n);
            if (o.z > lead.z * 1.05 && dot(o.xy, o.xy) > dot(lead.xy, lead.xy)) lead = o;
        }
        float far = length(lead.xy);
        vec3 here = texelFetch(uSrc, p, 0).rgb;
        oC = vec4(here, 1.);
        if (far < 1.) return;
        vec2 v = lead.xy * min(1., 70. / far);
        far = min(far, 70.);
        int count = int(clamp(far * .5, 4., 14.));
        float dots = fract(52.9829189 * fract(dot(vec2(p) + uOpen.y * 5.588238, vec2(.06711056, .00583715))));
        vec4 sum = vec4(here, 1.) * max(.35, 1.5 / float(count));
        for (int i = 0; i < count; i++) {
            float t = (float(i) + dots) / float(count) - .5, gone = abs(t) * far;
            vec2 at = (vec2(p) + .5 + v * t) / vec2(n + 1);
            vec3 o = way(ivec2(at * vec2(n + 1)), n);
            // what lies behind shows as far as I have moved myself, what stands before me as far as that has
            float front = clamp((o.z / me.z - 1.) * 12. + .5, 0., 1.), w = max(1., mix(length(me.xy), length(o.xy), front));
            sum += vec4(textureLod(uSrc, at, 0.).rgb, 1.) * clamp(1.3 - gone / w, 0., 1.);
        }
        oC = vec4(sum.rgb / sum.w, 1.);
    })GLSL";

inline const char* const DOWN_FS = R"GLSL(
    in vec2 vQ;
    uniform sampler2D uSrc;
    uniform float uFirst;
    layout(location = 0) out vec4 oC;
    void main() {
        vec2 uv = vQ * .5 + .5, h = 1. / vec2(textureSize(uSrc, 0));
        vec4 s = vec4(0);
        for (int k = 0; k < 5; k++) {
            vec2 o = k == 4 ? vec2(0) : vec2(float(k & 1) * 2. - 1., float(k >> 1) * 2. - 1.);
            vec3 c = min(textureLod(uSrc, uv + o * h, 0.).rgb, vec3(3000.));
            float w = (k == 4 ? 2. : 1.) * mix(1., 1. / (1. + dot(c, vec3(.3)) * uFirst), step(1e-6, uFirst));
            s += vec4(c, 1.) * w;
        }
        oC = vec4(s.rgb / s.w, 1.);
    })GLSL";
inline const char* const UP_FS = R"GLSL(
    in vec2 vQ;
    uniform sampler2D uSrc;
    layout(location = 0) out vec4 oC;
    void main() {
        vec2 uv = vQ * .5 + .5, h = 1. / vec2(textureSize(uSrc, 0));
        vec3 s = vec3(0);
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++)
                s += textureLod(uSrc, uv + vec2(float(x), float(y)) * h, 0.).rgb * float((2 - abs(x)) * (2 - abs(y)));
        oC = vec4(s / 16., 1.);
    })GLSL";

// One texel: how bright the picture is, following changes like an eye does.
inline const char* const EYE_FS = R"GLSL(
    in vec2 vQ;
    uniform sampler2D uSrc, uWas;
    uniform float uPace;
    layout(location = 0) out vec4 oC;
    void main() {
        float s = 0.;
        for (int y = 0; y < 6; y++)
            for (int x = 0; x < 8; x++)
                s += log2(dot(textureLod(uSrc, (vec2(float(x), float(y)) + .5) / vec2(8., 6.), 0.).rgb,
                              vec3(.2126, .7152, .0722)) +
                          1e-5);
        float now = s / 48., was = texelFetch(uWas, ivec2(0), 0).r;
        oC = vec4(mix(was, now, uPace), 0., 0., 1.);
    })GLSL";

// The tone curve is AgX by Troy Sobotka, in the short form published by Benjamin Wrensch (MIT licence).
inline const char* const FINAL_FS = R"GLSL(
    in vec2 vQ;
    uniform sampler2D uSrc, uGlow, uAdapt;
    uniform vec4 uLook;  // exposure, glow, sharpness, how much the eye adapts
    uniform float uFrame, uNight;
    layout(location = 0) out vec4 oC;
    float lum(vec3 c) { return dot(c, vec3(.2126, .7152, .0722)); }
    vec3 agx(vec3 c) {
        c = mat3(.842479062253094, .0423282422610123, .0423756549057051, .0784335999999992, .878468636469772, .0784336,
                 .0792237451477643, .0791661274605434, .879142973793104) *
            c;
        c = clamp((log2(max(c, vec3(1e-10))) + 12.47393) / 16.5, 0., 1.);
        vec3 a = c * c, b = a * a;
        c = 15.5 * b * a - 40.14 * b * c + 31.96 * b - 6.868 * a * c + .4298 * a + .1191 * c - .00232;
        return c;
    }
    vec3 unagx(vec3 c) {
        return mat3(1.19687900512017, -.0528968517574562, -.0529716355144438, -.0980208811401368, 1.15190312990417,
                    -.0980434501171241, -.0990297440797205, -.0989611768448433, 1.15107367264116) *
               c;
    }
    vec3 shown(vec3 c, float ev) {  // on the screen
        c *= uLook.x * exp2(ev) * mix(1.52, 1.1, uNight) *
             mix(vec3(1), vec3(.93, 1.02, 1.03), uNight);  // dusk is blue, not mauve
        vec2 r = vQ * vec2(.82, .74);
        c *= 1. - .26 * smoothstep(.25, 1.25, dot(r, r));
        c = agx(c);
        c = max(c, vec3(0));
        float l = max(lum(c), 1e-4), k = pow(l, .3);  // a little more contrast than the neutral curve
        c = mix(c * k, pow(c, vec3(1.34)), .42);
        c = clamp(c, 0., 1.);
        c = mix(c, c * c * (3. - 2. * c), .24);
        l = lum(c);
        c = l + (c - l) * mix(1.22, 1.06, uNight);
        c += (vec3(.012, .004, -.012) * smoothstep(.35, .9, l) + vec3(-.006, .0, .010) * smoothstep(.4, .05, l)) *
             (1. - .5 * uNight);
        return clamp(unagx(c), 0., 1.);
    }
#ifdef PLAIN
    // Straight from the drawn scene. Steps along edges are softened as in the short form of FXAA by Timothy Lottes.
    vec3 at(vec2 uv) { return shown(textureLod(uSrc, uv, 0.).rgb, 0.); }
    void main() {
        vec2 uv = vQ * .5 + .5, h = 1. / vec2(textureSize(uSrc, 0));
        vec3 c = at(uv);
        float m = lum(c), a = lum(at(uv + vec2(-.5, .5) * h)), b = lum(at(uv + vec2(.5) * h)),
              d = lum(at(uv - vec2(.5) * h)), e = lum(at(uv + vec2(.5, -.5) * h)),
              lo = min(m, min(min(a, b), min(d, e))), hi = max(m, max(max(a, b), max(d, e)));
        if (hi - lo > max(.03, hi * .1)) {
            vec2 way = vec2(a + b - d - e, a + d - b - e);
            way = clamp(way / (min(abs(way.x), abs(way.y)) + max((a + b + d + e) * .03125, .0078)), -8., 8.) * h;
            vec3 near = (at(uv - way / 6.) + at(uv + way / 6.)) * .5,
                 wide = near * .5 + (at(uv - way * .5) + at(uv + way * .5)) * .25;
            float l = lum(wide);
            c = l < lo || l > hi ? near : wide;
        }
#else
    void main() {
        vec2 uv = vQ * .5 + .5, h = 1. / vec2(textureSize(uSrc, 0));
        vec3 c = textureLod(uSrc, uv, 0.).rgb;
        // give back the crispness that blending took away
        vec3 a = textureLod(uSrc, uv + vec2(h.x, 0), 0.).rgb, b = textureLod(uSrc, uv - vec2(h.x, 0), 0.).rgb,
             d = textureLod(uSrc, uv + vec2(0, h.y), 0.).rgb, e = textureLod(uSrc, uv - vec2(0, h.y), 0.).rgb;
        vec3 lo = min(c, min(min(a, b), min(d, e))), hi = max(c, max(max(a, b), max(d, e)));
        c = clamp(c + (c * 4. - a - b - d - e) * uLook.z, lo, hi);
        c = mix(c, textureLod(uGlow, uv, 0.).rgb / 7., uLook.y);  // seven sizes of blur, added up
        c = shown(c, clamp((log2(.2 / uLook.x) - texelFetch(uAdapt, ivec2(0), 0).r) * uLook.w, -.9, .9));
#endif
        float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy + 3.7 * uFrame, vec2(.06711056, .00583715))));
        oC = vec4(c + (n - .5) / 200., 1.);
    })GLSL";

}  // namespace glsl
}  // namespace vv
