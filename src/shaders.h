// GLSL sources. Written for OpenGL 3.3 core and WebGL 2 alike; the renderer prepends the version line.
#pragma once
namespace vv {
namespace glsl {

// ---------------------------------------------------------------- shared: sky, sun, shadows, fog, tone
static const char* COMMON = R"GLSL(
    uniform vec3 uEye, uSun, uSunCol, uZen, uHor, uAmbSky, uAmbGnd;
    uniform float uTime, uNight, uFog, uExposure, uCloud;
    uniform mat4 uShM[3];
    uniform vec3 uShSplit, uShTexel;
    uniform sampler2DArrayShadow uShadow;
    uniform sampler2D uNoise, uAux;  // uAux: street-lamp light, ground height, building provenance
    uniform int uMode;
    float sat(float x) { return clamp(x, 0., 1.); }
    float ss(float a, float b, float x) {
        float t = clamp((x - a) / (b - a), 0., 1.);
        return t * t * (3. - 2. * t);
    }  // like smoothstep, but also defined for a > b
    float h21(vec2 p) {
        p = fract(p * vec2(123.34, 456.21));
        p += dot(p, p + 45.32);
        return fract(p.x * p.y);
    }
    vec3 lin(vec3 c) { return c * (c * (c * .305306011 + .682171111) + .012522878); }

    vec3 sky(vec3 d) {
        float h = max(d.y, 0.);
        vec3 c = mix(uZen, uHor, pow(1. - h, 3.4));
        if (d.y < 0.) c = mix(uHor, uHor * vec3(.74, .78, .82), ss(0., -.4, d.y));
        float s = max(dot(d, uSun), 0.);
        float up = ss(-.12, .02, uSun.y);
        return c + uSunCol * up * (pow(s, 5.) * .03 + pow(s, 40.) * .06 + pow(s, 500.) * .3);
    }
    // what a window pane mirrors: the sky over a rough skyline of houses
    vec3 mirrored(vec3 R) {
        float i = floor(atan(R.x, R.z) * 5.5), top = .02 + .14 * h21(vec2(i, 7.));
        vec3 houses = (uAmbSky * .4 + uSunCol * .06 * max(uSun.y, 0.)) *
                      mix(vec3(.6, .56, .5), vec3(.95, .92, .86), h21(vec2(i, 11.)));
        return mix(houses, sky(R), ss(top - .012, top + .012, R.y));
    }
    float shadowAt(vec3 P, vec3 N) {
        float d = distance(P, uEye);
        int c = d < uShSplit.x ? 0 : (d < uShSplit.y ? 1 : (d < uShSplit.z ? 2 : 3));
        if (c > 2) return 1.;
        float tx = c == 0 ? uShTexel.x : (c == 1 ? uShTexel.y : uShTexel.z);
        vec3 p = P + N * tx * 1.7 + uSun * tx * .8;
        mat4 M = c == 0 ? uShM[0] : (c == 1 ? uShM[1] : uShM[2]);
        vec3 s = (M * vec4(p, 1.)).xyz * .5 + .5;
        if (s.z > 1.) return 1.;
        float e = 1. / float(textureSize(uShadow, 0).x), r = 0.;
        float a = h21(gl_FragCoord.xy) * 6.283;
        mat2 R = mat2(cos(a), sin(a), -sin(a), cos(a));
        for (int i = 0; i < 5; i++) {
            vec2 o = i == 4 ? vec2(0) : vec2((i & 1) == 0 ? -1. : 1., (i & 2) == 0 ? -1. : 1.) * .95;
            r += texture(uShadow, vec4(s.xy + R * o * e, float(c), s.z));
        }
        r *= .2;
        return c == 2 ? mix(r, 1., ss(uShSplit.z * .82, uShSplit.z, d)) : r;
    }
    vec2 mapUV(vec3 P) { return (vec2(P.x, -P.z) + 2048.) / 4096.; }
    vec3 lampLight(vec3 P, vec3 N) {
        if (uNight < .01) return vec3(0);
        vec3 a = texture(uAux, mapUV(P)).rgb;
        float h = P.y - a.g * 255.;
        return vec3(1., .66, .36) * a.r * uNight * 1.15 * ss(12., 3.5, h) * (.45 + .55 * sat(N.y * .7 + .3));
    }

    vec3 shade(vec3 P, vec3 N, vec3 V, vec3 alb, float gloss, float f0, float ao, float trans) {
        float nl = dot(N, uSun), sh = uSunCol.r > .001 ? shadowAt(P, N) : 0.;
        vec3 L = uSunCol * sh;
        vec3 c = alb * (L * max(nl, 0.) + L * trans * max(-nl, 0.) * .6);
        float up = N.y * .5 + .5;
        vec3 amb = mix(uAmbGnd, uAmbSky, up * up * .35 + up * .65);
        c += alb * amb * ao;
        vec3 H = normalize(V + uSun);
        float p = exp2(1. + 10. * gloss);
        float D = (p + 2.) * .125 * pow(max(dot(N, H), 0.), p), F = f0 + (1. - f0) * pow(1. - max(dot(V, H), 0.), 5.);
        c += L * max(nl, 0.) * D * F * (.2 + .8 * gloss);
        if (gloss > .35) {
            float f = f0 + (1. - f0) * pow(1. - sat(dot(N, V)), 5.);
            c += sky(reflect(-V, N)) * f * ao * gloss;
        }
        return c + alb * lampLight(P, N);
    }
    vec3 tone(vec3 c) {  // Khronos PBR neutral curve: keeps wall and roof colours true
        c *= .6;
        float x = min(c.r, min(c.g, c.b)), o = x < .08 ? x - 6.25 * x * x : .04;
        c -= o * .6;
        float p = max(c.r, max(c.g, c.b));
        if (p > .76) {
            float n = 1. - .0576 / (p - .52);
            c *= n / p;
            c = mix(c, vec3(n), 1. - 1. / (.15 * (p - n) + 1.));
        }
        return pow(clamp(c, 0., 1.), vec3(1. / 2.2));
    }
    vec3 finish(vec3 c, vec3 P) {
        vec3 v = P - uEye;
        float d = length(v);
        v /= max(d, 1e-4);
        float a = 1. - exp(-d * uFog);
        vec3 F = mix(uHor, sky(normalize(vec3(v.x, max(v.y, .015), v.z))), .6);
        c = mix(c, F, a);
        return tone(c * uExposure);
    }
)GLSL";

// ---------------------------------------------------------------- buildings, streets, props (static or instanced)
static const char* OBJ_VS = R"GLSL(
    layout(location = 0) in vec3 aP;
    layout(location = 1) in vec3 aN;
    layout(location = 2) in uint aM;
    layout(location = 3) in vec2 aUV;
    layout(location = 4) in vec4 aC;
    uniform mat4 uVP;
#ifdef INST
    layout(location = 5) in vec4 iA;
    layout(location = 6) in vec4 iB;
    uniform vec2 uLod;
    uniform int uKind;
    uniform float uSway;
    uniform vec3 uEyeV;
    uniform float uTimeV;
    flat out vec4 vI;
#endif
    out vec3 vP;
    out vec3 vN;
    out vec2 vUV;
    out vec4 vC;
    flat out int vM;
    void main() {
        vec3 p = aP, n = aN;
        vUV = aUV;
        vC = aC;
        vM = int(aM);
#ifdef INST
        float c = cos(iB.x), s = sin(iB.x);
        vec3 X = vec3(c, 0, -s), Z = vec3(s, 0, c);
        vec3 l = p * iA.w;
        vec3 w = X * l.x + vec3(0, l.y, 0) + Z * l.z;
        vec3 N = X * n.x + vec3(0, n.y, 0) + Z * n.z;
        if (uKind == 1) {
            w.y -= (iB.z * w.x + iB.w * w.z) / max(.3, 1. - .5 * (iB.z * iB.z + iB.w * iB.w));
        }  // cars lean with the road
        if (uKind == 2) w.y += iB.z * l.x / (4.6 * iA.w);  // rows follow the slope
        if (uSway > 0.) {
            float q = l.y * l.y * .00045 * uSway;
            w.xz += vec2(sin(uTimeV * 1.3 + iA.x * .2 + l.y * .3), cos(uTimeV * 1.1 + iA.z * .23 + l.x * .4)) * q * 4. +
                    vec2(sin(uTimeV * 5. + p.x * 3. + p.z * 2.)) * .012 * uSway;
        }
        vI = vec4(iB.y, iB.z, iB.w, iA.w);
        float d = distance(iA.xyz, uEyeV) * (.92 + .16 * fract(iA.x * .37 + iA.z * .71));
        p = iA.xyz + w;
        n = N;
        if (d < uLod.x || d >= uLod.y) {
            gl_Position = vec4(2, 2, 2, 1);
            vP = p;
            vN = n;
            return;
        }
#endif
        vP = p;
        vN = n;
        gl_Position = uVP * vec4(p, 1);
    })GLSL";

static const char* OBJ_FS = R"GLSL(
    in vec3 vP;
    in vec3 vN;
    in vec2 vUV;
    in vec4 vC;
    flat in int vM;
#ifdef INST
    flat in vec4 vI;
    uniform int uKind;
#endif
    uniform sampler2DArray uAlb, uNrm, uLeaf;
    uniform float uTexM[TEXN];
    uniform float uHighlight;
    layout(location = 0) out vec4 oC;
#ifdef BAKE
    layout(location = 1) out vec4 oN;
    uniform mat3 uBake;
#endif
    vec3 carPaint(float t) {
        return t < .05   ? vec3(.78, .79, .8)
               : t < .15 ? vec3(.42, .44, .46)
               : t < .25 ? vec3(.025, .027, .03)
               : t < .36 ? vec3(.16, .17, .19)
               : t < .46 ? vec3(.3, .02, .02)
               : t < .56 ? vec3(.03, .07, .2)
               : t < .66 ? vec3(.1, .16, .3)
               : t < .76 ? vec3(.55, .53, .48)
               : t < .86 ? vec3(.05, .14, .1)
                         : vec3(.62, .63, .64);
    }
    void main() {
        vec3 P = vP, N = normalize(vN), V = normalize(uEye - P);
        vec3 dp1 = dFdx(P), dp2 = dFdy(P);
        vec2 d1 = dFdx(vUV), d2 = dFdy(vUV);
        vec2 fw = abs(d1) + abs(d2);
        vec3 col = lin(vC.rgb);
        float a8 = floor(vC.a * 255. + .5), rb = floor(vC.b * 255. + .5) / 255., gloss = .1, f0 = .03, ao = 1.,
              alpha = 1., trans = 0.;
        vec3 alb = col, emi = vec3(0);
        bool raw = false;
        vec3 outc;
        if (vM < TEXN) {
            vec2 uv = vUV / uTexM[vM];
            vec4 t = texture(uAlb, vec3(uv, float(vM))), b = texture(uNrm, vec3(uv, float(vM)));
            alb = t.rgb * col;
            gloss = b.a;
            ao = b.b;
            if (vM == 4 || vM == 5 || vM == 6 || vM == 7 || vM == 14 || vM == 21 || vM == 17) {
                float g = texture(uNoise, vUV * .013).r * .6 + texture(uNoise, vUV * .047 + .3).g * .4;
                alb *= .72 + .56 * g;
            }
            if (vM == 21) {
                float an = a8 / 255. * 3.14159265;
                vec2 q = vUV;
                alb *= 1. + .09 * (step(.5, fract((q.x * cos(an) + q.y * sin(an)) / 11.)) * 2. - 1.);
            }
            if (vM == 20 && dot(N, V) < 0.) discard;
            if (vM == 20) {  // cut face of the model
                float y = vUV.y + 1.6 * (texture(uNoise, vec2(vUV.x * .004, .3)).r - .5) * 6. * ss(0., -6., vUV.y);
                vec3 top = vec3(.055, .036, .022), sub = vec3(.21, .125, .06), wea = vec3(.27, .2, .13),
                     rock = vec3(.2, .19, .18);
                vec3 s = mix(top, sub, ss(-.5, -1.1, y));
                s = mix(s, wea, ss(-5., -10., y));
                s = mix(s, rock, ss(-16., -30., y));
                alb = s * (.55 + .9 * dot(t.rgb, vec3(.4)));
                alb *= .8 + .4 * texture(uNoise, vUV * vec2(.01, .06)).g;
            }
            vec3 p2 = cross(dp2, N), p1 = cross(N, dp1);
            vec2 u1 = d1, u2 = d2;
            vec3 T = p2 * u1.x + p1 * u2.x, B = p2 * u1.y + p1 * u2.y;
            float inv = inversesqrt(max(max(dot(T, T), dot(B, B)), 1e-14));
            vec3 m = b.xyz * 2. - 1.;
            m.z = sqrt(max(0., 1. - dot(m.xy, m.xy)));
            if (dot(T, T) > 1e-12) N = normalize(T * inv * m.x + B * inv * m.y + N * m.z);
#ifdef INST
            if (uKind == 3) {
                alb *= mix(vec3(1.05, .95, .8), vec3(.86, 1.04, .86), vI.x);
            }
#endif
        } else if (vM == 33) {  // windows
            vec2 sz = vC.rg * 4., p = vUV;
            float rnd = rb, shut = mod(a8, 128.) / 127.;
            bool dk = a8 > 127.5;
            float e = min(min(p.x, sz.x - p.x), min(p.y, sz.y - p.y)), w = max(fw.x, .004),
                  fr = 1. - ss(.05 - w, .05 + w, e);
            if (sz.x > .85) fr = max(fr, 1. - ss(.03 - w, .03 + w, abs(p.x - sz.x * .5)));
            if (sz.y > 2.1) fr = max(fr, 1. - ss(.03 - w, .03 + w, abs(p.y - sz.y * .74)));
            float ys = sz.y * (1. - shut);
            float sh = shut > .02 ? ss(ys - w, ys + w, p.y) : 0.;
            float cx = abs(p.x / sz.x - .5);
            float cur = rnd > .42 ? ss(.2, .34, cx) * .8 + .12 : .0;
            cur *= .8 + .2 * sin(p.x * 60. + rnd * 9.);
            vec3 frame = dk ? vec3(.05, .055, .06) : (rnd > .8 ? vec3(.19, .09, .045) : vec3(.72));
            vec3 in0 = mix(vec3(.012, .014, .017) * (1. + 1.5 * p.y / sz.y), vec3(.34, .33, .3), cur);
            vec3 R = reflect(-V, N);
            float f = .055 + .945 * pow(1. - sat(dot(N, V)), 5.);
            vec3 refl = mirrored(R);
            float lit = step(fract(rnd * 7.31), .4 * uNight);
            vec3 glass = in0 * (uAmbSky * .7 + uSunCol * .1 * max(dot(N, uSun), 0.)) + refl * f * 1.25 +
                         vec3(1., .63, .31) * lit * (.55 + .9 * cur) * (.75 + .5 * fract(rnd * 3.7));
            vec3 sl = (dk          ? vec3(.1, .105, .11)
                       : rnd > .62 ? vec3(.62, .6, .56)
                       : rnd > .3  ? vec3(.7)
                                   : vec3(.2, .115, .065)) *
                      mix(.9, .74 + .26 * ss(.0, .3, fract(p.y / .05)), sat(1.4 - fw.y * 34.));
            vec3 solid = mix(frame, sl, sh * (1. - step(.5, fr) * .0));
            float so = max(fr, sh);
            outc = mix(glass, shade(P, N, V, solid, .3, .04, .9, 0.), so);
            raw = true;
        } else if (vM == 46) {  // tinted band windows
            float s = a8 * .02, w = max(fw.x, .004),
                  fr = ss(s * .5 - .035 - w, s * .5 - .035 + w, abs(mod(vUV.x, s) - s * .5));
            float f = .09 + .91 * pow(1. - sat(dot(N, V)), 5.);
            vec3 g = vC.rgb * vC.rgb * (uAmbSky * .55 + uSunCol * .16 * max(dot(N, uSun), 0.)) +
                     mirrored(reflect(-V, N)) * f * 1.15 + vec3(.8, .95, .62) * uNight * .16;
            outc = mix(g, shade(P, N, V, vec3(.36, .4, .38), .3, .04, .9, 0.), fr);
            raw = true;
        } else if (vM == 34) {  // shop fronts: the view ray is followed into a room behind the glass
            float bw = max(vC.r * 4., 1.), hh = max(vC.g * 4., 1.), w = max(fw.x, .004);
            float x = mod(vUV.x, bw), e = min(x, bw - x);
            float fr = 1. - ss(.05 - w, .05 + w, e);
            if (a8 > 200.) fr = max(fr, 1. - ss(.05 - w, .05 + w, min(vUV.y, hh - vUV.y)));
            vec3 T = normalize((dp1 * d2.y - dp2 * d1.y) * (d1.x * d2.y - d1.y * d2.x < 0. ? -1. : 1.));
            vec3 O = vec3(vUV, 0.), D = vec3(-dot(V, T), -V.y, max(dot(V, N), .04));
            if (abs(D.x) < 1e-3) D.x = 1e-3;
            if (abs(D.y) < 1e-3) D.y = 1e-3;
            float left = floor(vUV.x / 6.5) * 6.5;
            vec3 hit = (vec3(D.x > 0. ? left + 6.5 : left, D.y > 0. ? hh + .3 : -.4, 4.2) - O) / D;
            float t = min(hit.x, min(hit.y, hit.z)), away = sat(w * 16.);
            vec3 q = O + D * t, room, lamp = rb < .3 ? vec3(1., .8, .56) : vec3(1., .94, .85);
            float open = step(.14, rb), on = .13 + .36 * uNight * step(.3, rb), strip = 0.;
            if (t == hit.y) {
                room = D.y > 0. ? vec3(.6)
                                : vec3(.42, .38, .33) * (.86 + .14 * step(.5, fract(dot(floor(q.xz / .5), vec2(.5)))));
                if (D.y > 0.) strip = step(abs(fract(q.z / 1.5) - .5), .07) * step(abs(fract(q.x / 2.2) - .5), .36);
            } else {  // shelves
                vec2 a = t == hit.z ? q.xy : vec2(q.z + 3.1, q.y);
                vec2 cell = vec2(floor(a.x / .34), floor(a.y / .52)), in1 = fract(a / vec2(.34, .52));
                float r1 = h21(cell + floor(rb * 91.)), r2 = h21(cell.yx + 5.);
                vec3 goods = r1 < .3    ? vec3(.42, .37, .3)
                             : r1 < .52 ? vec3(.27, .3, .33)
                             : r1 < .66 ? vec3(.38, .27, .22)
                             : r1 < .88 ? vec3(.48, .46, .42)
                                        : vec3(.27, .32, .28);
                room = mix(vec3(.2, .18, .155), goods, step(in1.y, .35 + .45 * r2) * step(.1, in1.x) * step(.2, r2));
                room = mix(room, vec3(.34, .25, .16), step(.92, in1.y));
                room = mix(room, vec3(.29, .26, .22), away);
            }
            vec3 inside =
                room * (uAmbSky * .5 * exp(-q.z * .5) + lamp * on) + lamp * strip * (.35 + 1.2 * uNight * step(.3, rb));
            float f = .06 + .94 * pow(1. - sat(dot(N, V)), 5.);
            vec3 glass = inside + mirrored(reflect(-V, N)) * f * 1.1;
            vec3 slats = vec3(.46, .47, .48) * mix(.87, .74 + .26 * ss(0., .4, fract(vUV.y / .11)), sat(1.4 - fw.y * 18.));
            fr = max(fr, 1. - open);
            outc = mix(glass, shade(P, N, V, open > .5 ? vec3(.09, .095, .1) : slats, .4, .05, 1., 0.), fr);
            raw = true;
        } else if (vM == 35) {  // distant facade, windows painted on
            vec2 c = fract(vUV), id = floor(vUV);
            float st = floor(a8 / 64.), va = fract(a8 / 64.);
            vec2 w = fwidth(vUV) * .75 + 1e-4;
            float hw = st < .5 ? .21 : (st < 1.5 ? .26 : .36), y0 = st < 1.5 ? .31 : .27, y1 = st < 1.5 ? .76 : .84;
            float r = h21(id + va * 57.);
            vec3 T = normalize(vec3(N.z, 0, -N.x));
            vec2 wu = vec2(dot(P, T), P.y) / 4.;
            alb = texture(uAlb, vec3(wu, 0.)).rgb * col;
            float win = ss(hw + w.x, hw - w.x, abs(c.x - .5)) * ss(y0 - w.y, y0 + w.y, c.y) * ss(y1 + w.y, y1 - w.y, c.y);
            win = mix(win, 2. * hw * (y1 - y0), sat(max(w.x, w.y) * 1.6 - .35));
            vec3 R = reflect(-V, N);
            float f = .06 + .94 * pow(1. - sat(dot(N, V)), 5.);
            float shut = r > .55 ? ss(y1 - (r - .5) * .9 * (y1 - y0) - w.y, y1 - (r - .5) * .9 * (y1 - y0) + w.y, c.y) : 0.;
            vec3 g = vec3(.03, .034, .04) * uAmbSky + mirrored(R) * f;
            g += vec3(1., .63, .31) * step(fract(r * 7.3), .4 * uNight) * .8;
            if (st > .5 && st < 1.5) {
                float r2 = h21(vec2(id.x, va * 31.));
                if (r2 < .5) {
                    float b = ss(.02 - w.y, .02 + w.y, c.y) * ss(.36 + w.y, .36 - w.y, c.y) *
                              ss(.45 + w.x, .45 - w.x, abs(c.x - .5));
                    alb = mix(alb, alb * .62, b * .8);
                }
            }
            outc = mix(shade(P, N, V, alb, .06, .03, .95, 0.),
                       mix(g, shade(P, N, V, vec3(.6, .58, .54), .2, .04, .9, 0.), shut), win);
            raw = true;
        } else if (vM == 36) {
            vec2 p = vUV;
            vec2 q = abs(fract(p * vec2(1.9, 1.05)) - .5);
            float g = ss(.40, .43, max(q.x, q.y));
            alb = col * (1. - .35 * g);
            gloss = .3;
            if (p.x < .06) alb *= .6;
        } else if (vM == 37) {
            if (a8 < 100.) {
                alpha = .42;
                gloss = .8;
                f0 = .08;
                alb = col * .5;
            } else {
                float w = fw.x * 1.2, b = abs(fract(vUV.x / .115) - .5) * .115;
                float c = 1. - ss(.0085 - w * .5, .0085 + w * .5, b);
                alpha = max(c, min(.3, w * 4.));
                alb = col;
                gloss = .35;
            }
        } else if (vM == 38 || vM == 42) {  // water
            bool pool = vM == 42;
            vec2 q = vec2(P.x, -P.z);
            float t = uTime * (pool ? .35 : .8);
            vec2 fl = pool ? vec2(.02, .03) : vec2(1, 0);
            vec2 u = pool ? q : vUV;
            vec2 n1 = texture(uNoise, u * .11 - fl * t * .05).rg - .5,
                 n2 = texture(uNoise, u * .31 + vec2(.3, .7) * t * .04 - fl * t * .09).gr - .5;
            N = normalize(vec3((n1.x + n2.x) * (pool ? .09 : .16), 1., (n1.y + n2.y) * (pool ? .09 : .16)));
            vec3 R = reflect(-V, N);
            R.y = abs(R.y);
            float f = .02 + .98 * pow(1. - sat(dot(N, V)), 5.);
            vec3 deep = pool ? vec3(.08, .42, .5) * (1. + .35 * (texture(uNoise, q * .4 + n1 * .4 + t * .03).a))
                             : col * mix(.55, 1.1, texture(uNoise, u * .05).r);
            float sh = shadowAt(P, vec3(0, 1, 0));
            vec3 H = normalize(V + uSun);
            outc = deep * (uAmbSky * .8 + uSunCol * sh * .45 * max(uSun.y, 0.)) + sky(R) * f +
                   uSunCol * sh * pow(max(dot(N, H), 0.), 420.) * 6.;
            if (pool) outc += vec3(.02, .4, .5) * uNight * .8;
            outc += deep * lampLight(P, N);
            raw = true;
        } else if (vM == 39) {
            alb = vec3(.7);
            emi = vec3(1., .68, .36) * uNight * 5.;
        } else if (vM == 40) {
#ifdef INST
            alb = carPaint(vI.x) * col;
#endif
            gloss = .72;
            f0 = .06;
        } else if (vM == 41) {
            vec2 g = abs(fract(vUV / vec2(1., 1.65)) - .5);
            float l = ss(.475, .49, max(g.x, g.y));
            alb = mix(col, vec3(.4), l * step(.5, vUV.x));
            gloss = .88;
            f0 = .06;
        } else if (vM == 43) {
            vec2 q0 = vUV * vec2(2.6, 2.2) + .3 * sin(vUV.yx * 4.);
            vec2 g = floor(q0), e = abs(fract(q0) - .5);
            float q = h21(g + floor(rb * 37.)), far = sat(max(fw.x, fw.y) * 3. - .25), l = ss(.43, .47, max(e.x, e.y));
            vec3 k = q < .34   ? vec3(.05, .09, .24)
                     : q < .52 ? vec3(.2, .045, .05)
                     : q < .72 ? vec3(.26, .19, .06)
                               : vec3(.06, .16, .11);
            k = mix(k, vec3(.1, .11, .14), far);
            alb = mix(k * .8, vec3(.03), l * (1. - far));
            gloss = .6;
            f0 = .05;
            emi = k * uNight * 1.6 * (1. - l);
        } else if (vM == 44) {  // leaves
            vec4 t = texture(uLeaf, vec3(vUV, floor(a8 + .5)));
            vec2 ts = vUV * float(textureSize(uLeaf, 0).x);
            vec2 g1 = dFdx(ts), g2 = dFdy(ts);
            float mip = max(0., .5 * log2(max(dot(g1, g1), dot(g2, g2))));
            alpha = t.a * (1. + mip * .28);
            alpha = (alpha - .42) / max(fwidth(alpha), 1e-3) + .5;
            if (alpha < .12) discard;
            alpha = sat(alpha);
            alb = t.rgb * col;
            if (!gl_FrontFacing) N = N;
            trans = .5;
            gloss = .12;
#ifdef INST
            alb *= mix(vec3(1.16, 1.02, .78), vec3(.86, .98, .92), vI.x) * (.84 + .32 * fract(vI.x * 13.7));
#endif
            ao = .55 + .45 * sat(length(vC.rgb));
        } else if (vM == 45) {
            vec2 g = abs(fract(vec2(vUV.x + vUV.y, vUV.x - vUV.y) / .09) - .5) * .09;
            float w = max(fw.x, fw.y);
            float c = 1. - ss(.003, .003 + w, min(g.x, g.y));
            alpha = max(c, .16);
            alpha = mix(alpha, .24, sat(w * 14.));
            alb = col * .7;
        }
#ifdef BAKE
        if (alpha < .5) discard;
        vec3 bn = uBake * N;
        oC = vec4(sqrt(clamp(alb * ao, 0., 1.)), 1.);
        oN = vec4(bn * .5 + .5, 1.);
        return;
#else
        if (dot(N, V) < 0. && vM != 44) N = normalize(N - V * dot(N, V) * 1.02);
        if (!raw) outc = shade(P, N, V, alb, gloss, f0, ao, trans) + emi;
        if (uMode == 1) {
            ivec2 q = ivec2((vec2(P.x - vN.x * 1.3, -(P.z - vN.z * 1.3)) + 2048.) * .5);
            float pr = texelFetch(uAux, clamp(q, ivec2(0), ivec2(2047)), 0).b;
            float l = .25 + .75 * sat(dot(outc, vec3(.4)) * 1.1);
            vec3 k = pr > .75 ? vec3(.05, .42, .62) : pr > .25 ? vec3(.95, .42, .1) : vec3(-1);
            if (k.x >= 0. && vM != 44) outc = k * l;
            else {
                float g = dot(outc, vec3(.33));
                outc = mix(outc, vec3(g), .75);
            }
        }
#ifdef NOMSAA
        if (alpha < .45) discard;
#endif
        oC = vec4(finish(outc, P), alpha);
#endif
    })GLSL";

// ---------------------------------------------------------------- ground
static const char* TER_VS = R"GLSL(
    layout(location = 0) in vec3 aP;
    layout(location = 1) in vec3 aN;
    uniform mat4 uVP;
    out vec3 vP;
    out vec3 vN;
    void main() {
        vP = aP;
        vN = aN;
        gl_Position = uVP * vec4(aP, 1);
    })GLSL";
static const char* TER_FS = R"GLSL(
    in vec3 vP;
    in vec3 vN;
    uniform sampler2D uGround, uClass;
    uniform sampler2DArray uAlb, uNrm;
    uniform float uTexM[TEXN];
    uniform vec3 uTexAvg[TEXN];
    layout(location = 0) out vec4 oC;
    void main() {
        vec3 P = vP, N = normalize(vN), V = normalize(uEye - P);
        vec2 g = vec2(P.x, -P.z);
        vec4 base = texture(uGround, (g + 2048.) / 4096.);
        vec3 alb = base.rgb;
        float ao = base.a, dist = distance(P, uEye);
        vec2 dx = dFdx(g), dy = dFdy(g);
        vec2 j = (texture(uNoise, g * .09).rg - .5) * 5. + (texture(uNoise, g * .6).gr - .5) * 1.6;
        vec2 cl = texelFetch(uClass, clamp(ivec2((g + j + 2048.) * .5), ivec2(0), ivec2(2047)), 0).rg;
        int c = int(cl.r * 255. + .5);
        if (c > 127) c -= 128;
        int l = c == 3 ? 15 : c == 4 ? 16 : c == 5 ? 18 : c == 6 ? 17 : c == 7 ? 7 : 14;
        float an = (c == 4 || c == 5 || c == 8) ? cl.g * 3.14159265 : 0.;
        mat2 R = mat2(cos(an), -sin(an), sin(an), cos(an));
        float s = 1. / uTexM[l];
        vec2 uv = R * g * s;
        vec4 t = textureGrad(uAlb, vec3(uv, float(l)), R * dx * s, R * dy * s),
             b = textureGrad(uNrm, vec3(uv, float(l)), R * dx * s, R * dy * s);
        vec3 k = t.rgb / uTexAvg[l];
        float near = ss(900., 60., dist);
        alb *= mix(vec3(1), k, .35 + .6 * near);
        float m = texture(uNoise, g * .0047).r * .55 + texture(uNoise, g * .021).g * .45;
        alb *= .74 + .52 * m;
        if (c == 0 || c == 8 || c == 9)
            alb = mix(alb, alb * vec3(1.16, 1.02, .72), ss(.5, .72, texture(uNoise, g * .011 + .4).r) * .6);
        vec3 mn = b.xyz * 2. - 1.;
        mn.xy = mn.xy * R;
        vec3 T = normalize(vec3(1, 0, 0) - N * N.x), B = cross(T, N);
        N = normalize(T * mn.x * near - B * mn.y * near * -1. + N * max(.4, mn.z));
        ao *= mix(1., b.z, near);
        vec3 o = shade(P, N, V, alb, .04, .02, ao, 0.);
        if (uMode == 1) {
            float q = dot(o, vec3(.33));
            o = mix(o, vec3(q), .75);
        }
        oC = vec4(finish(o, P), 1);
    })GLSL";

// ---------------------------------------------------------------- grass around the walker: one star of blades per grid
// cell, placed on the ground by the GPU
static const char* GRA_VS = R"GLSL(
    uniform mat4 uVP;
    uniform vec3 uEyeV;
    uniform float uTimeV;
    uniform sampler2D uHgt, uClassV, uGroundV;
    uniform int uSide;
    uniform float uStep;
    out vec3 vP;
    out vec3 vN;
    out vec2 vUV;
    out vec3 vCol;
    flat out float vK;
    float r1(vec2 p) {
        p = fract(p * vec2(123.34, 456.21));
        p += dot(p, p + 45.32);
        return fract(p.x * p.y);
    }
    float H(ivec2 i) {
        vec2 b = texelFetch(uHgt, i, 0).rg;
        return (b.r * 255. + b.g * 65280.) / 200.;
    }
    void main() {
        vec2 cell = floor(vec2(uEyeV.x, -uEyeV.z) / uStep) +
                    vec2(float(gl_InstanceID % uSide), float(gl_InstanceID / uSide)) - float(uSide / 2);
        float a = r1(cell), b = r1(cell + 17.3), c = r1(cell + 41.7);
        vec2 g = (cell + vec2(a, b)) * uStep;
        vec4 k = texelFetch(uClassV, clamp(ivec2((g + 2048.) * .5), ivec2(0), ivec2(2047)), 0);
        int cl = int(k.r * 255. + .5);
        float d = distance(g, vec2(uEyeV.x, -uEyeV.z)), R = float(uSide / 2) * uStep;
        float h = cl == 0 ? .34 : cl == 1 ? .09 : cl == 2 ? .4 : cl == 9 ? .5 : cl == 3 ? .2 : cl == 8 ? .16 : 0.;
        vec3 kc = vec3(1);
        if (cl == 5) {
            float an = k.g * 3.14159265;
            float v = (g.x * sin(an) + g.y * cos(an)) * .5;
            if (abs(sin(v * 9.424778)) > .8) {
                h = .62;
                kc = vec3(.92, 1.1, .74);
            }
        }
        h *= (.55 + .9 * c) * clamp((R - d) / (R * .3), 0., 1.);
        if (h < .02 || length(g) > 1998.) {
            gl_Position = vec4(2, 2, 2, 1);
            vP = vec3(0);
            vN = vec3(0, 1, 0);
            vUV = vec2(0);
            vCol = vec3(0);
            vK = 0.;
            return;
        }
        vec2 q = (g + 2030.) / 5.;
        ivec2 i = ivec2(floor(q));
        vec2 f = q - vec2(i);
        float y0 = H(i), y3 = H(i + ivec2(1, 1));
        float y = f.x >= f.y ? y0 + (H(i + ivec2(1, 0)) - y0) * f.x + (y3 - H(i + ivec2(1, 0))) * f.y
                             : y0 + (H(i + ivec2(0, 1)) - y0) * f.y + (y3 - H(i + ivec2(0, 1))) * f.x;
        int v = gl_VertexID % 6, s = gl_VertexID / 6;
        vec2 e = vec2((v == 1 || v == 2 || v == 4) ? 1. : 0., (v == 2 || v == 4 || v == 5) ? 1. : 0.);
        float an = a * 6.283 + float(s) * 1.047;
        vec2 dr = vec2(cos(an), sin(an));
        float w = .2 + .16 * b;
        vec2 off = dr * (e.x - .5) * w * 2.;
        float sw = e.y * h * .22 * sin(uTimeV * 1.7 + g.x * .35 + g.y * .27);
        vec2 m = g + off + vec2(sw, sw * .6) + vec2(b - .5, c - .5) * e.y * h * .5;
        vP = vec3(m.x, y + e.y * h - .02, -m.y);
        vN = vec3(0, 1, 0);
        vUV = e * vec2(1., 1.) + vec2(floor(c * 4.), 0.);
        vec3 gc = texture(uGroundV, (g + 2048.) / 4096.).rgb;
        vCol = gc * mix(.62, 1.32, e.y) * (.8 + .45 * b) * (cl == 2 ? vec3(1.12, 1.04, .86) : kc);
        vK = c;
        gl_Position = uVP * vec4(vP, 1);
    })GLSL";
static const char* GRA_FS = R"GLSL(
    in vec3 vP;
    in vec3 vN;
    in vec2 vUV;
    in vec3 vCol;
    flat in float vK;
    layout(location = 0) out vec4 oC;
    void main() {
        float x = vUV.x * 7., i = floor(x), f = fract(x) - .5;
        float r = h21(vec2(i, floor(vK * 31.)));
        float top = .45 + .55 * r;
        float w = .42 * (1. - vUV.y / top);
        float lean = (r - .5) * .9 * vUV.y;
        float a = w - abs(f - lean * .6);
        float e = fwidth(x);
        if (vUV.y > top) discard;
        float al = clamp(a / max(e, .02) + .5, 0., 1.);
        if (al < .2) discard;
        vec3 o = shade(vP, normalize(vec3((r - .5) * .5, 1., (vK - .5) * .5)), normalize(uEye - vP), vCol, .05, .02,
                       .55 + .45 * vUV.y, .4);
        oC = vec4(finish(o, vP), al);
    })GLSL";

// ---------------------------------------------------------------- far trees: camera-facing quads baked from the 3D
// models
static const char* IMP_VS = R"GLSL(
    layout(location = 5) in vec4 iA;
    layout(location = 6) in vec4 iB;
    uniform mat4 uVP;
    uniform vec3 uEyeV, uCamF;
    uniform vec2 uLod, uBox;
    uniform float uLayer;
    uniform int uOrtho;  // uBox: half size, centre height of the baked view
    out vec3 vP;
    out vec3 vT;
    flat out vec3 vR;
    flat out vec3 vU;
    flat out vec3 vF;
    flat out float vI;
    void main() {
        vec2 q = vec2(float(gl_VertexID & 1) * 2. - 1., float(gl_VertexID >> 1) * 2. - 1.);
        vec3 c = iA.xyz + vec3(0, uBox.y * iA.w, 0);
        vec3 F = uOrtho == 1 ? -uCamF : normalize(uEyeV - c);
        float d = distance(iA.xyz, uEyeV) * (.92 + .16 * fract(iA.x * .37 + iA.z * .71));
        vec3 R = normalize(cross(vec3(0, 1, 0), abs(F.y) > .999 ? vec3(0, 0, 1) : F)), U = cross(F, R);
        float el = asin(clamp(F.y, -1., 1.)) / 1.5707963;
        float fr = clamp(floor(max(el, 0.) * 3. + fract(iA.x * .53 + iA.z * .29) * .999), 0., 3.);
        float r = uBox.x * iA.w;
        vP = c + (R * q.x + U * q.y) * r + F * r * .25;
        vT = vec3((fract(iB.x * 3.) > .5 ? -q.x : q.x) * .5 + .5, q.y * .5 + .5, uLayer + fr);
        vR = fract(iB.x * 3.) > .5 ? -R : R;
        vU = U;
        vF = F;
        vI = iB.y;
        gl_Position = uVP * vec4(vP, 1);
        if (d < uLod.x || d >= uLod.y) gl_Position = vec4(2, 2, 2, 1);
    })GLSL";
static const char* IMP_FS = R"GLSL(
    in vec3 vP;
    in vec3 vT;
    flat in vec3 vR;
    flat in vec3 vU;
    flat in vec3 vF;
    flat in float vI;
    uniform sampler2DArray uImpA, uImpN;
    layout(location = 0) out vec4 oC;
    void main() {
        vec4 t = texture(uImpA, vT);
        if (t.a < .35) discard;
        vec3 n = texture(uImpN, vT).xyz * 2. - 1.;
        vec3 N = normalize(vR * n.x + vU * n.y + vF * max(n.z, .05));
        vec3 V = normalize(uEye - vP);
        vec3 alb = t.rgb * t.rgb * mix(vec3(1.12, 1., .8), vec3(.86, .98, .92), vI) * (.84 + .32 * fract(vI * 13.7));
        vec3 o = shade(vP, N, V, alb, .05, .02, .9, .35);
        if (uMode == 1) {
            float q = dot(o, vec3(.33));
            o = mix(o, vec3(q), .75);
        }
        oC = vec4(finish(o, vP), sat((t.a - .35) * 3. + .35));
    })GLSL";

// ---------------------------------------------------------------- depth-only versions
static const char* SHA_VS = R"GLSL(
    layout(location = 0) in vec3 aP;
    layout(location = 2) in uint aM;
    layout(location = 3) in vec2 aUV;
    layout(location = 4) in vec4 aC;
    uniform mat4 uVP;
    out vec2 vUV;
    flat out int vM;
    flat out float vA;
#ifdef INST
    layout(location = 5) in vec4 iA;
    layout(location = 6) in vec4 iB;
    uniform vec2 uLod;
    uniform vec3 uEyeV;
    uniform int uKind;
#endif
    void main() {
        vec3 p = aP;
        vUV = aUV;
        vM = int(aM);
        vA = aC.a * 255.;
#ifdef INST
        float c = cos(iB.x), s = sin(iB.x);
        vec3 l = p * iA.w;
        vec3 w = vec3(c, 0, -s) * l.x + vec3(0, l.y, 0) + vec3(s, 0, c) * l.z;
        if (uKind == 1) w.y -= (iB.z * w.x + iB.w * w.z);
        if (uKind == 2) w.y += iB.z * l.x / (4.6 * iA.w);
        p = iA.xyz + w;
        float d = distance(iA.xyz, uEyeV) * (.92 + .16 * fract(iA.x * .37 + iA.z * .71));
        if (d < uLod.x || d >= uLod.y) {
            gl_Position = vec4(2, 2, 2, 1);
            return;
        }
#endif
        gl_Position = uVP * vec4(p, 1);
    })GLSL";
static const char* SHA_FS = R"GLSL(
    in vec2 vUV;
    flat in int vM;
    flat in float vA;
    uniform sampler2DArray uLeaf;
    void main() {
        if (vM == 44 && texture(uLeaf, vec3(vUV, floor(vA + .5))).a < .4) discard;
        if (vM == 37 && vA > 100. && abs(fract(vUV.x / .115) - .5) > .12 && vUV.y < .93) discard;
        if (vM == 45) discard;
    })GLSL";
static const char* SHI_FS = R"GLSL(
    in vec3 vP;
    in vec3 vT;
    flat in vec3 vR;
    flat in vec3 vU;
    flat in vec3 vF;
    flat in float vI;
    uniform sampler2DArray uImpA;
    void main() {
        if (texture(uImpA, vT).a < .4) discard;
    })GLSL";

// ---------------------------------------------------------------- sky, wires, lamp glow, street names, interface
static const char* SKY_VS = R"GLSL(
    out vec2 vQ;
    void main() {
        vQ = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2)) * 2. - 1.;
        gl_Position = vec4(vQ, 1., 1.);
    })GLSL";
static const char* SKY_FS = R"GLSL(
    in vec2 vQ;
    uniform mat4 uInv;
    layout(location = 0) out vec4 oC;
    void main() {
        vec4 a = uInv * vec4(vQ, 1, 1), e = uInv * vec4(vQ, -1, 1);
        vec3 d = normalize(a.xyz / a.w - e.xyz / e.w);
        vec3 c = sky(d);
        float s = dot(d, uSun);
        if (d.y > .0 && uCloud > 0.) {
            vec2 p = d.xz / (d.y + .16);
            vec2 w = vec2(uTime * .0011, uTime * .0004);
            float n = texture(uNoise, p * .07 + w).r * .62 + texture(uNoise, p * .19 + w * 1.7 + .3).g * .26 +
                      texture(uNoise, p * .55 + w * 2.6).r * .12;
            vec2 ls = normalize(uSun.xz + 1e-4) * .028;
            float n2 = texture(uNoise, (p * .07 + w) + ls).r * .62 +
                       texture(uNoise, (p * .19 + w * 1.7 + .3) + ls * 2.).g * .26 +
                       texture(uNoise, p * .55 + w * 2.6).r * .12;
            float k = ss(.62 - .2 * uCloud, .8 - .16 * uCloud, n) * ss(.02, .2, d.y);
            float lit = sat(.62 + (n - n2) * 4.5);
            vec3 cc = uAmbSky * 1.05 + uSunCol * (.09 + .2 * lit) * (1. + .9 * pow(max(s, 0.), 6.));
            c = mix(c, cc, k * .86);
            c += uSunCol * ss(.999972, .999988, s) * 40. * (1. - k);
        } else c += uSunCol * ss(.999972, .999988, s) * 40. * step(0., d.y);
        if (uNight > .2 && d.y > .02) {
            vec2 u = vec2(atan(d.x, d.z) * 190., d.y * 230.), q = floor(u);
            float dot0 = ss(.3, .04, length(fract(u) - .5));  // small and round
            c += vec3(.9, .95, 1.) * step(.9945, h21(q)) * dot0 * (.04 + .4 * h21(q + 3.)) * uNight * ss(.02, .3, d.y);
        }
        oC = vec4(tone(c * uExposure) + (h21(gl_FragCoord.xy) - .5) / 255., 1);
    })GLSL";
static const char* WIRE_VS = R"GLSL(
    layout(location = 0) in vec3 aP;
    uniform mat4 uVP;
    out vec3 vP;
    void main() {
        vP = aP;
        gl_Position = uVP * vec4(aP, 1);
    })GLSL";
static const char* WIRE_FS = R"GLSL(
    in vec3 vP;
    uniform float uPix;
    layout(location = 0) out vec4 oC;
    void main() {
        float d = distance(vP, uEye), w = .022 / (d * uPix);
        oC = vec4(finish(vec3(.03) * uAmbSky + vec3(.004), vP), clamp(w, .08, 1.) * ss(900., 500., d));
    })GLSL";
static const char* GLOW_VS = R"GLSL(
    layout(location = 5) in vec4 iA;
    layout(location = 6) in vec4 iB;
    uniform mat4 uVP;
    uniform vec3 uEyeV, uHead;
    uniform float uSize;
    out vec2 vQ;
    out vec3 vP;
    void main() {
        vec2 q = vec2(float(gl_VertexID & 1) * 2. - 1., float(gl_VertexID >> 1) * 2. - 1.);
        float c = cos(iB.x), s = sin(iB.x);
        vec3 p = iA.xyz + vec3(c, 0, -s) * uHead.x + vec3(0, uHead.y, 0);
        vec3 F = normalize(uEyeV - p), R = normalize(cross(vec3(0, 1, 0), F)), U = cross(F, R);
        float z = uSize * (1. + distance(p, uEyeV) * .0022);
        vP = p + F * .5 + (R * q.x + U * q.y) * z;
        vQ = q;
        gl_Position = uVP * vec4(vP, 1);
    })GLSL";
static const char* GLOW_FS = R"GLSL(
    in vec2 vQ;
    in vec3 vP;
    layout(location = 0) out vec4 oC;
    void main() {
        float r = length(vQ);
        float a = pow(max(0., 1. - r), 2.6) * .55 + pow(max(0., 1. - r * 3.2), 1.5) * .9;
        oC = vec4(vec3(1., .72, .42) * a * uNight * exp(-distance(vP, uEye) * uFog), 1.);
    })GLSL";
static const char* GTXT_VS = R"GLSL(
    layout(location = 0) in vec3 aP;
    layout(location = 1) in vec2 aT;
    uniform mat4 uVP;
    out vec2 vT;
    out vec3 vP;
    void main() {
        vT = aT;
        vP = aP;
        gl_Position = uVP * vec4(aP, 1);
    })GLSL";
static const char* GTXT_FS = R"GLSL(
    in vec2 vT;
    in vec3 vP;
    uniform sampler2D uFont;
    uniform float uFade;
    layout(location = 0) out vec4 oC;
    void main() {
        float d = texture(uFont, vT).r, w = max(fwidth(d) * .75, .004);
        float a = ss(.5 - w, .5 + w, d), o = ss(.5 - .24 - w, .5 - .24 + w, d);
        float r = distance(vP, uEye);
        float k = uFade * ss(1500., 900., r);
        if (o * k < .02) discard;
        oC = vec4(mix(vec3(.08, .1, .11), vec3(1), a), max(a, o * .72) * k);
    })GLSL";
static const char* UI_VS = R"GLSL(
    layout(location = 0) in vec2 aP;
    layout(location = 1) in vec2 aT;
    layout(location = 2) in vec4 aC;
    layout(location = 3) in vec4 aK;
    uniform vec2 uRes;
    out vec2 vT;
    out vec4 vC;
    flat out vec4 vK;
    void main() {
        vT = aT;
        vC = aC;
        vK = aK;
        gl_Position = vec4(aP.x / uRes.x * 2. - 1., 1. - aP.y / uRes.y * 2., 0, 1);
    })GLSL";
static const char* UI_FS = R"GLSL(
    float ss(float a, float b, float x) {
        float t = clamp((x - a) / (b - a), 0., 1.);
        return t * t * (3. - 2. * t);
    }
    in vec2 vT;
    in vec4 vC;
    flat in vec4 vK;
    uniform sampler2D uFont, uMini;
    layout(location = 0) out vec4 oC;  // vK.x: 0 box, 1 text, 2 minimap, 3 ring
    void main() {
        if (vK.x < .5) {
            vec2 h = vK.yz * .5;
            vec2 q = abs(vT - h) - h + vK.w;
            float d = length(max(q, 0.)) + min(max(q.x, q.y), 0.) - vK.w;
            oC = vec4(vC.rgb, vC.a * clamp(.5 - d, 0., 1.));
        } else if (vK.x < 1.5) {
            vec2 gx = dFdx(vT) * .25, gy = dFdy(vT) * .25;
            float a = 0., d = 0.;
            for (int i = 0; i < 4; i++) {
                vec2 q = vT + gx * ((i & 1) == 0 ? -1. : 1.) + gy * ((i & 2) == 0 ? -1. : 1.);
                float e = textureGrad(uFont, q, gx, gy).r;
                d += e * .25;
                float z = length(gx + gy) * float(textureSize(uFont, 0).x) * .085 + .004;
                a += ss(.49 - z, .49 + z, e) * .25;
            }
            float w = max(fwidth(d) * .7, .004);
            if (vK.y > 0.) {
                float o = ss(.5 - vK.y - w, .5 - vK.y + w, d);
                oC = vec4(mix(vec3(.04, .06, .07), vC.rgb, a), vC.a * max(a, o * .8));
            } else oC = vec4(vC.rgb, vC.a * a);
        } else if (vK.x < 2.5) {
            vec4 m = texture(uMini, vT);
            vec2 q = gl_FragCoord.xy - vK.yz;
            float r = length(q);
            m.rgb = mix(vec3(.13, .16, .17), m.rgb, m.a);
            oC = vec4(m.rgb, vC.a * clamp(vK.w - r + .5, 0., 1.));
        } else {
            vec2 q = vT;
            float r = length(q);
            oC = vec4(vC.rgb, vC.a * clamp(vK.y - r + .5, 0., 1.) * clamp(r - vK.z + .5, 0., 1.));
        }
    })GLSL";

}  // namespace glsl
}  // namespace vv
