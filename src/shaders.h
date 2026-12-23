// GLSL for the model itself. Written for OpenGL 3.3 core and WebGL 2 alike; gpu.cpp puts the version line in front.
//
// Direct3D sits under WebGL on Windows and does not like picture reads that need neighbouring pixels inside loops or
// branches: such places use textureLod or textureGrad.
#pragma once
namespace vv {
namespace glsl {

// ---------------------------------------------------------------- shared: light on a surface
// Colours leave these shaders as light, not yet as screen colours: post.cpp adds haze, exposure and the tone curve.
// The second output carries what the later passes need: which way the surface faces, and how much of its light comes
// from the sky and from the sun.
inline const char* const COMMON = R"GLSL(
#define PI 3.14159265
    uniform vec3 uEye, uSun, uSunCol, uSH[9], uWallE, uProbeC;
    uniform float uTime, uNight, uFrame, uProbeOn;
    uniform mat4 uShM[5];
    uniform float uMove;  // 1 while cars drive nearby
    uniform vec4 uShTexel;
    uniform sampler2DArrayShadow uShadow;
    uniform sampler2DArray uShadowZ;
    uniform sampler2D uNoise, uAux, uGndH, uBounce, uCloudSh, uEnv;  // uAux: street-lamp light, -, building provenance
    uniform sampler3D uSeen;
    uniform samplerCube uProbe;
    uniform int uMode;
    vec3 gFace;           // the plain surface normal, without texture relief
    float gSky, gDirect;  // shares of sky light and of sunlight in the result
    float gSunlit;        // how much of the sun reaches the point
    vec3 gLight;          // sky light arriving there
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
    float lum(vec3 c) { return dot(c, vec3(.2126, .7152, .0722)); }
    float grain() {  // even noise over the screen, another pattern in every frame
        return fract(52.9829189 * fract(dot(gl_FragCoord.xy + 5.588238 * uFrame, vec2(.06711056, .00583715))));
    }
    vec3 lin(vec3 c) { return c * (c * (c * .305306011 + .682171111) + .012522878); }
    vec2 mapUV(vec3 P) { return (vec2(P.x, -P.z) + 2048.) / 4096.; }

    // ---- sunlight
    float litAt(vec3 s, float layer) { return textureGrad(uShadow, vec4(s.xy, layer, s.z), vec2(0), vec2(0)); }
    float fixedShade(vec3 P) {
        float nl = dot(gFace, uSun);
        vec3 s = vec3(0);
        int c = 4;
        float edge = .985 - .06 * grain();
        for (int i = 0; i < 4; i++) {
            s = (uShM[i] * vec4(P, 1.)).xyz;
            if (max(abs(s.x), abs(s.y)) < edge) {
                c = i;
                break;
            }
        }
        if (c > 3) return 1.;
        float texel = c == 0 ? uShTexel.x : c == 1 ? uShTexel.y : c == 2 ? uShTexel.z : uShTexel.w, layer = float(c);
        vec3 q = P + gFace * texel * (1.1 + 1.6 * (1. - sat(nl))) + uSun * texel * .6;
        s = (uShM[c] * vec4(q, 1.)).xyz * .5 + .5;
        if (s.z >= 1.) return 1.;
        float size = float(textureSize(uShadowZ, 0).x), a = grain() * 2. * PI, r = 1.5;
        vec2 R = vec2(cos(a), sin(a));
#ifdef SOFT
        if (c < 2) {  // how far above is what casts the shadow? The sun is a disc: the farther, the softer.
            float zscale = 1. / length(vec3(uShM[c][0][2], uShM[c][1][2], uShM[c][2][2])) * 2.;
            float look = clamp(.35 / texel, 2., 14.), sum = 0., n = 0.;
            for (int i = 0; i < 8; i++) {
                float f = float(i), t = f * 2.399963, l = sqrt((f + .5) / 8.) * look;
                vec2 o = vec2(cos(t), sin(t)) * l;
                float z = textureLod(uShadowZ,
                                     vec3(s.xy + vec2(o.x * R.x - o.y * R.y, o.x * R.y + o.y * R.x) / size, layer), 0.)
                              .r;
                if (z < s.z - .0004) {
                    sum += z;
                    n += 1.;
                }
            }
            if (n < .5) return 1.;
            r = clamp((s.z - sum / n) * zscale * .0085 / texel, 1.1, look);
        }
#endif
        float v = 0.;
        const int TAPS =
#ifdef SOFT
            12;
#else
            5;
#endif
        for (int i = 0; i < TAPS; i++) {
            float f = float(i), t = f * 2.399963, l = sqrt((f + .5) / float(TAPS)) * r;
            vec2 o = vec2(cos(t), sin(t)) * l;
            v += litAt(vec3(s.xy + vec2(o.x * R.x - o.y * R.y, o.x * R.y + o.y * R.x) / size, s.z), layer);
        }
        return v / float(TAPS);
    }
    float sunlit(vec3 P) {
        float v = fixedShade(P);
#ifdef SOFT
        if (uMove > .5 && v > .01) {  // shadows of the cars on the road
            vec3 s = (uShM[4] * vec4(P + gFace * .03 + uSun * .03, 1.)).xyz;
            if (max(abs(s.x), abs(s.y)) < .97) {
                float size = float(textureSize(uShadowZ, 0).x), a = grain() * 2. * PI, m = 0.;
                vec2 R = vec2(cos(a), sin(a)) * 2.2 / size;
                s = s * .5 + .5;
                for (int i = 0; i < 5; i++) {
                    float t = float(i) * 2.399963, l = sqrt((float(i) + .5) / 5.);
                    vec2 o = vec2(cos(t), sin(t)) * l;
                    m += litAt(vec3(s.xy + vec2(o.x * R.x - o.y * R.y, o.x * R.y + o.y * R.x), s.z), 4.);
                }
                v *= m / 5.;
            }
        }
#endif
        return v;
    }
    float cloudShade(vec3 P) {
        vec3 q = P - uSun * ((P.y - 60.) / max(uSun.y, .09));
        return textureLod(uCloudSh, q.xz / 6400. + .5, 0.).r;
    }

    // ---- sky light: the open sky, what houses and trees leave of it, and light thrown back by the ground
    vec3 skyE(vec3 n) {
        return max(vec3(0), uSH[0] + uSH[1] * n.y + uSH[2] * n.z + uSH[3] * n.x + uSH[4] * (n.x * n.y) +
                                uSH[5] * (n.y * n.z) + uSH[6] * (3. * n.z * n.z - 1.) + uSH[7] * (n.x * n.z) +
                                uSH[8] * (n.x * n.x - n.y * n.y));
    }
    float overGround(vec3 P) { return P.y - textureLod(uGndH, mapUV(P), 0.).r; }
    float openness(vec3 P, vec3 N) {  // share of the sky light that reaches a surface with this normal
        vec3 q = P + gFace * 3.;
        float h = max(overGround(q) - .5, 0.), k = 7. * pow(min(h / 33.5, 1.), .5263);
        vec3 along = vec3(-gFace.z, 0., gFace.x) * 1.4;  // three spots along a wall: the cells of the map stay unseen
        float z = (k + .5) / 8.;
        vec4 v = (textureLod(uSeen, vec3(mapUV(q), z), 0.) + textureLod(uSeen, vec3(mapUV(q + along), z), 0.) +
                  textureLod(uSeen, vec3(mapUV(q - along), z), 0.)) /
                 3.;
        v += vec4(.45, .5, .5, 1.) * .06 * sat(1. - v.a * 8.);  // next to nothing known: assume a street
        v.rgb /= max(v.a, .004);
        float side = sat(v.r + 1.5708 * dot((v.gb - .5) / 1.5, vec2(N.x, -N.z))), up = pow(sat(v.r), .38), u = sat(N.y);
        return mix(mix(side, up, u * u), 1., ss(20., 60., h));
    }
    vec3 bounced(vec3 P, vec3 N) {
        vec3 q = P + N * vec3(6., 0., 6.), along = vec3(-gFace.z, 0., gFace.x);
        float h = max(overGround(P), 0.);
        float l = 1.3 + log2(1. + h * .35);
        // spread along the wall, so that the cells of the map do not show on it
        vec4 b = (textureLod(uBounce, mapUV(q + along * 3.6), l) + textureLod(uBounce, mapUV(q + along * 1.2), l) +
                  textureLod(uBounce, mapUV(q - along * 1.2), l) + textureLod(uBounce, mapUV(q - along * 3.6), l)) *
                 .25;
        b += textureLod(uBounce, mapUV(q), l + 2.) * sat(1. - b.a * 2.5);  // between houses: ask farther around
        return b.rgb / max(b.a, .004) * (.5 - .5 * N.y);
    }
    vec3 ambient(vec3 P, vec3 N, float open) {
        return skyE(N) * open + uWallE * (1. - open) * (.65 + .35 * sat(N.y)) + bounced(P, N);
    }
    vec3 lampLight(vec3 P, vec3 N) {
        if (uNight < .01) return vec3(0);
        float a = textureLod(uAux, mapUV(P), 0.).r;
        return vec3(1., .62, .31) * a * uNight * .15 * ss(12., 3.5, overGround(P)) * (.45 + .55 * sat(N.y * .7 + .3));
    }

    // ---- mirrored surroundings
    vec3 mirrored(vec3 P, vec3 R, float rough) {
        vec2 uv = vec2(fract(atan(R.x, -R.z) / (2. * PI)), asin(clamp(R.y, -1., 1.)) / PI + .5);
        vec3 far = textureLod(uEnv, uv, rough * 6.).rgb;
#ifdef PROBE
        if (uProbeOn > 0.) {  // picture of the surroundings taken from the eye, moved to where the ray would meet them
            vec3 d = P + R * 24. - uProbeC;
            far = mix(far, textureLod(uProbe, d, rough * 5.).rgb, uProbeOn);
        }
#endif
        return far;
    }

    vec3 shade(vec3 P, vec3 N, vec3 V, vec3 alb, float gloss, float f0, float ao, float trans) {
        float nl = dot(N, uSun), nv = max(dot(N, V), 1e-3), open = openness(P, N), face = dot(gFace, uSun);
        float a = clamp(sqrt(2. / (exp2(1. + 10. * gloss) + 2.)), .012, 1.), rough = sqrt(a);
        vec3 S = vec3(0);
        gSunlit = 0.;
        if (uSunCol.g > .0004 && (face > 0. || trans > 0.)) {
            gSunlit = sunlit(P) * cloudShade(P);
            vec3 L = uSunCol * gSunlit;
            S = alb * L * max(nl, 0.);
            if (trans > 0.) {  // leaves and grass glow when the sun is behind them
                float back = pow(sat(dot(-V, uSun)), 3.);
                S += alb * vec3(1.25, 1.3, .5) * L * trans * (max(-nl, 0.) * .6 + .3 * max(nl, 0.) + back * .9);
                // and some of it wanders on from leaf to leaf into the shade of the crown
                S += alb * vec3(1.1, 1.25, .4) * uSunCol * cloudShade(P) * step(1.05, trans) * ao * .085;
            }
            if (nl > 0.) {
                vec3 H = normalize(V + uSun);
                float nh = max(dot(N, H), 0.), k = nh * nh * (a * a - 1.) + 1., D = a * a / max(PI * k * k, 1e-6),
                      vis = .25 / mix(nl * nv, 1., .5 * a + .1), F = f0 + (1. - f0) * pow(1. - max(dot(V, H), 0.), 5.);
                S += L * min(PI * D * vis * F, 60.) * nl;
            }
        }
        if (trans > 0.) open = open * .5 + .5;  // light comes through the leaves from all sides
        gLight = ambient(P, N, open);
        vec3 A = alb * gLight * ao;
        // mirror image of the surroundings, weaker where they are hidden
        vec4 r4 = rough * vec4(-1, -.0275, -.572, .022) + vec4(1, .0425, 1.04, -.04);
        float a4 = min(r4.x * r4.x, exp2(-9.28 * nv)) * r4.x + r4.y;
        vec2 ab = vec2(-1.04, 1.04) * a4 + r4.zw;
        vec3 R = reflect(-V, N);
        float so = sat(pow(nv + ao, exp2(-16. * rough - 1.)) - 1. + ao) * mix(1., open, ss(.15, .5, rough));
        vec3 M = mirrored(P, R, rough) * (f0 * ab.x + ab.y * sat(50. * f0)) * so;
        vec3 X = alb * lampLight(P, N), c = S + A + M + X;
        float t = max(lum(c), 1e-5);
        gSky = lum(A + M) / t;
        gDirect = lum(S) / t;
        return c;
    }
    vec2 octa(vec3 n) {
        n /= abs(n.x) + abs(n.y) + abs(n.z);
        vec2 o = n.y >= 0. ? n.xz : (1. - abs(n.zx)) * vec2(n.x >= 0. ? 1. : -1., n.z >= 0. ? 1. : -1.);
        return o * .5 + .5;
    }
    layout(location = 0) out vec4 oC;
#ifndef ONE
    layout(location = 1) out vec4 oG;
#endif
    void put(vec3 c, vec3 N) {
        oC = vec4(min(c, vec3(4000.)), 1);
#ifndef ONE
        oG = vec4(octa(N), gSky, gDirect);
#endif
    }
)GLSL";

// ---------------------------------------------------------------- buildings, streets, props (static or instanced)
inline const char* const OBJ_VS = R"GLSL(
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
inline const char* const OBJ_FS = R"GLSL(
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
    uniform float uTexM[TEXN], uRelief[TEXN];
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
    bool is(int a, int b) { return vM == a || vM == b; }
    void main() {
        vec3 P = vP, N = normalize(vN), V = normalize(uEye - P);
        vec3 dp1 = dFdx(P), dp2 = dFdy(P);
        vec2 d1 = dFdx(vUV), d2 = dFdy(vUV);
        vec2 fw = abs(d1) + abs(d2);
        float eye = distance(P, uEye);
        vec3 flat_ = cross(dp1, dp2);  // sheets seen from behind face the viewer
        if (vM != 20 && dot(flat_, V) * dot(flat_, N) < 0. && dot(N, V) < 0.) N = -N;
        gFace = dot(N, V) < 0. ? -N : N;
        gSky = 0.;
        gDirect = 0.;
        vec3 col = lin(vC.rgb);
        float a8 = floor(vC.a * 255. + .5), rb = floor(vC.b * 255. + .5) / 255., gloss = .1, f0 = .04, ao = 1.,
              alpha = 1., trans = 0.;
        vec3 alb = col, emi = vec3(0);
        // panes: how much of the pixel is glass, what the room behind it returns of sky light and sunlight, its lamps,
        // the way the pane faces and how blurred it mirrors
        float pane = 0., blur = .03;
        vec3 inSky = vec3(0), inSun = vec3(0), inLamp = vec3(0), G = N;
        // directions in which the texture coordinates grow
        vec3 p2 = cross(dp2, N), p1 = cross(N, dp1), T = p2 * d1.x + p1 * d2.x, B = p2 * d1.y + p1 * d2.y;
        float inv = inversesqrt(max(max(dot(T, T), dot(B, B)), 1e-14));
        bool framed = dot(T, T) > 1e-12;
        if (vM < TEXN) {
            float m1 = 1. / uTexM[vM], layer = float(vM);
            vec2 uv = vUV * m1, gx = d1 * m1, gy = d2 * m1;
            float dug = 0.;  // how deep the seen point lies in the relief, 0..1
#ifdef RELIEF
            float deep = uRelief[vM] * m1;
            if (framed && uRelief[vM] > .007 && eye < 26.) {  // follow the view ray down into the relief
                vec3 q = vec3(dot(V, T * inv), dot(V, B * inv), max(dot(V, N), .2));
                vec2 along = -q.xy / q.z * deep * ss(26., 16., eye);
                float n = mix(15., 7., q.z), h = 1., was = 1., got = 1.;
                vec2 at = uv, before = uv;
                for (int i = 0; i < 16; i++) {
                    got = textureGrad(uAlb, vec3(at, layer), gx, gy).a;
                    if (got >= h || float(i) > n) break;
                    was = got - h;
                    before = at;
                    h -= 1. / n;
                    at += along / n;
                }
                float over = got - h, k = sat(over / max(over - was, 1e-4));
                uv = mix(at, before, k);
                dug = 1. - got;
            }
#endif
            vec4 t = textureGrad(uAlb, vec3(uv, layer), gx, gy), b = textureGrad(uNrm, vec3(uv, layer), gx, gy);
            float n1 = textureLod(uNoise, vUV * .013, 0.).r, n2 = textureLod(uNoise, vUV * .047 + .3, 0.).g,
                  n3 = textureLod(uNoise, vUV * .19 + .71, 0.).r;
            bool upright = abs(vN.y) < .35;
            if (vM == 0 || vM == 4 || is(13, 14) || is(15, 16) || is(17, 21)) {
                // a turned copy in patches breaks up the repeats
                vec2 u2 = vec2(uv.y, -uv.x) * .87 + .37, x2 = vec2(gx.y, -gx.x) * .87, y2 = vec2(gy.y, -gy.x) * .87;
                float k = ss(.4, .6, textureLod(uNoise, vUV * .11, 0.).g);
                vec4 t2 = textureGrad(uAlb, vec3(u2, layer), x2, y2), b2 = textureGrad(uNrm, vec3(u2, layer), x2, y2);
                b2.xy = vec2(1. - b2.y, b2.x);
                t = mix(t, t2, k);
                b = mix(b, b2, k);
            }
            alb = t.rgb * col;
            gloss = b.a;
            ao = b.b;
            float hollow = 1. - t.a;
            if (vM >= 4 && vM <= 7 || is(14, 21) || vM == 17)
                alb *= mix(1., .7 + .6 * (n1 * .6 + n2 * .4), vM == 4 ? .45 : 1.);
            if (vM == 5 || vM == 6) {  // dust, moss and grass live in the joints
                float w = ss(.45, .75, hollow) * ss(.42, .66, n2 * .6 + n3 * .4);
                alb = mix(alb, vec3(.085, .085, .04), w * .42);
                alb *= mix(vec3(1), vec3(.86, .82, .76), ss(.55, .8, n3) * .6);
            }
            if (vM == 12 && a8 < 200.) {  // plane trees shed their bark in flakes: cream under grey and brown
                vec2 q = vec2(vUV.x * .55, vUV.y * .26) + vec2(P.x, P.z) * .11;
                float a = textureLod(uNoise, q, 0.).r, c = textureLod(uNoise, q * 2.3 + .37, 0.).g;
                vec3 k = mix(vec3(.5, .455, .345), vec3(.3, .265, .195), ss(.46, .49, a + (c - .5) * .3));
                k = mix(k, vec3(.2, .172, .13), ss(.6, .63, c + (a - .5) * .4));
                k = mix(k, vec3(.27, .27, .17), ss(.5, .7, n1) * .35);
                alb = k * (.72 + 1.2 * lum(t.rgb));
                gloss = .18;
            }
            if (vM == 4) {  // asphalt: fine cracks, tones that change over some metres, bleached by the sun
                vec2 q = vUV + (vec2(n3, n2) - .5) * 1.6;
                float c = textureLod(uNoise, q * .021, 0.).b, w = max(fw.x, .01) * .5;
                alb *= 1. - .4 * ss(.010 + w * .1, .004, c) * ss(.52, .64, n1) * ss(45., 15., eye);
                alb *= (1.68 - .16 * ss(.72, .9, n3)) * (.95 + .1 * n1) * vec3(1.03, 1., .95);
            }
            if (vM == 2 && a8 < 250.) {  // granite slabs of the square, laid along the town's grid with fine joints
                vec2 q = vec2(dot(vUV, vec2(.957, -.29)), dot(vUV, vec2(-.29, -.957)));
                float row = floor(q.y / .62);
                q.x += h21(vec2(row, 7.)) * 1.24;
                vec2 id = vec2(floor(q.x / 1.24), row), f = vec2(fract(q.x / 1.24) * 1.24, q.y - row * .62),
                     e = min(f, vec2(1.24, .62) - f);
                float w = max(max(fw.x, fw.y), .002), j = 1. - ss(.002, .007 + w * .8, min(e.x, e.y));
                alb *= (.94 + .11 * h21(id)) * (1. - .5 * j * min(1., .011 / w));
                alb *= mix(vec3(1), vec3(.86, .84, .79), ss(.5, .78, n2 * .55 + n3 * .45) * .8);  // rain and feet
                gloss = max(gloss, .28 + .1 * h21(id + 3.));
            }
            if (vM == 3) {  // clay tiles: no two alike, lichen on the old ones
                vec2 cell = floor(uv * vec2(13., 8.));
                float r = h21(cell), old = ss(.42, .68, n1 * .55 + n3 * .45);
                alb *= mix(1., .72 + .56 * r, ss(90., 30., eye));
                alb = mix(alb, vec3(.17, .155, .12) * (.6 + t.r * 1.5), old * (.28 + .3 * n2));
            }
            if (upright && (vM < 4 || is(10, 13) || is(22, 24))) {  // rain and splashes on walls
                float h = overGround(P + gFace * .8), y = vUV.y;
                float run = textureLod(uNoise, vec2(vUV.x * .31, y * .017), 0.).g * .6 +
                            textureLod(uNoise, vec2(vUV.x * .87 + .4, y * .031), 0.).r * .4;
                float streak = ss(.5, .74, run) * (.45 + .55 * n1), foot = ss(1.15, .0, h + (n3 - .5) * 1.1);
                alb *= mix(vec3(1), vec3(.8, .78, .73), streak * (vM == 0 ? .28 : .55));
                alb *= mix(vec3(1), vec3(.62, .6, .52), foot * (vM == 0 ? .42 : .6));
                alb *= .93 + .14 * n2;
            }
            if (vM == 21) {
                float an = a8 / 255. * PI;
                alb *= 1. + .09 * (step(.5, fract((vUV.x * cos(an) + vUV.y * sin(an)) / 11.)) * 2. - 1.);
            }
            if (vM == 20 && dot(N, V) < 0.) discard;
            if (vM == 20) {  // cut face of the model
                float y = vUV.y + 1.6 * (textureLod(uNoise, vec2(vUV.x * .004, .3), 0.).r - .5) * 6. * ss(0., -6., vUV.y);
                vec3 top = vec3(.055, .036, .022), sub = vec3(.21, .125, .06), wea = vec3(.27, .2, .13),
                     rock = vec3(.2, .19, .18), s = mix(top, sub, ss(-.5, -1.1, y));
                s = mix(s, wea, ss(-5., -10., y));
                s = mix(s, rock, ss(-16., -30., y));
                alb = s * (.55 + .9 * dot(t.rgb, vec3(.4)));
                alb *= .8 + .4 * textureLod(uNoise, vUV * vec2(.01, .06), 0.).g;
            }
            vec3 m = b.xyz * 2. - 1.;
            m.xy *= mix(1., .22, ss(-.4, -.8, vN.y));  // ceilings are smoother
            m.z = sqrt(max(0., 1. - dot(m.xy, m.xy)));
            if (framed) N = normalize(T * inv * m.x + B * inv * m.y + N * m.z);
            if (vM == 8) {
                f0 = .16;
                gloss *= .7;
            }
#ifdef INST
            if (uKind == 3) alb *= mix(vec3(1.05, .95, .8), vec3(.86, 1.04, .86), vI.x);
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
            vec3 room = mix(vec3(.02, .022, .026) * (1. + 1.5 * p.y / sz.y), vec3(.34, .33, .3), cur);
            if (framed) {  // never quite flat
                vec2 q = textureLod(uNoise, p * .11 + rnd * 3., 0.).rg - .5;
                G = normalize(N + (T * q.x + B * q.y) * inv * .035);
            }
            vec3 slats = (dk          ? vec3(.1, .105, .11)
                          : rnd > .62 ? vec3(.62, .6, .56)
                          : rnd > .3  ? vec3(.7)
                                      : vec3(.2, .115, .065)) *
                         mix(.9, .74 + .26 * ss(.0, .3, fract(p.y / .05)), sat(1.4 - fw.y * 34.));
            alb = mix(frame, slats, sh);
            gloss = .3;
            ao = .85;
            pane = 1. - max(fr, sh);
            inSky = room * .6;
            inSun = room * .1;
            inLamp = vec3(1., .6, .28) * step(fract(rnd * 7.31), .4 * uNight) * (.55 + .9 * cur) *
                     (.75 + .5 * fract(rnd * 3.7)) * .13;
        } else if (vM == 46) {  // tinted band windows
            float s = a8 * .02, w = max(fw.x, .004),
                  fr = ss(s * .5 - .035 - w, s * .5 - .035 + w, abs(mod(vUV.x, s) - s * .5));
            alb = vec3(.36, .4, .38);
            gloss = .3;
            pane = 1. - fr;
            inSky = vC.rgb * vC.rgb * .5;
            inSun = vC.rgb * vC.rgb * .16;
            inLamp = vec3(.8, .95, .62) * uNight * .03;
)GLSL"
                                  R"GLSL(
    }
    else if (vM == 34) {  // shop fronts: the view ray is followed into a room behind the glass
        float bw = max(vC.r * 4., 1.), hh = max(vC.g * 4., 1.), w = max(fw.x, .004);
        float x = mod(vUV.x, bw), e = min(x, bw - x);
        float fr = 1. - ss(.05 - w, .05 + w, e);
        if (a8 > 200.) fr = max(fr, 1. - ss(.05 - w, .05 + w, min(vUV.y, hh - vUV.y)));
        vec3 Tx = normalize((dp1 * d2.y - dp2 * d1.y) * (d1.x * d2.y - d1.y * d2.x < 0. ? -1. : 1.));
        vec3 O = vec3(vUV, 0.), D = vec3(-dot(V, Tx), -V.y, max(dot(V, N), .04));
        if (abs(D.x) < 1e-3) D.x = 1e-3;
        if (abs(D.y) < 1e-3) D.y = 1e-3;
        float left = floor(vUV.x / 6.5) * 6.5;
        vec3 hit = (vec3(D.x > 0. ? left + 6.5 : left, D.y > 0. ? hh + .3 : -.4, 4.2) - O) / D;
        float t = min(hit.x, min(hit.y, hit.z)), away = sat(w * 16.);
        vec3 q = O + D * t, room, lamp = rb < .3 ? vec3(1., .8, .56) : vec3(1., .94, .85);
        float open = step(.14, rb), on = .1 + .02 * uNight * step(.3, rb), strip = 0.;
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
        alb = open > .5
                  ? vec3(.09, .095, .1)
                  : vec3(.46, .47, .48) * mix(.87, .74 + .26 * ss(0., .4, fract(vUV.y / .11)), sat(1.4 - fw.y * 18.));
        gloss = .4;
        pane = 1. - max(fr, 1. - open);
        inSky = room * .55 * exp(-q.z * .5);
        inLamp = room * lamp * on + lamp * strip * (.3 + .1 * uNight * step(.3, rb));
    }
    else if (vM == 35) {  // distant facade, windows painted on
        vec2 c = fract(vUV), id = floor(vUV);
        float st = floor(a8 / 64.), va = fract(a8 / 64.);
        vec2 w = fw * .75 + 1e-4;
        float hw = st < .5 ? .21 : (st < 1.5 ? .26 : .36), y0 = st < 1.5 ? .31 : .27, y1 = st < 1.5 ? .76 : .84;
        float r = h21(id + va * 57.);
        vec3 Tx = normalize(vec3(N.z, 0, -N.x));
        vec2 wu = vec2(dot(P, Tx), P.y) / 4.;
        alb = textureLod(uAlb, vec3(wu, 0.), 4.).rgb * col;
        float run = textureLod(uNoise, vec2(wu.x * 1.24, wu.y * .068), 0.).g;
        alb *= mix(1., .8, ss(.5, .74, run) * .55);
        float win = ss(hw + w.x, hw - w.x, abs(c.x - .5)) * ss(y0 - w.y, y0 + w.y, c.y) * ss(y1 + w.y, y1 - w.y, c.y);
        win = mix(win, 2. * hw * (y1 - y0), sat(max(w.x, w.y) * 1.6 - .35));
        float shut = r > .55 ? ss(y1 - (r - .5) * .9 * (y1 - y0) - w.y, y1 - (r - .5) * .9 * (y1 - y0) + w.y, c.y) : 0.;
        if (st > .5 && st < 1.5) {
            float r2 = h21(vec2(id.x, va * 31.));
            if (r2 < .5) {
                float b = ss(.02 - w.y, .02 + w.y, c.y) * ss(.36 + w.y, .36 - w.y, c.y) *
                          ss(.45 + w.x, .45 - w.x, abs(c.x - .5));
                alb = mix(alb, alb * .62, b * .8);
            }
        }
        alb = mix(alb, vec3(.6, .58, .54), win * shut);
        gloss = .08;
        ao = .95;
        pane = win * (1. - shut);
        blur = .2;
        inSky = vec3(.02);
        inLamp = vec3(1., .6, .28) * step(fract(r * 7.3), .4 * uNight) * .1;
    }
    else if (vM == 36) {
        vec2 p = vUV;
        vec2 q = abs(fract(p * vec2(1.9, 1.05)) - .5);
        float g = ss(.40, .43, max(q.x, q.y));
        alb = col * (1. - .35 * g);
        gloss = .3;
        if (p.x < .06) alb *= .6;
    }
    else if (vM == 37) {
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
    }
    else if (vM == 38 || vM == 42) {  // water
        bool pool = vM == 42;
        vec2 q = vec2(P.x, -P.z);
        float t = uTime * (pool ? .35 : .8);
        vec2 fl = pool ? vec2(.02, .03) : vec2(1, 0);
        vec2 u = pool ? q : vUV;
        vec2 n1 = textureLod(uNoise, u * .11 - fl * t * .05, 0.).rg - .5,
             n2 = textureLod(uNoise, u * .31 + vec2(.3, .7) * t * .04 - fl * t * .09, 0.).gr - .5,
             n3 = textureLod(uNoise, u * .97 - fl * t * .21 + n1 * .1, 0.).rg - .5;
        vec2 k = (n1 + n2 + n3 * .5) * (pool ? .1 : .17) * ss(400., 20., eye);
        N = normalize(vec3(k.x, 1., k.y));
        alb = pool ? vec3(.08, .42, .5) * (1. + .35 * (textureLod(uNoise, q * .4 + n1 * .4 + t * .03, 0.).a))
                   : col * vec3(.62, .5, .42) * mix(.55, 1.1, textureLod(uNoise, u * .05, 0.).r);
        gloss = 1.1;
        f0 = .02;
        if (pool) emi = vec3(.02, .4, .5) * uNight * .1;
    }
    else if (vM == 39) {
        alb = vec3(.7);
        emi = vec3(1., .66, .33) * uNight * 1.6;
    }
    else if (vM == 40) {
#ifdef INST
        alb = carPaint(vI.x) * col;
#endif
        gloss = .8;
        f0 = .05;
    }
    else if (vM == 41) {
        vec2 g = abs(fract(vUV / vec2(1., 1.65)) - .5);
        float l = ss(.475, .49, max(g.x, g.y));
        alb = mix(col, vec3(.4), l * step(.5, vUV.x));
        gloss = .92;
        f0 = .05;
    }
    else if (vM == 43) {
        vec2 q0 = vUV * vec2(5.2, 3.4);
        vec2 g = floor(q0), e = abs(fract(q0) - .5);
        float q = h21(g + floor(rb * 37.)), far = sat(max(fw.x, fw.y) * 3. - .25), l = ss(.43, .47, max(e.x, e.y));
        vec3 k = q < .34   ? vec3(.05, .09, .24)
                 : q < .52 ? vec3(.2, .045, .05)
                 : q < .72 ? vec3(.26, .19, .06)
                           : vec3(.06, .16, .11);
        k = mix(k, vec3(.1, .11, .14), far);
        alb = mix(mix(k, vec3(.05, .055, .065), .72) * .8, vec3(.02), l * (1. - far));  // dark from outside by day
        gloss = .6;
        f0 = .05;
        emi = k * uNight * .3 * (1. - l);
    }
    else if (vM == 44) {  // leaves
        float leaf = floor(a8 + .5);
        vec4 t = textureGrad(uLeaf, vec3(vUV, leaf), d1, d2);
        float size = float(textureSize(uLeaf, 0).x), mip = max(0., .5 * log2(max(dot(d1, d1), dot(d2, d2)) * size * size));
        alpha = t.a * (1. + mip * .13);
        alpha = sat((alpha - .42) / max(fwidth(alpha), 1e-3) + .5);
        if (alpha < .1) discard;
        int tone = int(vC.b * 255. / 16. + .5);
        if (tone < 10)  // clipped hedges in other colours, flowers
            t.rgb = mix(t.rgb, vec3(dot(t.rgb, vec3(.3, .6, .1))), .8) * (tone == 0   ? vec3(1.9, .42, .36)
                                                                          : tone == 1 ? vec3(1.75, 1.55, .32)
                                                                          : tone == 2 ? vec3(2.1, .95, .38)
                                                                          : tone == 3 ? vec3(1.2, 1.3, 1.05)
                                                                          : tone == 4 ? vec3(4.2, 3.4, .35)
                                                                          : tone == 5 ? vec3(5.2, .75, .18)
                                                                          : tone == 6 ? vec3(.7, .95, .42)
                                                                          : tone == 7 ? vec3(5.6, .22, .2)
                                                                          : tone == 8 ? vec3(2.3, .38, .34)
                                                                                      : vec3(.86, .3, .36));
        alb = t.rgb * mix(vec3(1.16, 1.03, .8), vec3(.88, .98, .95), vC.g) * (.72 + .28 * vC.r);
        trans = 1.15;
        // the leaves of a twig do not lie flat: each patch the size of a leaf faces its own way
        vec2 lq = vUV * 11. + vC.g * 31.;
        float seen = ss(1.1, .35, max(fwidth(lq.x), fwidth(lq.y)));
        lq += textureLod(uNoise, vUV * .9 + vC.g * 5., 0.).rg * 2.6;
        vec3 q = vec3(h21(floor(lq)), h21(floor(lq) + 17.3), h21(floor(lq) + 41.9)) - .5;
        N = normalize(N + q * vec3(1.5, 1.1, 1.5) * mix(.25, 1., seen) * ss(140., 20., eye));
        gloss = .3;
        f0 = .035;
#ifdef INST
        alb *= mix(vec3(1.16, 1.02, .78), vec3(.86, .98, .92), vI.x) * (.86 + .28 * fract(vI.x * 13.7));
#endif
        ao = .28 + .72 * vC.r;
    }
    else if (vM == 45) {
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
    // see-through things are drawn as a pattern of dots that the frame blending turns into a veil
    if (alpha < .999 && alpha <= grain() * .98 + .01) discard;
    if (dot(N, V) < 0. && vM != 44) N = normalize(N - V * dot(N, V) * 1.02);
    vec3 outc = shade(P, N, V, alb, gloss, f0, ao, trans) + emi;
    if (pane > 0.) {
        vec3 g = inSky * gLight + inSun * uSunCol * max(dot(gFace, uSun), 0.) * gSunlit + inLamp +
                 mirrored(P, reflect(-V, G), blur) * (.05 + .95 * pow(1. - sat(dot(G, V)), 5.));
        outc = mix(outc, g, pane);
        gSky *= 1. - pane;
        gDirect *= 1. - pane;
    }
    if (uMode == 1) {
        ivec2 q = ivec2((vec2(P.x - vN.x * 1.3, -(P.z - vN.z * 1.3)) + 2048.) * .5);
        float pr = texelFetch(uAux, clamp(q, ivec2(0), ivec2(2047)), 0).b;
        float l = .25 + .75 * sat(lum(outc) * .7);
        vec3 k = pr > .75 ? vec3(.05, .42, .62) : pr > .25 ? vec3(.95, .42, .1) : vec3(-1);
        if (k.x >= 0. && vM != 44) outc = k * l * 1.6;
        else outc = mix(outc, vec3(lum(outc)), .75);
    }
    put(outc, N);
#endif
    })GLSL";

// ---------------------------------------------------------------- ground
inline const char* const TER_VS = R"GLSL(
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
inline const char* const TER_FS = R"GLSL(
    in vec3 vP;
    in vec3 vN;
    uniform sampler2D uGround, uClass;
    uniform sampler2DArray uAlb, uNrm;
    uniform float uTexM[TEXN];
    uniform vec3 uTexAvg[TEXN];
    vec4 smoothly(sampler2D s, vec2 p, vec2 dx, vec2 dy) {  // a rounder curve between the cells than straight lines
        p -= .5;
        vec2 i = floor(p), f = p - i, f2 = f * f, f3 = f2 * f;
        vec2 w0 = (1. - 3. * f + 3. * f2 - f3) / 6., w1 = (4. - 6. * f2 + 3. * f3) / 6., w3 = f3 / 6.,
             w2 = 1. - w0 - w1 - w3, g0 = w0 + w1, g1 = w2 + w3, h0 = (i - .5 + w1 / g0) / 2048.,
             h1 = (i + 1.5 + w3 / g1) / 2048.;
        dx /= 4096.;
        dy /= 4096.;
        return (textureGrad(s, h0, dx, dy) * g0.x + textureGrad(s, vec2(h1.x, h0.y), dx, dy) * g1.x) * g0.y +
               (textureGrad(s, vec2(h0.x, h1.y), dx, dy) * g0.x + textureGrad(s, h1, dx, dy) * g1.x) * g1.y;
    }
    void main() {
        vec3 P = vP, N = normalize(vN), V = normalize(uEye - P);
        gFace = N;
        vec2 g = vec2(P.x, -P.z), dx = dFdx(g), dy = dFdy(g);
        float dist = distance(P, uEye), near = ss(900., 60., dist);
        vec4 base = smoothly(uGround, (g + 2048.) * .5, dx, dy);
        vec3 a = textureLod(uNoise, g * .09, 0.).rgb - .5, b = textureLod(uNoise, g * .6, 0.).rgb - .5;
        // The kind of ground is looked up at two spots close by. Where they differ, the one whose relief stands higher
        // shows, so borders fray like real ones.
        vec3 tint = vec3(1), n = vec3(0, 0, 1);
        float hollow = 1., best = 0.;
        vec2 lane = g;
        int kind = 0;
        // Paving ends in a clean line, drawn from a soft mask.
        vec2 q0 = (g + 2048.) * .5 - .5, f0 = floor(q0), t0 = q0 - f0;
        ivec2 i0 = clamp(ivec2(f0), ivec2(0), ivec2(2046));
        float mask =
            mix(mix(texelFetch(uClass, i0, 0).b, texelFetch(uClass, i0 + ivec2(1, 0), 0).b, t0.x),
                mix(texelFetch(uClass, i0 + ivec2(0, 1), 0).b, texelFetch(uClass, i0 + ivec2(1, 1), 0).b, t0.x), t0.y) +
            (a.b + b.b * .5) * .03;
        float soft = max(fwidth(mask), .02), paved = ss(.47 - soft, .47 + soft, mask);
        bool hard = paved > .5;
        base.rgb = mix(base.rgb, vec3(.325, .272, .212) * (.9 + .5 * a.r + .3 * b.g), paved);  // small setts
        for (int i = 0; i < 2; i++) {
            vec2 j = i == 0 ? a.rg * 5. + b.gr * 1.6 : a.gr * 4.2 - b.rg * 2.4;
            vec2 cl = texelFetch(uClass, clamp(ivec2((g + j + 2048.) * .5), ivec2(0), ivec2(2047)), 0).rg;
            int c = hard ? 7 : int(cl.r * 255. + .5);
            if (c > 127) c -= 128;
            int l = c == 1              ? 21
                    : c == 3 || c == 10 ? 15
                    : c == 4 || c == 12 ? 16
                    : c == 5 || c == 11 ? 18
                    : c == 6            ? 17
                    : c == 7            ? 5
                                        : 14;
            bool rows = c == 4 || c == 5 || c == 8 || c == 11 || c == 12 || c == 13;
            float an = rows ? cl.g * PI : hard ? 0. : (h21(vec2(float(c), 3.)) * 6.), s = (hard ? 1.45 : 1.) / uTexM[l];
            mat2 R = mat2(cos(an), -sin(an), sin(an), cos(an));
            vec2 uv = R * g * s;
            vec4 t = textureGrad(uAlb, vec3(uv, float(l)), R * dx * s, R * dy * s),
                 m = textureGrad(uNrm, vec3(uv, float(l)), R * dx * s, R * dy * s);
            float w = max(t.a + (i == 0 ? .06 + a.b * .3 : -a.b * .3), .01);
            w *= w;
            w *= w;
            vec3 k = t.rgb / uTexAvg[l], q = m.xyz * 2. - 1.;
            q = vec3(q.xy * R, m.z);
            if (w > best) kind = c, lane = R * g;
            float x = w / (w + best);
            tint = mix(tint, k, x);
            n.xy = mix(n.xy, q.xy, x);
            hollow = mix(hollow, q.z, x);
            best = max(best, w);
        }
        float big = textureLod(uNoise, g * .0047, 0.).r * .55 + textureLod(uNoise, g * .021, 0.).g * .45;
        vec3 alb = base.rgb * mix(vec3(1), tint, .4 + .6 * near) * (.72 + .56 * big);
        if (kind == 4 || kind == 5 || kind == 8 || kind == 11 || kind == 12) {  // the plough and the drill leave
                                                                                // streaks
            float streak = textureLod(uNoise, vec2(lane.x * .0021, lane.y * .043), 0.).g +
                           textureLod(uNoise, vec2(lane.x * .004, lane.y * .13), 0.).r;
            alb *= .74 + .5 * streak * (kind == 12 ? 1.1 : 1.);
            if (kind == 8) {  // rows of vines, once they are too far away to be modelled
                float q = lane.y / 2.9, thin = fwidth(q),
                      row = mix(ss(.16, .3, abs(fract(q) - .5)), .55, ss(.35, .9, thin));
                alb = mix(alb, alb * vec3(.5, .72, .42), row * ss(260., 420., dist));
            }
        }
        if (kind == 0 || kind == 8 || kind == 9 || kind == 13)  // drier patches
            alb = mix(alb, alb * vec3(1.2, 1.02, .68), ss(.5, .72, textureLod(uNoise, g * .011 + .4, 0.).r) * .7);
#ifdef RELIEF
        if (kind == 0 || kind == 1 || kind == 2 || kind == 9)
            alb *= mix(1., .66, ss(60., 12., dist));  // shade between blades
#endif
        float worn = ss(.6, .78, textureLod(uNoise, g * .037 + .2, 0.).g) * ss(.45, .7, a.r + .5);
        if (kind == 0 || kind == 1 || kind == 2) alb = mix(alb, vec3(.13, .1, .062) * (.6 + .7 * lum(tint)), worn * .45);
        vec3 T = normalize(vec3(1, 0, 0) - N * N.x), B = cross(T, N);
        n.xy *= near;
        N = normalize(T * n.x + B * n.y + N * sqrt(max(.05, 1. - dot(n.xy, n.xy))));
        vec3 o = shade(P, N, V, alb, .06, .035, base.a * mix(1., hollow, near), 0.);
        if (uMode == 1) o = mix(o, vec3(lum(o)), .75);
        put(o, N);
    })GLSL";

// ---------------------------------------------------------------- grass around the walker: every blade is a bent
// strip, placed on the ground by the graphics card
inline const char* const GRA_VS = R"GLSL(
    uniform mat4 uVP;
    uniform vec3 uEyeV;
    uniform float uTimeV;
    uniform sampler2D uHgt, uClassV, uGroundV, uNoiseV;
    uniform int uSide, uBlades;  // plants along one edge of the field, blades per plant
    uniform vec4 uField;         // distance between plants, where the field begins and ends, width of a blade
    uniform vec4 uLook;  // where the camera looks on the map, how far behind it plants can be seen, size of a pixel
    out vec3 vP;
    out vec3 vN;
    out vec4 vCol;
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
        vec2 here = vec2(uEyeV.x, -uEyeV.z), cell = floor(here / uField.x) +
                                                    vec2(float(gl_InstanceID % uSide), float(gl_InstanceID / uSide)) -
                                                    float(uSide / 2);
        int blade = gl_VertexID / 15, v = gl_VertexID % 15;
        float a = r1(cell), b = r1(cell + 17.3), f = float(blade);
        float c = r1(cell + 41.7 + f * 3.1), e = r1(cell + 71.9 + f * 5.3), k0 = r1(cell + 7.7 + f * 1.7);
        vec2 g = (cell + vec2(a, b)) * uField.x;
        gl_Position = vec4(2, 2, 2, 1);
        vP = vec3(0);
        vN = vec3(0, 1, 0);
        vCol = vec4(0);
        float d = distance(g, here);
        if (d > uField.z || d < uField.y || dot(g - here, uLook.xy) < -uLook.z || length(g) > 1998.) return;
        vec2 o0 = (g + 2048.) * .5 - .5, o1 = floor(o0), o2 = o0 - o1;  // off the paving, the streets and the houses
        ivec2 oi = clamp(ivec2(o1), ivec2(0), ivec2(2046));
        vec2 off0 = mix(
            mix(texelFetch(uClassV, oi, 0).ba, texelFetch(uClassV, oi + ivec2(1, 0), 0).ba, o2.x),
            mix(texelFetch(uClassV, oi + ivec2(0, 1), 0).ba, texelFetch(uClassV, oi + ivec2(1, 1), 0).ba, o2.x), o2.y);
        if (off0.x > .44 || off0.y > .46) return;
        vec4 k = texelFetch(uClassV, clamp(ivec2((g + 2048.) * .5), ivec2(0), ivec2(2047)), 0);
        int cl = int(k.r * 255. + .5);
        float clump = textureLod(uNoiseV, g * .043, 0.).g, dry = textureLod(uNoiseV, g * .017 + .4, 0.).r;
        float h = cl == 0               ? .1 + .5 * clump
                  : cl == 1             ? .05 + .03 * clump
                  : cl == 2             ? .12 + .3 * clump
                  : cl == 9 || cl == 10 ? .3 + .5 * clump
                  : cl == 3             ? .22 * step(.55, clump)
                  : cl == 8 || cl == 13 ? .16
                                        : 0.;
        vec3 hue = cl == 2 ? vec3(1.2, 1.12, .92) : vec3(1);
        float wide = 1.;
        if (cl == 5 || cl == 11) {  // young crops and maize stand in rows
            float an = k.g * 3.14159265, gap = cl == 11 ? .75 : .6667;
            vec2 u = vec2(cos(an), -sin(an)), w = vec2(-u.y, u.x);
            float q = dot(g, w), row = (floor(q / gap) + .5) * gap;
            g += w * (row - q + (b - .5) * .1);
            h = cl == 11 ? 1.9 + .5 * a : .34 + .3 * a;
            hue = cl == 11 ? vec3(.8, 1.25, .62) : vec3(.9, 1.2, .75);
            wide = cl == 11 ? 7. : 3.;
        }
        h *= .55 + .75 * c;
        h *= clamp((uField.z - d) / (uField.z * .25), 0., 1.) *
             clamp((d - uField.y) / 2. + 1. - step(.01, uField.y), 0., 1.);
        if (h < .015) return;
        g += (vec2(c, e) - .5) * uField.x * (wide > 1. ? .35 : 1.5);
        vec2 q = (g + 2030.) / 5.;
        ivec2 i = ivec2(floor(q));
        vec2 z = q - vec2(i);
        float y0 = H(i), y3 = H(i + ivec2(1, 1));
        float y = z.x >= z.y ? y0 + (H(i + ivec2(1, 0)) - y0) * z.x + (y3 - H(i + ivec2(1, 0))) * z.y
                             : y0 + (H(i + ivec2(0, 1)) - y0) * z.y + (y3 - H(i + ivec2(0, 1))) * z.x;
        // two quads and a tip
        int s = v / 6, w = v % 6;
        float side = v < 12 ? ((w == 1 || w == 2 || w == 4) ? 1. : -1.) : (v == 12 ? -1. : v == 13 ? 1. : 0.);
        float t = v < 12 ? (float(s) + ((w == 2 || w == 4 || w == 5) ? 1. : 0.)) * .38 : (v == 14 ? 1. : .76);
        float an = k0 * 6.2832, bend = (.25 + .75 * e) * h * .8;
        vec2 dr = vec2(cos(an), sin(an)), across = vec2(-dr.y, dr.x);
        float gust = textureLod(uNoiseV, g * .021 - vec2(uTimeV * .06, uTimeV * .023), 0.).r - .4;
        vec2 wind = vec2(.8, .5) * (gust * .5 + .06 * sin(uTimeV * 2.3 + g.x * 1.7 + g.y * 1.3 + e * 6.)) * h;
        float reach = max(uField.w * wide * (.7 + .6 * e), d * uLook.w * .75) * (1. - .62 * t) * (v == 14 ? 0. : 1.);
        vec2 off = (dr * bend + wind) * t * t + across * side * reach;
        vP = vec3(g.x + off.x, y + h * t * (1. - .18 * t * bend / h) - .01, -(g.y + off.y));
        vec3 up = normalize(vec3(-dr.x * bend * t, h * .55, dr.y * bend * t));
        vN = normalize(up + vec3(across.x, 0, -across.y) * side * .55 + vec3(0, .5, 0));
        vec3 gc = texture(uGroundV, (g + 2048.) / 4096.).rgb;
        vec3 tint = mix(vec3(1), vec3(1.26, 1.1, .7), smoothstep(.5, .75, dry + (e - .5) * .3));
        vCol = vec4(gc * hue * tint * mix(.62, cl == 1 ? 1.25 : 1.45, t) * (.8 + .4 * c), t);
        if (cl != 1 && wide < 2. && r1(cell + 99.1) > .982 && blade == 0 && v > 11)
            vCol.rgb = a > .5 ? vec3(.75, .74, .7) : vec3(.72, .52, .04);
        gl_Position = uVP * vec4(vP, 1);
    })GLSL";
inline const char* const GRA_FS = R"GLSL(
    in vec3 vP;
    in vec3 vN;
    in vec4 vCol;
    void main() {
        vec3 N = normalize(vN), V = normalize(uEye - vP);
        gFace = vec3(0, 1, 0);
        put(shade(vP, N, V, vCol.rgb, .25, .035, .5 + .5 * vCol.a, .55), N);
    })GLSL";

// ---------------------------------------------------------------- far trees: camera-facing quads baked from the 3D
// models
inline const char* const IMP_VS = R"GLSL(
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
inline const char* const IMP_FS = R"GLSL(
    in vec3 vP;
    in vec3 vT;
    flat in vec3 vR;
    flat in vec3 vU;
    flat in vec3 vF;
    flat in float vI;
    uniform sampler2DArray uImpA, uImpN;
    void main() {
        vec4 t = texture(uImpA, vT);
        if (t.a < .3 || (t.a < .7 && t.a - .3 < grain() * .4)) discard;
        vec3 n = texture(uImpN, vT).xyz * 2. - 1.;
        vec3 N = normalize(vR * n.x + vU * n.y + vF * max(n.z, .05));
        vec3 V = normalize(uEye - vP);
        vec3 alb = t.rgb * t.rgb * mix(vec3(1.12, 1., .8), vec3(.86, .98, .92), vI) * (.84 + .32 * fract(vI * 13.7));
        gFace = normalize(mix(vF, vec3(0, 1, 0), .4));
        vec3 o = shade(vP, N, V, alb, .2, .03, .95, .6);
        if (uMode == 1) o = mix(o, vec3(lum(o)), .75);
        put(o, N);
    })GLSL";
// ---------------------------------------------------------------- depth-only versions
inline const char* const SHA_VS = R"GLSL(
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
inline const char* const SHA_FS = R"GLSL(
    in vec2 vUV;
    flat in int vM;
    flat in float vA;
    uniform sampler2DArray uLeaf;
    void main() {
        if (vM == 44 && texture(uLeaf, vec3(vUV, floor(vA + .5))).a < .4) discard;
        if (vM == 37 && vA > 100. && abs(fract(vUV.x / .115) - .5) > .12 && vUV.y < .93) discard;
        if (vM == 45) discard;
    })GLSL";
inline const char* const SHI_FS = R"GLSL(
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
// ---------------------------------------------------------------- wires, lamp glow, street names, interface
inline const char* const WIRE_VS = R"GLSL(
    layout(location = 0) in vec3 aP;
    uniform mat4 uVP;
    out vec3 vP;
    void main() {
        vP = aP;
        gl_Position = uVP * vec4(aP, 1);
    })GLSL";
inline const char* const WIRE_FS = R"GLSL(
    in vec3 vP;
    uniform vec3 uEyeV, uTint;
    uniform float uPix;
    layout(location = 0) out vec4 oC;
    void main() {
        float d = distance(vP, uEyeV), w = .022 / (d * uPix);
        oC = vec4(uTint, clamp(w, .08, 1.) * clamp((900. - d) / 400., 0., 1.));
    })GLSL";
inline const char* const GLOW_VS = R"GLSL(
    layout(location = 5) in vec4 iA;
    layout(location = 6) in vec4 iB;
    uniform mat4 uVP;
    uniform vec3 uEyeV, uHead;
    uniform float uSize, uBeam;  // uBeam: 1 seen from ahead, -1 from behind, 0 from all sides
    out vec2 vQ;
    out vec3 vP;
    flat out float vK;
    void main() {
        vec2 q = vec2(float(gl_VertexID & 1) * 2. - 1., float(gl_VertexID >> 1) * 2. - 1.);
        float c = cos(iB.x), s = sin(iB.x);
        vec3 p = iA.xyz + vec3(c, 0, -s) * uHead.x + vec3(0, uHead.y, 0) + vec3(s, 0, c) * uHead.z;
        vK = uBeam == 0. ? 1. : pow(clamp(dot(normalize(uEyeV - p), vec3(c, 0, -s)) * uBeam, 0., 1.), 1.5);
        vec3 F = normalize(uEyeV - p), R = normalize(cross(vec3(0, 1, 0), F)), U = cross(F, R);
        float z = uSize * (1. + distance(p, uEyeV) * .0022);
        vP = p + F * .5 + (R * q.x + U * q.y) * z;
        vQ = q;
        gl_Position = uVP * vec4(vP, 1);
    })GLSL";
inline const char* const GLOW_FS = R"GLSL(
    in vec2 vQ;
    in vec3 vP;
    flat in float vK;
    uniform float uNight;
    uniform vec3 uGlow;
    layout(location = 0) out vec4 oC;
    void main() {
        float r = length(vQ), a = pow(max(0., 1. - r), 2.6) * .4 + pow(max(0., 1. - r * 3.2), 1.5) * .9;
        oC = vec4(uGlow * a * uNight * .22 * vK, 1.);
    })GLSL";
inline const char* const GTXT_VS = R"GLSL(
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
inline const char* const GTXT_FS = R"GLSL(
    in vec2 vT;
    in vec3 vP;
    uniform sampler2D uFont;
    uniform float uFade, uWhite;  // uWhite: light that ends up white on the screen
    uniform vec3 uEyeV;
    float ss(float a, float b, float x) {
        float t = clamp((x - a) / (b - a), 0., 1.);
        return t * t * (3. - 2. * t);
    }
    layout(location = 0) out vec4 oC;
    void main() {
        float d = texture(uFont, vT).r, w = max(fwidth(d) * .75, .004);
        float a = ss(.5 - w, .5 + w, d), o = ss(.5 - .24 - w, .5 - .24 + w, d);
        float r = distance(vP, uEyeV);
        float k = uFade * ss(1500., 900., r);
        if (o * k < .02) discard;
        oC = vec4(mix(vec3(.02, .028, .032), vec3(1), a) * uWhite, max(a, o * .72) * k);
    })GLSL";
inline const char* const SIGN_FS = R"GLSL(
    in vec2 vT;
    in vec3 vP;
    uniform sampler2D uFont;
    uniform vec3 uEyeV, uTint;
    layout(location = 0) out vec4 oC;
    void main() {
        float d = texture(uFont, vT).r, w = max(fwidth(d) * .75, .004), r = distance(vP, uEyeV);
        float a = clamp((d - .5) / (2. * w) + .5, 0., 1.) * clamp((260. - r) / 60., 0., 1.);
        if (a < .01) discard;
        oC = vec4(uTint, a);
    })GLSL";
inline const char* const UI_VS = R"GLSL(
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
inline const char* const UI_FS = R"GLSL(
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
