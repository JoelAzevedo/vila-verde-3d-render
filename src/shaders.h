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
    uniform sampler2D uNoise, uCloudSh, uEnv;
    uniform sampler2DArray uAux, uGndH, uBounce;  // a layer for each sheet. uAux: -, height of the ground, provenance
    uniform sampler3D uSeen;                      // eight storeys for each sheet
    uniform samplerCube uProbe;                   // surroundings of the eye; alpha: how far away, 1 for the sky
    uniform sampler2D uTown;   // height of houses and ground in the middle of the model, 0.5 m a cell
    uniform sampler2D uLamps;  // the heads of the street lamps, then for every 4 or 11 m of map the four nearest
    uniform int uBeams;        // cars with their head lamps on: place and strength, direction
    uniform vec4 uBeamP[6], uBeamD[6];
    uniform int uMode;
    vec3 gFace;                                // the plain surface normal, without texture relief
    float gSky, gDirect;                       // shares of sky light and of sunlight in the result
    float gSunlit;                             // how much of the sun reaches the point
    vec3 gLight;                               // sky light arriving there
    float gMetal = 0., gCoat = 0., gFar = 0.;  // share of bare metal, clear varnish on top, distance to the eye
    bool gLeaf = false;                        // leaves lie over each other many times: they get by with fewer samples
    float gThrough = 1.;                       // of a leaf: the share of the light that others over it let through
    float sat(float x) { return clamp(x, 0., 1.); }
    float ss(float a, float b, float x) {
        float t = clamp((x - a) / (b - a), 0., 1.);
        return t * t * (3. - 2. * t);
    }  // like smoothstep, but also defined for a > b
    vec2 ss2(vec2 a, vec2 b, vec2 x) { return vec2(ss(a.x, b.x, x.x), ss(a.y, b.y, x.y)); }
    float h21(vec2 p) {
        p = fract(p * vec2(123.34, 456.21));
        p += dot(p, p + 45.32);
        return fract(p.x * p.y);
    }
    float lum(vec3 c) { return dot(c, vec3(.2126, .7152, .0722)); }
    float grain() {  // even noise over the screen, another pattern in every frame
        return fract(52.9829189 * fract(dot(gl_FragCoord.xy + 5.588238 * uFrame, vec2(.06711056, .00583715))));
    }
    bool blended(float part) {  // two models of a tree share the dots while one gives way to the other
        return part != 0. && (fract(grain() + .37) < abs(part)) == (part > 0.);
    }
    vec3 lin(vec3 c) { return c * (c * (c * .305306011 + .682171111) + .012522878); }
    vec3 mapUV(vec3 P) {
        vec4 s = broad(vec2(P.x, -P.z));
        return vec3(s.xy / SHEET_N, s.z);
    }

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
        float size = float(textureSize(uShadowZ, 0).x), r = 1.5,
#ifdef PLAIN
              a = 0.;  // no later frames smooth the dots
#else
              a = grain() * 2. * PI;
#endif
        vec2 R = vec2(cos(a), sin(a));
#ifdef SOFT
        if (c < 2 && !gLeaf) {  // how far above is what casts the shadow? The sun is a disc: the farther, the softer.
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
#if defined SOFT
            12;
#elif defined PLAIN
            8;
#else
            5;
#endif
        int n = gLeaf ? 4 : TAPS;
        for (int i = 0; i < n; i++) {
            float f = float(i), t = f * 2.399963, l = sqrt((f + .5) / float(n)) * r;
            vec2 o = vec2(cos(t), sin(t)) * l;
            v += litAt(vec3(s.xy + vec2(o.x * R.x - o.y * R.y, o.x * R.y + o.y * R.x) / size, s.z), layer);
        }
        return v / float(n);
    }
    float sunlit(vec3 P) {
        float v = fixedShade(P);
#ifdef SOFT
        if (uMove > .5 && v > .01 && !gLeaf) {  // shadows of the cars on the road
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
    // Inside a crown: sunlight that has come through the leaves above, less of it the deeper the spot lies.
    float filtered(vec3 P) {
        vec3 s = vec3(0);
        int c = 4;
        for (int i = 0; i < 4; i++) {
            s = (uShM[i] * vec4(P, 1.)).xyz;
            if (max(abs(s.x), abs(s.y)) < .95) {
                c = i;
                break;
            }
        }
        if (c > 3) return .4;
        float a = grain() * 2. * PI, sum = 0., deep = 2. / length(vec3(uShM[c][0][2], uShM[c][1][2], uShM[c][2][2])),
              wide = .35 * length(vec3(uShM[c][0][0], uShM[c][1][0], uShM[c][2][0]));
        s = s * .5 + .5;
        for (int i = 0; i < 3; i++) {
            float t = a + float(i) * 2.0944;
            float z =
                textureLod(uShadowZ, vec3(s.xy + vec2(cos(t), sin(t)) * wide * (.35 + .32 * float(i)), float(c)), 0.).r;
            sum += exp(-max(s.z - z, 0.) * deep * .6);
        }
        return sum / 3.;
    }
    float cloudShade(vec3 P) {
        vec3 q = P - uSun * ((P.y - 60.) / max(uSun.y, .09));
        return textureLod(uCloudSh, q.xz / (3200. + length(q.xz)) * .5 + .5, 0.).r;  // finest at the library
    }

    // ---- sky light: the open sky, what houses and trees leave of it, and light thrown back by the ground
    vec3 skyE(vec3 n) {
        return max(vec3(0), uSH[0] + uSH[1] * n.y + uSH[2] * n.z + uSH[3] * n.x + uSH[4] * (n.x * n.y) +
                                uSH[5] * (n.y * n.z) + uSH[6] * (3. * n.z * n.z - 1.) + uSH[7] * (n.x * n.z) +
                                uSH[8] * (n.x * n.x - n.y * n.y));
    }
    float overGround(vec3 P) { return P.y - textureLod(uGndH, mapUV(P), 0.).r; }
    vec4 seenAt(vec3 q, float storey) {
        vec3 m = mapUV(q);
        return textureLod(uSeen, vec3(m.xy, (storey + .5 + 8. * m.z) / 16.), 0.);
    }
    vec4 bounceAt(vec3 q,
                  float l) {  // the cells of the wide sheet are as large as those of a coarser level of the fine one
        vec4 s = broad(vec2(q.x, -q.z));
        return textureLod(uBounce, vec3(s.xy / SHEET_N, s.z), max(l - log2(s.w), 0.));
    }
    float openness(vec3 P, vec3 N) {  // share of the sky light that reaches a surface with this normal
        vec3 q = P + gFace * 3.;
        float h = max(overGround(q) - .5, 0.), k = 7. * pow(min(h / 33.5, 1.), .5263);
        vec3 along = vec3(-gFace.z, 0., gFace.x) * 1.4;  // three spots along a wall: the cells of the map stay unseen
        vec4 v = seenAt(q, k);
        if (!gLeaf) v = (v + seenAt(q + along, k) + seenAt(q - along, k)) / 3.;
        v += vec4(.45, .5, .5, 1.) * .06 * sat(1. - v.a * 8.);  // next to nothing known: assume a street
        v.rgb /= max(v.a, .004);
        float side = sat(v.r + 1.5708 * dot((v.gb - .5) / 1.5, vec2(N.x, -N.z))), up = pow(sat(v.r), .38), u = sat(N.y);
        return mix(mix(side, up, u * u), 1., ss(20., 60., h));
    }
    vec3 bounced(vec3 P, vec3 N) {
        vec3 q = P + N * vec3(6., 0., 6.), along = vec3(-gFace.z, 0., gFace.x);
        float h = max(overGround(P), 0.);
        float l = 1.3 + log2(1. + h * .35);
        if (gLeaf) {
            vec4 b = bounceAt(q, l + 1.5);
            return b.rgb / max(b.a, .004) * (.5 - .5 * N.y);
        }
        // spread along the wall, so that the cells of the map do not show on it
        vec4 b = (bounceAt(q + along * 3.6, l) + bounceAt(q + along * 1.2, l) + bounceAt(q - along * 1.2, l) +
                  bounceAt(q - along * 3.6, l)) *
                 .25;
        b += bounceAt(q, l + 2.) * sat(1. - b.a * 2.5);  // between houses: ask farther around
        return b.rgb / max(b.a, .004) * (.5 - .5 * N.y);
    }
)GLSL"
                                  R"GLSL(
    vec3 ambient(vec3 P, vec3 N, float open) {
        return skyE(N) * open + uWallE * (1. - open) * (.65 + .35 * sat(N.y)) + bounced(P, N);
    }
    // Street lamps and the head lamps of cars. `thin`: leaves let some of the light through. The gloss they leave on a
    // surface of roughness a comes back in `shine`.
    vec3 lampLight(vec3 P, vec3 N, vec3 V, float a, float thin, out vec3 shine) {
        vec3 sum = vec3(0);
        shine = vec3(0);
        if (uNight < .01) return sum;
        vec4 here = broad(vec2(P.x, -P.z)),
             who = texelFetch(uLamps, ivec2(clamp(here.xy / 4., 0., 511.)) + ivec2(0, 16 + 512 * int(here.z)), 0);
        for (int k = 0; k < 4 + uBeams; k++) {
            vec4 L = vec4(0);
            vec3 tone = vec3(1., .72, .43);
            if (k < 4) {
                int i = int(who[k]);
                if (i < 0) continue;
                L = texelFetch(uLamps, ivec2(i & 511, i >> 9), 0);
            } else {
                L = uBeamP[k - 4];
                tone = vec3(1., .9, .78);
            }
            vec3 d = L.xyz - P;
            float r2 = dot(d, d), r = sqrt(r2), nl, e;
            d /= r;
            nl = dot(N, d);
            if (k < 4) {  // what the lit ground throws back up, into the crowns of the trees
                float near = sat(1. - (d.x * d.x + d.z * d.z) * r2 / 420.);
                sum += tone * vec3(1., .97, .9) * L.w * near * near * .0011 * (.6 - .4 * N.y);
            }
            nl = max(nl, 0.) + thin * .5 * max(-nl, 0.);
            if (k < 4) e = ss(.06, .5, d.y) * sat(1. - r2 / 900.);  // they shine downwards only
            else {
                vec3 D = uBeamD[k - 4].xyz;  // dipped: hardly anything goes above the lamps
                e = ss(.78, .985, -dot(d, D)) * mix(.06, 1., ss(.03, -.01, -d.y - .01)) * sat(1. - r2 / 3000.);
            }
            e *= e * L.w / (r2 + 2.);
            if (e < 2e-5) continue;
#ifdef PROBE
            if (k < 4) {  // not through houses
                float t = (.3 + .7 * grain()) / 7.;
                for (int s = 0; s < 6; s++) {
                    vec3 q = P + d * r * (t + float(s) / 7.);
                    if (textureLod(uTown, vec2(q.x, -q.z) / 1024. + .5, 0.).r > q.y + .35) {
                        e = 0.;
                        break;
                    }
                }
            }
#endif
            sum += tone * e * nl;
            float h = sat(dot(N, normalize(V + d))), g = a * a + .002, b = h * h * (g - 1.) + 1.;
            shine += tone * e * min(g / (b * b), 60.) * .25 * step(0., dot(N, d));
        }
        sum *= uNight;
        shine *= uNight;
        return sum;
    }

    // ---- mirrored surroundings
    // Smooth things show the houses that stand opposite, where they really are: the mirrored ray is followed over the
    // height map until it meets a wall, and that spot is looked up in the picture taken round the eye.
    float meets(vec3 P, vec3 R) {  // distance to the first house, negative when there is none
#ifdef PROBE
        float t = .7, d = .7;
        for (int i = 0; i < 26; i++) {
            vec3 q = P + R * t;
            vec2 uv = vec2(q.x, -q.z) / 1024. + .5;
            if (max(abs(uv.x - .5), abs(uv.y - .5)) > .498) return -1.;
            if (q.y < textureLod(uTown, uv, 0.).r) {
                for (int k = 0; k < 4; k++) {
                    d *= .5;
                    q = P + R * (t - d);
                    if (q.y < textureLod(uTown, vec2(q.x, -q.z) / 1024. + .5, 0.).r) t -= d;
                }
                return t;
            }
            d = max(.7, t * .155);
            t += d;
        }
#endif
        return -1.;
    }
    vec3 mirrored(vec3 P, vec3 R, float rough) {
        vec2 uv = vec2(fract(atan(R.x, -R.z) / (2. * PI)), asin(clamp(R.y, -1., 1.)) / PI + .5);
        vec3 far = textureLod(uEnv, uv, rough * 6.).rgb;
#ifdef PROBE
        if (uProbeOn > 0.) {
            float t = rough < .4 ? meets(P + gFace * .25, R) : 24.;
            vec3 d = P + R * (t > 0. ? t : 160.) - uProbeC;
            vec4 c = textureLod(uProbe, d, rough * 5. + max(rough - .3, 0.) * 9.);
            if (rough < .4 && t > 0.) {  // hidden from the eye? Then a plain wall in the light of the street
                float far_ = textureLod(uProbe, d, 0.).a, l = length(d);
                vec3 q = P + R * t;
                float floor_ = fract(q.y / 3.05),
                      win = step(.32, floor_) * step(floor_, .78) * step(.52, fract(dot(q.xz, vec2(.31, .43))));
                vec3 wall = (uWallE * .55 + uSunCol * .035) * mix(1., .28, win);
                c.rgb = mix(c.rgb, wall, ss(.8, .6, far_ / l) * step(1.5, far_));
            }
            far = mix(far, c.rgb, uProbeOn);
        }
#endif
        return far;
    }

    // Light on a surface, after the usual physical model: GGX microfacets with Smith masking and Schlick's Fresnel term
    // for the gloss, energy that bounces between the facets given back, the rest scattered as colour. gMetal mirrors in
    // its own colour and scatters nothing; gCoat lays a clear varnish over it all, as on cars.
    vec3 shade(vec3 P, vec3 N, vec3 V, vec3 alb, float gloss, float f0, float ao, float trans) {
        float nl = dot(N, uSun), nv = max(dot(N, V), 1e-3), open = openness(P, N), face = dot(gFace, uSun);
        float a = clamp(sqrt(2. / (exp2(1. + 10. * gloss) + 2.)), .012, 1.), rough = sqrt(a);
        vec3 F0 = mix(vec3(f0), alb, gMetal), dif = alb * (1. - gMetal), S = vec3(0);
        gFar = distance(P, uEye);
        // how much a surface of this kind mirrors on the whole
        vec4 r4 = rough * vec4(-1, -.0275, -.572, .022) + vec4(1, .0425, 1.04, -.04);
        float a4 = min(r4.x * r4.x, exp2(-9.28 * nv)) * r4.x + r4.y;
        vec2 ab = vec2(-1.04, 1.04) * a4 + r4.zw;
        vec3 E = F0 * ab.x + ab.y * sat(50. * f0 + gMetal), more = 1. + F0 * (1. / max(ab.x + ab.y, .2) - 1.);
        float under = 1. - gCoat * (.04 + .96 * pow(1. - nv, 5.));
        dif *= 1. - lum(E) * .5;
        gSunlit = 0.;
        gLeaf = trans > 1.05;
        if (uSunCol.g > .0004 && (face > 0. || trans > 0.)) {
            float cloud = cloudShade(P);
            gSunlit = sunlit(P) * cloud;
            vec3 L = uSunCol * gSunlit;
            S = dif * L * max(nl, 0.) * under;
            if (trans > 0.) {  // leaves and grass glow when the sun is behind them
                float back = pow(sat(dot(-V, uSun)), 3.);
                if (gLeaf) {
                    S += alb * vec3(1.35, 1.5, .4) * L * gThrough * (max(-nl, 0.) * .95 + back * .35);
                    // and some of it wanders on from leaf to leaf into the shade of the crown
                    S += alb * vec3(1.15, 1.35, .35) * uSunCol * cloud * ao * (.03 + .3 * filtered(P));
                } else S += alb * vec3(1.25, 1.3, .5) * L * trans * (max(-nl, 0.) * .6 + .3 * max(nl, 0.) + back * .9);
            }
            if (nl > 0.) {
                vec3 H = normalize(V + uSun);
                float nh = max(dot(N, H), 0.), vh = max(dot(V, H), 0.), a2 = a * a, k = nh * nh * (a2 - 1.) + 1.,
                      D = a2 / max(PI * k * k, 1e-6),
                      vis = .5 / max(nl * sqrt(nv * nv * (1. - a2) + a2) + nv * sqrt(nl * nl * (1. - a2) + a2), 1e-4),
                      fr = pow(1. - vh, 5.);
                S += L * min(PI * D * vis * (F0 + (1. - F0) * fr) * more, vec3(60.)) * nl * under;
                if (gCoat > 0.) {
                    float b = nh * nh * (.0009 - 1.) + 1.;
                    S += L *
                         min(.0009 / max(b * b, 1e-7) * .25 / max(mix(nl * nv, 1., .1), .05) * (.04 + .96 * fr), 90.) *
                         nl * gCoat;
                }
            }
        }
        if (trans > 0.) open = open * .5 + .5;  // light comes through the leaves from all sides
        gLight = ambient(P, N, open);
        vec3 A = dif * gLight * ao * under;
        // mirror image of the surroundings, weaker where they are hidden
        vec3 R = reflect(-V, N);
        float so = sat(pow(nv + ao, exp2(-16. * rough - 1.)) - 1. + ao) * mix(1., open, ss(.15, .5, rough));
        vec3 M = (gLeaf ? skyE(R) * .14 : mirrored(P, R, rough)) * E * more * so * under;
        if (gCoat > 0.)
            M += mirrored(P, reflect(-V, gCoat > .99 ? N : gFace), .03) * (.04 + .96 * pow(1. - nv, 5.)) * gCoat *
                 mix(1., ao, .6);
        vec3 shine, X = dif * lampLight(P, N, V, a, step(.01, trans), shine) * (.4 + .6 * ao);
        X += shine * (E + gCoat * .06) * ao;
        vec3 c = S + A + M + X;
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
    layout(location = 2) out vec2 oV;  // where the spot was in the picture before, seen from where it would have been
#ifdef MOVES
    in vec3 vHere, vThere;
#endif
#endif
    void put(vec3 c, vec3 N) {
        oC = vec4(min(c, vec3(4000.)), 1);
#ifdef ONE
        oC.a = max(gFar, 1.6);
#else
        oG = vec4(octa(N), gSky, gDirect);
        oV = vec2(0);
#ifdef MOVES
        if (min(vHere.z, vThere.z) > .01) oV = (vThere.xy / vThere.z - vHere.xy / vHere.z) * .5;
#endif
#endif
    }
#ifdef PLAIN
    // Where the later passes are left out, everything brings its own haze. The same as in AIR_FS of shaders_post.h.
    uniform vec4 uHaze;
    vec3 hazed(vec3 c, vec3 P) {
        vec3 W = P - uEye;
        float far = length(W), k = W.y / uHaze.z,
              thick =
                  uHaze.x * exp(-max(uEye.y - uHaze.y, 0.) / uHaze.z) * (abs(k) > 1e-3 ? (1. - exp(-k)) / k : 1.) * far;
        vec3 D = W / max(far, 1e-3);
        float a = max(1. - exp(-thick), smoothstep(22000., 35000., length(P.xz))), m = dot(D, uSun);
        vec2 v = vec2(fract(atan(D.x, -D.z) / (2. * PI)), .5 + max(asin(clamp(D.y, -1., 1.)), .03) / PI);
        float p = min((1. - .5776) / (4. * PI * pow(1.5776 - 1.52 * m, 1.5)), .5);
        c = mix(c, textureLod(uEnv, v, 3.).rgb + uSunCol * PI * p * uHaze.w, a);
        return c + uSunCol * p * (1. - exp(-min(far, 700.) * .00016)) * uHaze.w;
    }
#define put(c, N) put(hazed(c, vP), N)
#endif
                                  )GLSL";

// ---------------------------------------------------------------- buildings, streets, props (static or instanced)
inline const char* const OBJ_VS = R"GLSL(
    layout(location = 0) in vec3 aP;
    layout(location = 1) in uvec4 aN;  // facing and material in one: Apple's chips first copy what begins at an odd
                                       // byte
    layout(location = 3) in vec2 aUV;
    layout(location = 4) in vec4 aC;
    uniform mat4 uVP;
#ifdef INST
    layout(location = 5) in vec4 iA;
    layout(location = 6) in vec4 iB;
    uniform vec2 uLod;
    uniform int uKind;
    uniform float uSway;
    uniform vec3 uEyeV, uAxle;  // where the axles of a car are, front and rear, and the radius of its wheels
    uniform float uTimeV;
    flat out vec4 vI;
    vec2 sway(vec3 l, float t) {  // of a tree in the wind: the crown leans, the leaves tremble
        float q = l.y * l.y * .00045;
        return (vec2(sin(t * 1.3 + iA.x * .2 + l.y * .3), cos(t * 1.1 + iA.z * .23 + l.x * .4)) * q * 4. +
                vec2(sin(t * 5. + aP.x * 3. + aP.z * 2.)) * .012) *
               uSway;
    }
#ifdef MOVES
    layout(location = 7) in vec4 iC;  // place and direction in the picture before
    uniform mat4 uWas;
    uniform float uTimeWas;
    out vec3 vHere, vThere;
#endif
#endif
    out vec3 vP;
    out vec3 vN;
    out vec2 vUV;
    out vec4 vC;
    flat out int vMat;
    void main() {
        uint aM = aN.w;
        vec3 p = aP, n = max(vec3(ivec3(aN.xyz << 24) >> 24) / 127., -1.);
        vUV = aUV;
        vC = aC;
        vMat = int(aM);
#ifdef INST
        float c = cos(iB.x), s = sin(iB.x), size = iA.w;
        vec3 X = vec3(c, 0, -s), Z = vec3(s, 0, c);
        if (aM == 40u || aM >= 53u) {  // these carry their exact direction in the texture coordinates
            n = vec3(aUV.x, 1. - abs(aUV.x) - abs(aUV.y), aUV.y);
            if (n.y < 0.) n.xz = (1. - abs(n.zx)) * vec2(n.x < 0. ? -1. : 1., n.z < 0. ? -1. : 1.);
            n = normalize(n);
        }
        if (uKind == 1) {  // a car; what would be its size tells how far the wheels have turned
            size = 1.;
            if (aM == 56u || aM == 57u) {
                float t = iA.w - 1., ct = cos(t), st = sin(t);
                vec2 m = vec2(p.x > 0. ? uAxle.x : uAxle.y, uAxle.z), q = p.xy - m;
                p.xy = m + vec2(ct * q.x + st * q.y, ct * q.y - st * q.x);
                n.xy = vec2(ct * n.x + st * n.y, ct * n.y - st * n.x);
            }
        }
        vec3 l = p * size;
        vec3 w = X * l.x + vec3(0, l.y, 0) + Z * l.z;
        vec3 N = X * n.x + vec3(0, n.y, 0) + Z * n.z;
        if (uKind == 1) {
            w.y -= (iB.z * w.x + iB.w * w.z) / max(.3, 1. - .5 * (iB.z * iB.z + iB.w * iB.w));
        }  // cars lean with the road
        if (uKind == 2) w.y += iB.z * l.x / (4.6 * size);  // rows follow the slope
#ifdef MOVES
        vec3 o = iA.xyz + w;
        if (iC.w < 1e8)
            o = iC.xyz + vec3(cos(iC.w), 0, -sin(iC.w)) * l.x + vec3(0, w.y, 0) + vec3(sin(iC.w), 0, cos(iC.w)) * l.z;
#endif
        if (uSway > 0.) {
            w.xz += sway(l, uTimeV);
#ifdef MOVES
            o.xz += sway(l, uTimeWas);
#endif
        }
        vI = vec4(iB.y, iB.z, iB.w, iA.w);
        float d = distance(iA.xyz, uEyeV) * (.92 + .16 * fract(iA.x * .37 + iA.z * .71));
        p = iA.xyz + w;
        n = N;
#ifdef MOVES
        vHere = (uWas * vec4(p, 1)).xyw;
        vThere = (uWas * vec4(o, 1)).xyw;
#endif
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
    flat in int vMat;
    int vM;  // the material; tiles with dark joints are glazed tiles with something added
    bool gGrid;
#ifdef INST
    flat in vec4 vI;
    uniform int uKind;
#endif
    uniform sampler2DArray uAlb, uNrm, uLeaf, uLeafN;
    uniform float uTexM[TEXN], uRelief[TEXN];
#ifdef BAKE
    layout(location = 1) out vec4 oN;
    uniform mat3 uBake;
#endif
    vec4 carPaint(float t) {  // sixteen colours; the last number is the share of metal flakes
        int k = int(t * 16.);
        return k == 0    ? vec4(.76, .765, .755, 0.)
               : k == 1  ? vec4(.5, .51, .52, .55)
               : k == 2  ? vec4(.34, .35, .355, .5)
               : k == 3  ? vec4(.165, .17, .176, .5)
               : k == 4  ? vec4(.052, .055, .06, .4)
               : k == 5  ? vec4(.011, .0115, .013, .1)
               : k == 6  ? vec4(.016, .032, .09, .35)
               : k == 7  ? vec4(.025, .09, .3, .3)
               : k == 8  ? vec4(.42, .017, .014, 0.)
               : k == 9  ? vec4(.13, .011, .016, .35)
               : k == 10 ? vec4(.4, .35, .27, .5)
               : k == 11 ? vec4(.018, .05, .034, .3)
               : k == 12 ? vec4(.68, .68, .655, .15)
               : k == 13 ? vec4(.025, .11, .14, .35)
               : k == 14 ? vec4(.38, .12, .03, .45)
                         : vec4(.6, .38, .03, 0.);
    }
    bool is(int a, int b) { return vM == a || vM == b; }
    void main() {
        gGrid = vMat == 51;
        bool slabs = vMat == 52, dotted = vMat == 60;
        vM = gGrid || vMat >= 60 ? 23 : slabs ? 2 : vMat;
        vec3 P = vP, N = normalize(vN), V = normalize(uEye - P);
        vec3 dp1 = dFdx(P), dp2 = dFdy(P);
        vec2 st = vUV;
        if ((vM == 5 || vM == 25) && vC.a < .998) {  // paving laid along or across the street: alpha is the angle
            float an = vC.a * PI, ca = cos(an), sa = sin(an);
            st = vec2(ca * st.x + sa * st.y, ca * st.y - sa * st.x);
        }
        if (vMat > 60) st = st.yx;  // tiles set on end
        vec2 d1 = dFdx(st), d2 = dFdy(st);
        if (vMat == 61) st.x += .1 * mod(floor(st.y / .12), 2.);
#ifdef INST
        if (uKind == 3 && blended(vI.y)) discard;
#endif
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
        bool flaky = vM == 12 && a8 < 200.;  // the bark of plane trees
        if (vM < TEXN) {
            float m1 = 1. / uTexM[vM], layer = float(vM);
            vec2 uv = st * m1, gx = d1 * m1, gy = d2 * m1;
            float dug = 0.;  // how deep the seen point lies in the relief, 0..1
#ifdef RELIEF
            float deep = uRelief[vM] * m1 * (flaky ? .05 : 1.);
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
            if (flaky) b.xy = mix(vec2(.5), b.xy, .13);
            alb = t.rgb * col;
            gloss = b.a;
            if (gGrid) {  // square tiles with wide joints: gone dark between white tiles, light between dark ones
                vec2 q = abs(fract(uv * vec2(6., 10.)) - .5), px = (abs(gx) + abs(gy)) * vec2(6., 10.);
                vec2 l = ss2(.5 - .028 - px * .7, .5 - .028 + px * .7, q);
                float seam = max(l.x, l.y) * min(1., .056 / max(max(px.x, px.y), .056) * 1.25);
                alb = lum(col) < .3 ? mix(alb, vec3(.36, .33, .28), .7 * seam) : alb * (1. - .62 * seam);
            }
            if (dotted) {  // old tiles with nine small blue lozenges on a rosy ground each; from afar one colour
                vec2 q = uv * vec2(6., 10.), h = q * 3., c = abs(fract(h) - .5), j = abs(fract(q) - .5),
                     px = (abs(gx) + abs(gy)) * vec2(18., 30.);
                float w = max(px.x, px.y) * .75 + .008, r = c.x + c.y, k = max(j.x, j.y);
                vec3 p = mix(vec3(.64, .465, .315), vec3(.4, .18, .08), ss(.8 - w, .8 + w, r));
                p = mix(p, vec3(.8, .76, .7), ss(.33 + w, .33 - w, r));
                p = mix(p, vec3(.025, .05, .19), ss(.2 + w, .2 - w, r));
                p = mix(p, vec3(.6, .25, .11), ss(.475 - w * .33, .475 + w * .33, k) * .8);
                alb = lum(t.rgb) / .5 * col * mix(p, vec3(.585, .43, .314), ss(.4, 1.1, max(px.x, px.y))) *
                      (.9 + .2 * h21(floor(q)));
            }
            if (slabs) {  // stone facing: each slab a shade of its own, fine open joints that drip
                vec2 q = vUV * vec2(1., 2.), id = floor(q), e = abs(fract(q) - .5), px = fw * vec2(1., 2.);
                float near_ = sat(1.6 - max(px.x, px.y) * 5.);
                vec2 l = ss2(.5 - vec2(.006, .012) - px * .7, .5 - vec2(.004, .008) + px * .4, e);
                float r = h21(id), low = ss(.5, .0, fract(q.y)) * near_;
                alb = col * mix(1., .84 + .3 * r, near_ * .5) * (.62 + .9 * lum(t.rgb));
                alb = mix(alb, alb * vec3(1.05, .99, .93), h21(id + 9.) * near_);
                alb *= (1. - .1 * low * h21(id + 3.)) *
                       (1. - .55 * max(l.x, l.y) * min(1., .02 / max(max(px.x, px.y), .02) * 1.6));
                gloss = .3 + .12 * r;
            }
            // tiles the size of a thumb: their many edges scatter what a large one would mirror
            if (vM == 23)
                gloss *= mix(1., .42, ss(2., 4., (length(d1) + length(d2)) / max(length(dp1) + length(dp2), 1e-6)));
            ao = b.b;
            float hollow = 1. - t.a;
            if (vM == 19) {  // the inside of a hedge: light finds its way between the leaves
                trans = 1.1;
                gThrough = .3;
                ao = ao * .3 + .3;
            }
            if (vM >= 4 && vM <= 7 || is(14, 21) || vM == 17)
                alb *= mix(1., .7 + .6 * (n1 * .6 + n2 * .4), vM == 4 ? .45 : 1.);
            if (vM == 5 || vM == 25) {
                // Setts: polished and darkened where people drive and walk, oil under the cars, moss where nobody goes.
                float traffic = ss(.35, .7, n1 * .6 + n2 * .4),
                      oil = ss(.7, .8, textureLod(uNoise, vUV * .21 + .4, 0.).g) * ss(.55, .75, n3);
                alb *= mix(vec3(1.08, 1.06, 1.), vec3(.84, .84, .86), traffic * (vM == 5 ? 1. : .6));
                alb *= 1. - .45 * oil * (vM == 5 ? 1. : .25);
                gloss = mix(gloss, gloss * 1.25 + .05, traffic * (1. - ss(.3, .6, hollow))) + .12 * oil;
                float w = ss(.5, .8, hollow) * ss(.45, .7, n2 * .5 + n3 * .5);
                alb = mix(alb, vec3(.085, .1, .035), w * (vM == 5 ? .55 : .3));
            }
)GLSL"
                                  R"GLSL(
    if (vM == 6) {  // dust, moss and grass live in the joints
        float w = ss(.45, .75, hollow) * ss(.42, .66, n2 * .6 + n3 * .4);
        alb = mix(alb, vec3(.085, .085, .04), w * .42);
        alb *= mix(vec3(1), vec3(.86, .82, .76), ss(.55, .8, n3) * .6);
    }
    if (flaky) {  // it comes off in flakes: cream underneath, then olive, grey-brown where it is oldest
        vec2 q = vec2(vUV.x * .62, vUV.y * .4) + vec2(P.x, P.z) * .11;
        float a = textureLod(uNoise, q, 0.).r, c = textureLod(uNoise, q * 1.9 + .37, 0.).g,
              e = textureLod(uNoise, q * 5.3 + .11, 0.).r - .5, low = ss(3.2, .4, vUV.y),
              young = a + (c - .5) * .55 + e * .12 - low * .07, old = c + (a - .5) * .5 + e * .14 + low * .1;
        vec3 k = mix(vec3(.36, .335, .225), vec3(.6, .56, .425), ss(.5, .515, young));
        k = mix(k, vec3(.47, .455, .31), ss(.565, .58, young) * .7);
        k = mix(k, vec3(.27, .215, .155), ss(.575, .59, old));
        float rim = ss(.022, .0, abs(young - .507)) + ss(.022, .0, abs(old - .582));
        alb = k * (.96 + .22 * lum(t.rgb)) * (1. - .26 * min(rim, 1.));
        gloss = .16;
    }
    if (vM == 4) {  // asphalt: fine cracks, tones that change over some metres, bleached by the sun
        vec2 q = vUV + (vec2(n3, n2) - .5) * 1.6;
        float c = textureLod(uNoise, q * .021, 0.).b, w = max(fw.x, .01) * .5;
        alb *= 1. - .4 * ss(.010 + w * .1, .004, c) * ss(.52, .64, n1) * ss(45., 15., eye);
        // Trenches filled again, cracks sealed with bitumen, tracks that tyres have polished.
        vec2 cell = floor(vUV / vec2(23., 17.)), in_ = vUV - cell * vec2(23., 17.);
        float r1 = h21(cell), r2 = h21(cell + 7.3), an = r2 * 3.;
        vec2 k0 = in_ - vec2(6. + 11. * r1, 5. + 7. * r2),
             k1 = abs(vec2(cos(an) * k0.x + sin(an) * k0.y, cos(an) * k0.y - sin(an) * k0.x)) -
                  vec2(.5 + 3.4 * r2, .45 + .7 * r1);
        float mend = r1 < .55 ? ss(w, -w, max(k1.x, k1.y) + (n3 - .5) * .05) : 0.,
              seam = r1 < .55 ? ss(.03 + w, .01, abs(max(k1.x, k1.y) + (n3 - .5) * .05)) : 0.;
        alb *= mix(vec3(1), r2 < .5 ? vec3(.72, .73, .76) : vec3(1.2, 1.18, 1.13), mend);
        float tar = textureLod(uNoise, vUV * .0085 + (vec2(n2, n3) - .5) * .02, 0.).b;
        tar = ss(.0035 + w * .02, .0016, tar) * ss(.5, .58, n1) * ss(90., 30., eye);
        alb *= 1. - .55 * max(tar, seam * .7);
        gloss = max(gloss, .42 * max(tar, seam * .6)) + .05 * mend;
        alb *= (1.68 - .16 * ss(.72, .9, n3)) * (.95 + .1 * n1) * vec3(1.03, 1., .95);
    }
    if (vM == 2 && !slabs && a8 < 250. &&
        !upright) {                         // granite slabs of the square, laid along the town's grid with fine joints
        float an = (a8 - 200.) * .0523599;  // or turned from it in steps of three degrees
        vec2 g = vec2(cos(an) * .957 - sin(an) * .29, -cos(an) * .29 - sin(an) * .957);
        vec2 q = vec2(dot(vUV, g), dot(vUV, vec2(g.y, -g.x)));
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
    if (upright && (vM < 4 || is(9, 10) || is(13, 22) || is(23, 24) || vM > 27)) {
        // Weather. How worn a wall is comes with it; the rest is where water runs, splashes and stays.
        float old = sat((1. - vC.a) * 1.25), h = overGround(P + gFace * .8), y = P.y,
              u = dot(P, vec3(gFace.z, 0., -gFace.x));
        bool glazed = vM == 9 || vM == 23 || is(28, 29), soft = vM == 0 || is(13, 30);
        float run = textureLod(uNoise, vec2(u * .113, y * .011), 0.).r * .42 +
                    textureLod(uNoise, vec2(u * .37, y * .017), 0.).g * .33 +
                    textureLod(uNoise, vec2(u * .87 + .4, y * .031), 0.).r * .25,
              fine = textureLod(uNoise, vec2(u * 2.3, y * .06), 0.).r;
        float streak =
                  ss(.62 - .22 * old, .8 - .12 * old, run * .75 + fine * .25) * (.35 + .65 * n1) * (.35 + 1.1 * old),
              foot = ss(.5 + 1. * old, .0, h + (n3 - .5) * 1.1 + (fine - .5) * .5) * (.35 + .75 * old);
        float k = glazed ? .45 : soft ? .8 : 1.;
        if (vM == 0 && old > .7) {  // paint comes off in flakes, first at the foot, and shows render and stone
            float q = textureLod(uNoise, vec2(u, y) * .13, 0.).g * .55 +
                      textureLod(uNoise, vec2(u, y) * .47 + .2, 0.).r * .3 +
                      textureLod(uNoise, vec2(u, y) * 1.9, 0.).g * .15 + ss(1.6, .1, h) * .16 * old,
                  at = .8 - .2 * ss(.7, 1., old), bare = ss(at, at + .012, q), rim = ss(at - .02, at, q) - bare,
                  deep_ = ss(at + .07, at + .085, q);
            vec3 render_ = vec3(.36, .33, .28) * (.75 + .5 * n3), rock = vec3(.33, .3, .25) * (.6 + .8 * t.r);
            alb = mix(alb, mix(render_, rock, deep_ * step(.55, old)), bare);
            alb *= 1. - .3 * rim;
            gloss = mix(gloss, .04, bare);
            hollow = mix(hollow, .8, bare);
        }
        if (soft) {  // hair cracks
            float c = textureLod(uNoise, vec2(u, y) * .05 + (vec2(n3, n2) - .5) * .06, 0.).b;
            alb *= 1. - .5 * old * ss(.013, .003, c) * ss(.5, .62, n2) * ss(26., 9., eye);
        }
        alb *= mix(vec3(1), vec3(.6, .585, .54), streak * k * .66);
        if (vM == 13 && old > .55) {  // bare concrete out in the rain for decades turns black where water runs
            float drip = textureLod(uNoise, vec2(u * .31 + .2, y * .009), 0.).g * .5 +
                         textureLod(uNoise, vec2(u * 1.3, y * .021), 0.).r * .3 +
                         textureLod(uNoise, vec2(u * 4.1, y * .05), 0.).g * .2,
                  patch_ = textureLod(uNoise, vec2(u, y) * .037 + .3, 0.).b;
            alb *= mix(vec3(1), vec3(.36, .355, .33), ss(.46, .66, drip * .8 + patch_ * .2) * ss(.55, .95, old) * .85);
        }
        alb *= mix(vec3(1), vec3(.55, .54, .46), foot * k);
        float green = ss(.55, .9, old) * ss(.5, .75, n2) * (foot + .4 * streak);  // algae where it stays damp
        alb = mix(alb, alb * vec3(.78, .95, .62), green * .7);
        alb *= .94 + .12 * n2;
        gloss *= 1. - .5 * (streak + foot) * (glazed ? .8 : .3);
    }
    if (vM == 21) {
        float an = a8 / 255. * PI;
        alb *= 1. + .09 * (step(.5, fract((vUV.x * cos(an) + vUV.y * sin(an)) / 11.)) * 2. - 1.);
    }
    if (vM > 25) {  // glass fibre with paint and varnish: dust in the hollows, dull where many hands and the sun were
        alb *= (.86 + .16 * n2) * mix(vec3(.6, .57, .52), vec3(1), ss(.1, .85, vC.a));
        gloss *= .7 + .45 * n3;
        ao *= mix(.35, 1., vC.a);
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
    if (vM == 8) f0 = .06;  // sheet metal is painted
#ifdef INST
    if (uKind == 3) alb *= mix(vec3(1.05, .95, .8), vec3(.86, 1.04, .86), vI.x);
#endif
                                  )GLSL"
                                  R"GLSL(
    }
    else if (vM == 33) {  // windows: size, frame colour, division, blind
        vec2 sz = vC.rg * 4., p = vUV;
        float code = floor(vC.b * 255. + .5), fc = floor(code / 32.), pst = floor(mod(code, 32.) / 8.),
              rnd = (mod(code, 8.) + .5) / 8., shut = mod(a8, 128.) / 127.;
        vec3 frame = fc < .5    ? vec3(.74, .74, .72)
                     : fc < 1.5 ? vec3(.115, .055, .03)
                     : fc < 2.5 ? vec3(.03, .085, .055)
                     : fc < 3.5 ? vec3(.42, .43, .44)
                     : fc < 4.5 ? vec3(.055, .06, .065)
                     : fc < 5.5 ? vec3(.22, .025, .03)
                     : fc < 6.5 ? vec3(.02)
                                : vec3(.6, .54, .42);
        float w = max(fw.x, .004), e = min(min(p.x, sz.x - p.x), min(p.y, sz.y - p.y)),
              wide = pst > 1.5 && pst < 2.5 ? .06 : .05, fr = 1. - ss(wide - w, wide + w, e), leaf = 0.;
        float cols = pst > 2.5 ? max(1., floor(sz.x / 2.1 + .5)) : sz.x > 2.3 ? 3. : sz.x > .85 ? 2. : 1.;
        float cw = sz.x / cols, cx1 = mod(p.x, cw);
        leaf = floor(p.x / cw);
        if (cols > 1.) fr = max(fr, 1. - ss(.034 - w, .034 + w, min(cx1, cw - cx1)));
        float yt = pst > 1.5 && pst < 2.5 ? sz.y * .78 : sz.y * .76;
        bool cross_ = pst > .5 && pst < 2.5 && sz.y > 1.2;
        if (cross_) fr = max(fr, 1. - ss(.03 - w, .03 + w, abs(p.y - yt)));
        if (pst > 1.5 && pst < 2.5) {  // glazing bars
            vec2 q = vec2(cx1 / cw * 2., (p.y < yt ? p.y / yt * 3. : (p.y - yt) / (sz.y - yt)));
            vec2 g = abs(fract(q + .5) - .5) * vec2(cw * .5, p.y < yt ? yt / 3. : sz.y - yt);
            fr = max(fr, 1. - ss(.013 - w, .013 + w, min(g.x, g.y)));
        }
        float ys = sz.y * (1. - shut), sh = shut > .02 ? ss(ys - w, ys + w, p.y) : 0.;
        float cx = abs(p.x / sz.x - .5);
        float cur = rnd > .38 ? ss(.16, .3, cx + .04 * sin(rnd * 40.)) * .8 + .12 : 0.;
        if (rnd > .8) cur = max(cur, ss(sz.y * .42, sz.y * .4, p.y) * .75);  // net curtain on half the height
        cur *= .8 + .2 * sin(p.x * 60. + rnd * 9.);
        vec3 room = mix(vec3(.02, .022, .026) * (1. + 1.5 * p.y / sz.y), vec3(.34, .33, .3), cur);
        if (framed) {  // each leaf hangs a little differently, and no pane is quite flat
            vec2 q = textureLod(uNoise, p * .11 + rnd * 3., 0.).rg - .5,
                 t = vec2(h21(vec2(leaf, code)), h21(vec2(code, leaf + 3.))) - .5;
            G = normalize(N + (T * (q.x + t.x * .5) + B * (q.y + t.y * .35)) * inv * .034);
        }
        vec3 slat = (a8 > 127.5  ? (rnd > .5 ? vec3(.17, .1, .058) : vec3(.09, .1, .1))
                     : rnd > .62 ? vec3(.62, .6, .56)
                                 : vec3(.7)) *
                    mix(.9, .74 + .26 * ss(.0, .3, fract(p.y / .05)), sat(1.4 - fw.y * 34.));
        alb = mix(frame, slat, sh);
        gloss = mix(.42, .3, sh);
        gMetal = fc > 2.5 && fc < 3.5 ? .7 * (1. - sh) : 0.;
        ao = .85;
        pane = 1. - max(fr, sh);
        // dust gathers in the corners and where the rain does not reach
        float film = textureLod(uNoise, p * .35 + rnd * 7., 0.).g * .6 + ss(.22, .0, e) * .5 + ss(.3, 0., p.y) * .25;
        blur = .02 + .1 * film * film;
        inSky = room * .6 + vec3(.05, .048, .042) * film;
        inSun = room * .1 + vec3(.03, .028, .024) * film;
        if (fract(rnd * 7.31) < .4 * uNight) {  // somebody is at home: a room with a lamp under the ceiling
            vec3 Tx = normalize((dp1 * d2.y - dp2 * d1.y) * (d1.x * d2.y - d1.y * d2.x < 0. ? -1. : 1.)),
                 O = vec3(p.x - sz.x * (.2 + .6 * fract(rnd * 5.3)), p.y + (sz.y > 1.7 ? .05 : .95), 0.),
                 D = vec3(-dot(V, Tx), -V.y, max(dot(V, N), .05));
            D.xy += vec2(lessThan(abs(D.xy), vec2(1e-3))) * 2e-3;
            vec3 hit = (vec3(D.x > 0. ? 2.1 : -2.1, D.y > 0. ? 2.65 : 0., 3.6) - O) / D;
            float t = min(hit.x, min(hit.y, hit.z)), r1 = fract(rnd * 11.7), r2 = fract(rnd * 23.9);
            vec3 q = O + D * t, lamp = vec3(.2 - .4 * r1, 2.2, 1.9), l = lamp - q,
                 wall = t == hit.y ? (D.y > 0. ? vec3(.8, .78, .74) : vec3(.34, .22, .13))
                                   : mix(vec3(.76, .7, .58), vec3(.62, .68, .66), r1);
            if (t < hit.y) {  // a cupboard or a sofa against the wall, a picture above it
                float u = t == hit.z ? q.x : q.z - 1.8;
                wall = mix(wall, r2 < .5 ? vec3(.2, .12, .07) : vec3(.25, .28, .33),
                           step(abs(u + .5 - r1), .5 + .4 * r2) * step(q.y, r2 < .35 ? 1.95 : .85));
                wall = mix(wall, vec3(.3, .33, .36), step(abs(u - .3), .32) * step(abs(q.y - 1.6), .24) * step(.35, r2));
            }
            vec3 tone = r2 > .86 ? vec3(.8, .92, 1.) : mix(vec3(1., .6, .28), vec3(1., .74, .46), r2);
            float shine = .32 / (.35 + dot(l, l)), globe = ss(.16, .1, length(cross(D, lamp - O)) / length(D));
            inLamp = tone * (.55 + .6 * r1) * mix(wall * shine * 1.5 + globe * 1.6, vec3(.16), cur * .8);
        }
    }
    else if (vM == 46) {  // tinted band windows
        float s = a8 * .02, w = max(fw.x, .004), fr = ss(s * .5 - .035 - w, s * .5 - .035 + w, abs(mod(vUV.x, s) - s * .5));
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
        float bw = max(vC.r * 4., 1.), hh = max(vC.g * 4., 1.), w = max(fw.x, .004), code = floor(vC.b * 255. + .5),
              kind = floor(code / 32.), rr = fract(code * .217 + .13), rs = fract(code * .631 + .4);
        float x = mod(vUV.x, bw), e = min(x, bw - x);
        float fr = 1. - ss(.045 - w, .045 + w, e);
        if (a8 > 200.) fr = max(fr, 1. - ss(.05 - w, .05 + w, min(vUV.y, hh - vUV.y)));
        float part_ = bw > 1.9 ? (rr < .45 ? bw * .5 : bw - 1.) : -9.;  // a mullion, or a glass door beside the window
        fr = max(fr, 1. - ss(.026 - w, .026 + w, abs(x - part_)));
        if (bw > 1.9 && rr >= .45 && x > part_) fr = max(fr, 1. - ss(.026 - w, .026 + w, abs(vUV.y - min(2.15, hh - .3))));
        if (abs(a8 - 240.) < 2.) fr = 0.;  // its frames are there as real bars
        vec3 Tx = normalize((dp1 * d2.y - dp2 * d1.y) * (d1.x * d2.y - d1.y * d2.x < 0. ? -1. : 1.));
        vec3 O = vec3(vUV, 0.), D = vec3(-dot(V, Tx), -V.y, max(dot(V, N), .04));
        if (abs(D.x) < 1e-3) D.x = 1e-3;
        if (abs(D.y) < 1e-3) D.y = 1e-3;
        float left = floor(vUV.x / 6.5) * 6.5, deep_ = 3. + 3. * rs;
        vec3 hit = (vec3(D.x > 0. ? left + 6.5 : left, D.y > 0. ? hh + .3 : -.12, deep_) - O) / D;
        float t = min(hit.x, min(hit.y, hit.z)), away = sat(w * 16.);
        vec3 q = O + D * t, room, lamp = rs < .3 ? vec3(1., .8, .56) : vec3(1., .94, .85);
        float open = kind > 6.5 ? 0. : 1., on = .075 + .02 * uNight * step(.3, rr), strip = 0.;
        vec3 paint = mix(vec3(.5, .47, .42),
                         rs < .4   ? vec3(.46, .42, .34)
                         : rs < .7 ? vec3(.38, .4, .42)
                                   : vec3(.55, .54, .52),
                         .8);
        if (t == hit.y) {
            room = D.y > 0. ? vec3(.55)
                            : mix(vec3(.3, .26, .21), vec3(.42, .4, .37), rr) *
                                  (.88 + .12 * step(.5, fract(dot(floor(q.xz / .6), vec2(.5)))));
            if (D.y > 0.) strip = step(abs(fract(q.z / 1.5) - .5), .06) * step(abs(fract(q.x / 2.2) - .5), .34);
        } else {
            vec2 a = t == hit.z ? q.xy : vec2(q.z + 3.1, q.y);
            room = paint * (.8 + .2 * ss(0., 2., a.y));
            if (kind < 2.5) {  // shelves up to a man's height
                vec2 cell = vec2(floor(a.x / .31), floor(a.y / .42)), in1 = fract(a / vec2(.31, .42));
                float r1 = h21(cell + code), r2 = h21(cell.yx + 5.);
                vec3 goods = r1 < .16   ? vec3(.34, .19, .16)
                             : r1 < .3  ? vec3(.22, .26, .31)
                             : r1 < .42 ? vec3(.38, .34, .23)
                             : r1 < .84 ? vec3(.4, .38, .35)
                                        : vec3(.23, .28, .22);
                vec3 rack = mix(vec3(.24, .22, .19), goods * (.75 + .5 * r2),
                                step(in1.y, .35 + .45 * r2) * step(.1, in1.x) * step(.15, r2));
                rack = mix(rack, vec3(.4, .37, .32), step(.92, in1.y));
                room = mix(room, mix(rack, vec3(.3, .28, .25), away), step(a.y, 1.95));
            } else if (kind < 4.5) {  // pictures and a counter
                vec2 g = vec2(mod(a.x + rr * 3., 1.7), a.y);
                float pic = step(.35, g.x) * step(g.x, 1.25) * step(1.25, g.y) * step(g.y, 1.95);
                room =
                    mix(room, mix(vec3(.2, .24, .3), vec3(.5, .4, .3), h21(vec2(floor((a.x + rr * 3.) / 1.7), code))),
                        pic * (1. - away));
                room = mix(room, vec3(.2, .14, .09), step(a.y, 1.05) * step(.5, rr));
            }
        }
        // things in the window: figures with clothes, or goods on steps
        float zd = .5 + .3 * rr, td = zd / D.z;
        if (td < t && (kind == 2. || kind == 3. || kind == 0.)) {
            vec3 k = O + D * td;
            float step_ = kind == 0. ? .5 : .78, id = floor(k.x / step_), r1 = h21(vec2(id, code)),
                  u = k.x - (id + .5) * step_;
            float y = k.y - .16, body;
            if (kind == 0.) body = max(abs(u) - .1 - .1 * r1, y - .2 - .5 * h21(vec2(id, code + 3.)));
            else
                body = min(max(abs(u) - mix(.17, .11, ss(1.35, .8, y)) + .06 * ss(.75, 0., y), max(y - 1.42, .02 - y)),
                           length(vec2(u, y - 1.56)) - .085);
            float in_ = ss(w * 1.2, -w * 1.2, body) * step(.12, r1);
            vec3 cloth_ = r1 < .3    ? vec3(.5, .47, .42)
                          : r1 < .5  ? vec3(.07, .075, .09)
                          : r1 < .65 ? vec3(.34, .07, .08)
                          : r1 < .8  ? vec3(.12, .17, .28)
                                     : vec3(.42, .34, .22);
            room = mix(room, cloth_ * (.65 + .5 * ss(-.18, .14, u)), in_ * step(.0, k.y));
            q.z = mix(q.z, zd, in_);
        }
        alb = open > .5
                  ? (rr < .5   ? vec3(.09, .095, .1)
                     : rr < .8 ? vec3(.44, .45, .46)
                               : vec3(.62))
                  : vec3(.46, .47, .48) * mix(.87, .74 + .26 * ss(0., .4, fract(vUV.y / .11)), sat(1.4 - fw.y * 18.));
        gloss = .4;
        // foil and posters on the glass
        float foil = 0.;
        vec3 foilC = vec3(.62, .64, .62);
        if (kind == 5.) foil = ss(hh * (.62 + .3 * rs) + w, hh * (.62 + .3 * rs) - w, vUV.y) * .86;
        if (kind == 6. || kind == 1.) {
            vec2 c = vec2(floor(vUV.x / .9), floor((vUV.y - .5) / 1.1)),
                 g = vec2(fract(vUV.x / .9) * .9, fract((vUV.y - .5) / 1.1) * 1.1);
            float r1 = h21(c + code * .7), r2 = h21(c.yx + code);
            vec2 sz = vec2(.42 + .2 * r1, .55 + .25 * r2);
            if (r1 > (kind == 6. ? .58 : .84) && vUV.y > .5) {
                vec2 d = abs(g - vec2(.45, .55)) - sz * .5;
                float in_ = ss(w, -w, max(d.x, d.y));
                vec3 a = r2 < .14   ? vec3(.4, .1, .09)
                         : r2 < .66 ? vec3(.6, .59, .55)
                         : r2 < .8  ? vec3(.12, .2, .33)
                         : r2 < .9  ? vec3(.5, .4, .17)
                                    : vec3(.18, .3, .21);
                float line = step(.5, fract(g.y / .085)) * step(abs(g.x - .45), sz.x * .36) * step(g.y, .55 + sz.y * .1);
                foilC = mix(a, mix(vec3(.64), a * .4, step(.4, r2)), line * .8 * (1. - away));
                foilC = mix(foilC, mix(vec3(.4, .3, .24), vec3(.2, .3, .42), r1), step(.55 + sz.y * .16, g.y) * .75);
                foil = in_;
            }
        }
        alb = mix(alb, foilC, foil * (1. - fr) * open);
        pane = (1. - max(fr, 1. - open)) * (1. - foil * .92);
        float film = textureLod(uNoise, vUV * .27 + rr * 5., 0.).g;
        blur = .015 + .06 * film * film * film;
        if (framed)
            G = normalize(N + (T * (textureLod(uNoise, vUV * .07 + rs, 0.).r - .5) +
                               B * (textureLod(uNoise, vUV * .07 + rr, 0.).g - .5)) *
                                  inv * .016);
        inSky = room * .26 * exp(-q.z * .6) + vec3(.014) * film;
        inLamp = room * lamp * on + lamp * strip * (.3 + .1 * uNight * step(.3, rr));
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
    else if (vM == 36) {  // doors; alpha is the kind
        vec2 p = vUV;
        vec2 q = abs(fract(p * vec2(1.9, 1.05)) - .5);
        float g = a8 > 230.
                      ? ss(.40, .43, max(q.x, q.y)) + .6 * ss(.27, .25, max(q.x, q.y)) * ss(.2, .24, max(q.x, q.y))
                      : ss(.47, .485, abs(fract(p.y * (a8 > 180. ? 2.4 : 1.2)) - .5)) * .8;
        float worn = ss(.55, .8, textureLod(uNoise, p * vec2(1.3, .22), 0.).r) * ss(1.1, .1, p.y);
        alb = mix(col * (1. - .35 * g), vec3(.3, .25, .19), worn * .45);
        alb = mix(alb, vec3(.55, .5, .38), step(abs(p.x - .1), .014) * step(abs(p.y - 1.03), .07));  // handle
        gloss = .38 - .2 * worn;
        if (a8 < 180.) {  // panes in the upper part
            float in_ = step(.16, p.x) * step(1.1, p.y) * step(p.y, 1.95) * step(p.x, .92);
            pane = in_;
            inSky = vec3(.05);
        }
    }
    else if (vM == 37) {  // balustrades: alpha is the kind
        if (a8 < 100.) {  // glass
            alpha = .5;
            gloss = 1.05;
            f0 = .06;
            alb = col * .45;
        } else {
            float w = max(fw.x, .002) * .9, on;
            vec2 p = vUV;
            if (a8 > 250.) on = abs(fract(p.x / .115) - .5) * .115 - .0085;  // round bars
            else if (a8 > 235.) {                                            // lattice
                vec2 q = abs(fract(vec2(p.x + p.y, p.x - p.y) / .19) - .5) * .19;
                on = min(min(q.x, q.y) * .71 - .006, abs(fract(p.x / .57) - .5) * .57 - .011);
            } else if (a8 > 218.) {  // scrolls between bars
                float c = floor(p.x / .3);
                vec2 q = vec2(p.x - (c + .5) * .3, p.y);
                float bar = min(abs(q.x), .15 - abs(q.x)) - .008;
                vec2 a = vec2(abs(q.x) - .075, q.y - .27), b = vec2(abs(q.x) - .075, q.y - .7);
                float ring = min(abs(length(a) - .062), abs(length(b) - .062)) - .006,
                      eye_ = min(length(a), length(b)) - .02;
                on = min(min(bar, ring), min(eye_, abs(q.y - .5) - .009));
            } else if (a8 > 203.) on = abs(fract(p.x / .16) - .5) * .16 - .038;  // flat bars
            else
                on = min(abs(fract((p.y + .02) / .24) - .5) * .24 - .014,
                         abs(fract(p.x / 1.5) - .5) * 1.5 - .018);  // tubes
            float w2 = max(w, max(fw.y, .002) * .7), c = 1. - ss(-w2 * .5, w2 * .5, on);
            float mean = a8 > 250. ? .16 : a8 > 235. ? .2 : a8 > 218. ? .27 : a8 > 203. ? .48 : .13;
            c = mix(c, mean, ss(.05, .16, w2));
            c = max(c, 1. - ss(.012, .012 + w2, p.y));
            alpha = c;
            alb = col * mix(vec3(1), vec3(1.25, .8, .55),
                            .5 * ss(.62, .8, textureLod(uNoise, p * .8, 0.).r));  // specks of rust
            gloss = .42;
        }
    }
                                  )GLSL"
                                  R"GLSL(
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
    else if (vM == 47) {  // blinds, louvres, roller shutters, garage doors
        float pitch = max(a8, 1.) * .004, w = max(fw.y / pitch, .004), y = fract(vUV.y / pitch), far_ = sat(w * 1.6 - .25);
        bool gate = pitch > .3;
        float edge = gate ? ss(.0, .02 + w, y) * ss(1., .98 - w, y) : ss(.0, .16, y);
        alb = col * mix(gate ? .55 + .45 * edge : mix(.42, 1., edge) * (.9 + .1 * y), gate ? .97 : .84, far_);
        float dirt = textureLod(uNoise, vec2(vUV.x * .16, vUV.y * .03) + vC.rg, 0.).g * .6 +
                     textureLod(uNoise, vUV * .4, 0.).r * .4;
        alb *= 1. - .2 * ss(.4, .8, dirt);
        gloss = .34;
        if (framed && !gate) N = normalize(N + B * inv * mix(mix(.42, -.32, y), 0., far_));
    }
    else if (vM == 48) {  // painted or zinc-coated steel
        float rust = ss(.66, .8, textureLod(uNoise, vUV * .7 + P.xz * .02, 0.).r);
        alb = mix(col, vec3(.16, .075, .035), rust * .4);
        gloss = mix(.5, .15, rust * .5);
        float grey = 1. - sat((max(col.r, max(col.g, col.b)) - min(col.r, min(col.g, col.b))) * 9.);
        gMetal = .8 * grey * ss(.16, .3, lum(col)) * (1. - rust * .6);
        alb = mix(alb, vec3(.52, .53, .54), gMetal);
    }
    else if (vM == 50) {  // road markings: thick paint that cracks and wears off
        float w = max(fw.x, .004),
              c = textureLod(uNoise, vUV * .36 + (textureLod(uNoise, vUV * .9, 0.).rg - .5) * .03, 0.).b,
              n = textureLod(uNoise, vUV * .09, 0.).r, m = textureLod(uNoise, vUV * .8, 0.).g;
        float crack = ss(.05 + w * .6, .015, c) * ss(.38, .6, n) * ss(40., 12., eye), gone = ss(.6, .74, n * .55 + m * .45);
        alb = mix(col * (.86 + .14 * m), vec3(.12, .12, .125), max(crack * .85, gone * .9));
        gloss = mix(.34, .16, max(crack, gone));
    }
    else if (vM == 49) {  // awnings
        float fold = textureLod(uNoise, vec2(vUV.x * .25, vUV.y * .03), 0.).g;
        alb = col * (.82 + .3 * fold) *
              mix(vec3(1), vec3(.86, .84, .76), ss(.5, .8, textureLod(uNoise, vUV * .21, 0.).r) * .7);
        gloss = .08;
        trans = .35;
    }
    else if (vM == 39) {
        alb = vec3(.7);
        emi = vec3(1., .66, .33) * uNight * 1.6;
    }
    else if (vM == 40) {
        if (!gl_FrontFacing && a8 > 128.) {  // the back of the sheet, seen through the windows
            alb = vec3(.045, .046, .05);
            ao = .7;
        } else {
#ifdef INST
            vec4 k = carPaint(vI.x);
            alb = k.rgb * col;
            gMetal = k.a;
#endif
            gloss = .47;                 // flakes of metal under clear varnish
            gCoat = ss(.55, .8, col.b);  // dull where the dust of the road lies
        }
    }
    else if (vM == 53) {
        gloss = vC.a * .95;
    }
    else if (vM == 54) {
        gloss = vC.a * .95;
        gMetal = 1.;
    }
    else if (vM == 57) {  // rims: silver paint, with the dust of the brakes in the corners
        gloss = vC.a * .8;
        gMetal = .55;
        alb *= .8 + .3 * textureLod(uNoise, P.xz * .9 + P.y * .6, 0.).g;
    }
    else if (vM == 58) {  // bronze in the open air: brown where it stands out, green where the rain stays
        vec3 q = P * .8;
        float open = vC.a, n1 = textureLod(uNoise, q.xz + q.y * vec2(.31, .47), 0.).r,
              n2 = textureLod(uNoise, vec2((P.x + P.z) * 1.3, P.y * .4), 0.).g;
        float green = sat(.1 + ss(.34, .8, n1 * .6 + n2 * .4 + N.y * .15) * (1.05 - .45 * open) + ss(.55, .15, open) * .4);
        alb = mix(col * mix(.5, 1.25, ss(.4, 1., open)), vec3(.12, .18, .145) * (.85 + .3 * n1), green * .72);
        gMetal = .55 * (1. - green);
        gloss = mix(.42, .2, green);
        ao = mix(.35, 1., open);
    }
    else if (vM == 59) {  // carved stone: grain, dirt in the hollows, dark runs from the rain
        float open = vC.a, n1 = textureLod(uNoise, vUV * 3.1, 0.).r, n2 = textureLod(uNoise, vUV * vec2(1.9, .16), 0.).g;
        alb = col * (.88 + .24 * n1) * mix(vec3(.42, .41, .385), vec3(1.03), ss(.12, .92, open)) *
              mix(1., .8, ss(.55, .8, n2) * (.35 + .65 * sat(1. - N.y)));
        gloss = .14;
        ao = mix(.3, 1., open);
    }
    else if (vM == 56) {
        gloss = .16;
        alb *= .85 + .5 * textureLod(uNoise, P.xz * .7 + P.y * .4, 0.).r;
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
        // read finer than the dots of the picture: the blending of frames sorts it out, and leaves stay apart from afar
        vec4 t = textureGrad(uLeaf, vec3(vUV, leaf), d1 * .5, d2 * .5);
        float size = float(textureSize(uLeaf, 0).x),
              mip = max(0., .5 * log2(max(dot(d1, d1), dot(d2, d2)) * size * size * .25));
        alpha = t.a * (1. + mip * .13);
        alpha = sat((alpha - .42) / max(fwidth(alpha), 1e-3) + .5);
        if (alpha < .1) discard;
        int tone = int(vC.b * 255. / 16. + .5);
        if (tone < 11)  // clipped hedges in other colours, flowers
            t.rgb = mix(t.rgb, vec3(dot(t.rgb, vec3(.3, .6, .1))), .8) * (tone == 0    ? vec3(1.9, .42, .36)
                                                                          : tone == 1  ? vec3(1.75, 1.55, .32)
                                                                          : tone == 2  ? vec3(2.1, .95, .38)
                                                                          : tone == 3  ? vec3(1.2, 1.3, 1.05)
                                                                          : tone == 4  ? vec3(4.2, 3.4, .35)
                                                                          : tone == 5  ? vec3(5.2, .75, .18)
                                                                          : tone == 6  ? vec3(.7, .95, .42)
                                                                          : tone == 7  ? vec3(5.6, .22, .2)
                                                                          : tone == 8  ? vec3(2.3, .38, .34)
                                                                          : tone == 10 ? vec3(1.62, 1.3, .8)
                                                                                       : vec3(.86, .3, .36));
        alb = t.rgb * mix(vec3(1.16, 1.03, .8), vec3(.88, .98, .95), vC.g) * (.72 + .28 * vC.r);
        trans = 1.15;
        // the leaves of a twig do not lie flat: each one faces its own way, and we see one side or the other of it
        vec3 w = textureGrad(uLeafN, vec3(vUV, leaf), d1 * .5, d2 * .5).xyz, px = dFdx(P), py = dFdy(P),
             T = (px * d2.y - py * d1.y), B = (py * d1.x - px * d2.x);
        float turn = d1.x * d2.y - d2.x * d1.y < 0. ? -1. : 1.;
        T *= turn / max(length(T), 1e-9);
        B *= turn / max(length(B), 1e-9);
        vec3 G = normalize(cross(T, B) + N * 1e-4);
        vec2 l = w.xy * 2. - 1.;
        if (dot(G, V) < 0.) G = -G, l = -l;
        vec3 own = (T * l.x + B * l.y) * 2.1 + G * sqrt(max(1. - dot(l, l), .04));
        N = normalize(mix(N, normalize(own), .8 * ss(260., 60., eye)));
        gThrough = w.z;
        gloss = .36;
        f0 = .03;
#ifdef INST
        alb *= mix(vec3(1.1, 1.01, .82), vec3(.88, .98, .92), vI.x) * (.86 + .28 * fract(vI.x * 13.7));
#endif
        ao = .36 + .74 * vC.r;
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
    if (vM == 44) gSky *= .4;  // how leaves shade each other is in their colour already
    if (pane > 0.) {
        vec3 g = inSky * gLight + inSun * uSunCol * max(dot(gFace, uSun), 0.) * gSunlit + inLamp +
                 mirrored(P, reflect(-V, G), blur) * (.05 + .95 * pow(1. - sat(dot(G, V)), 5.));
        outc = mix(outc, g, pane);
        gSky *= 1. - pane;
        gDirect *= 1. - pane;
    }
    if (uMode == 1) {
        vec4 q = spot(vec2(P.x - vN.x * 1.3, -(P.z - vN.z * 1.3)));
        vec3 au = texelFetch(uAux, ivec3(clamp(q.xy, 0., SHEET_N - 1.), q.z), 0).rgb;
        float pr = vN.y > .7 && P.y < au.g * 510. + 2.8 ? 0. : au.b;  // not the paving round a house
        float l = .25 + .75 * sat(lum(outc) * .7);
        vec3 k = pr > .75 ? vec3(.05, .42, .62) : pr > .25 ? vec3(.95, .42, .1) : vec3(-1);
        if (k.x >= 0. && vM != 44) outc = k * l * 1.6;
        else outc = mix(outc, vec3(lum(outc)), .75);
    }
    put(outc, N);
#endif
    })GLSL";

// ---------------------------------------------------------------- windows of cars and balustrades of glass: light
// through them, and mirrored
inline const char* const PANE_FS = R"GLSL(
    in vec3 vP;
    in vec3 vN;
    in vec2 vUV;
    in vec4 vC;
    flat in int vMat;
    void main() {
        vec3 V = normalize(uEye - vP), N = normalize(vN);
        bool inside = dot(N, V) < 0.;
        if (inside) N = -N;
        gFace = N;
        bool sheet = vMat == 37;  // both faces of a free-standing sheet mirror, and it is a little smoky
        float nv = max(dot(N, V), 1e-3), f0 = sheet ? .1 : .04, a = sheet ? .36 : vC.a,
              fr = (f0 + (1. - f0) * pow(1. - nv, 5.)) * (inside && !sheet ? .35 : 1.);
        vec3 m = mirrored(vP, reflect(-V, N), .02) * fr;
        if (uSunCol.g > .0004 && !inside) {
            float nh = max(dot(N, normalize(V + uSun)), 0.), b = nh * nh * (.0004 - 1.) + 1.;
            m += uSunCol * min(.0004 / max(b * b, 1e-8) * .06, 60.) * max(dot(N, uSun), 0.) * sunlit(vP) * cloudShade(vP);
        }
        oC = vec4(min(m, vec3(4000.)), (1. - fr) * (1. - a));
    })GLSL";

// ---------------------------------------------------------------- people: a skin over bones, in clothes that follow
// from one number
inline const char* const FOLK_VS = R"GLSL(
    layout(location = 0) in vec3 aP;
    layout(location = 1) in vec3 aN;
    layout(location = 2) in vec2 aR;  // which part of the figure, and how much light its folds let in
    layout(location = 3) in uvec4 aB;
    layout(location = 4) in vec4 aW;
    layout(location = 5) in vec4 iA;  // feet, direction
    layout(location = 6) in vec4 iB;  // two pictures of movements, how far from the first to the second, the number
    uniform mat4 uVP;
    uniform sampler2D uMoves;
    uniform int uBody;
#ifndef DARK
    layout(location = 7) in vec4 iC;  // feet and direction in the picture before
    uniform mat4 uWas;
    out vec3 vHere, vThere;
    out vec3 vP;
    out vec3 vN;
    out vec3 vR;
    out float vShade;
    flat out int vPart;
    flat out float vSeed;
#endif
    vec4 m0 = vec4(0), m1 = vec4(0), m2 = vec4(0);
    void add(int row, float w) {
        for (int k = 0; k < 4; k++) {
            if (aW[k] <= 0.) continue;
            int b = int(aB[k]) * 3;
            float q = aW[k] * w;
            m0 += texelFetch(uMoves, ivec2(b, row), 0) * q;
            m1 += texelFetch(uMoves, ivec2(b + 1, row), 0) * q;
            m2 += texelFetch(uMoves, ivec2(b + 2, row), 0) * q;
        }
    }
    int later(int f) { return f < 24 ? (f + 1) % 24 : f < 88 ? 24 + (f - 24) / 16 * 16 + (f - 23) % 16 : f; }
    void moved(float at, float w) {
        if (w <= .001) return;
        int f = int(at), row = uBody * 89;
        float t = at - float(f);
        add(row + f, w * (1. - t));
        if (t > .01) add(row + later(f), w * t);
        else add(row + f, w * t);
    }
    void main() {
        moved(iB.x, 1. - iB.z);
        moved(iB.y, iB.z);
        vec4 p = vec4(aP * 2., 1);
        float size = .96 + .075 * fract(iB.w * 57.31), c = cos(iA.w), s = sin(iA.w);
        vec3 q = vec3(dot(m0, p), dot(m1, p), dot(m2, p)) * size, X = vec3(c, 0, -s), Z = vec3(s, 0, c),
             P = iA.xyz + X * q.x + vec3(0, q.y, 0) + Z * q.z;
#ifndef DARK
        vec3 n = vec3(dot(m0.xyz, aN), dot(m1.xyz, aN), dot(m2.xyz, aN));
        vP = P;
        vN = X * n.x + vec3(0, n.y, 0) + Z * n.z;
        vR = p.xyz;
        vShade = aR.y / 255.;
        vPart = int(aR.x + .5);
        vSeed = iB.w;
        vec3 o = P;
        if (iC.w < 1e8)
            o = iC.xyz + vec3(cos(iC.w), 0, -sin(iC.w)) * q.x + vec3(0, q.y, 0) + vec3(sin(iC.w), 0, cos(iC.w)) * q.z;
        vHere = (uWas * vec4(P, 1)).xyw;
        vThere = (uWas * vec4(o, 1)).xyw;
#endif
        gl_Position = uVP * vec4(P, 1);
    })GLSL";
inline const char* const FOLK_FS = R"GLSL(
    in vec3 vP;
    in vec3 vN;
    in vec3 vR;  // the same spot on the figure when it stands still
    in float vShade;
    flat in int vPart;
    flat in float vSeed;
    uniform int uFigure;
    uniform vec2 uWho;  // height, share of grey hair
    float dice(float k) { return fract(sin(vSeed * 91.17 + k * 17.31) * 4375.85); }
    vec3 dye(float t) {  // cloth, the common colours more than once
        int k = int(t * 22.);
        return k < 3     ? vec3(.7, .69, .66)
               : k < 5   ? vec3(.018, .026, .062)
               : k < 7   ? vec3(.02, .02, .022)
               : k < 9   ? vec3(.2, .205, .21)
               : k == 9  ? vec3(.27, .39, .55)
               : k == 10 ? vec3(.15, .016, .028)
               : k == 11 ? vec3(.1, .11, .045)
               : k == 12 ? vec3(.47, .39, .28)
               : k == 13 ? vec3(.55, .29, .3)
               : k == 14 ? vec3(.045, .11, .3)
               : k == 15 ? vec3(.22, .3, .22)
               : k == 16 ? vec3(.42, .24, .045)
               : k == 17 ? vec3(.38, .028, .028)
               : k == 18 ? vec3(.6, .55, .44)
               : k == 19 ? vec3(.028, .15, .16)
               : k == 20 ? vec3(.5, .16, .09)
                         : vec3(.11, .07, .2);
    }
    vec3 trousers(float t) {
        int k = int(t * 12.);
        return k < 4     ? vec3(.05, .078, .145)
               : k < 6   ? vec3(.02, .028, .055)
               : k == 6  ? vec3(.17, .235, .33)
               : k < 9   ? vec3(.016, .016, .018)
               : k == 9  ? vec3(.29, .225, .14)
               : k == 10 ? vec3(.13, .13, .135)
                         : vec3(.085, .06, .038);
    }
    vec3 raised(vec3 P, vec3 N, float h) {  // a surface with this height above the plain one
        vec3 a = dFdx(P), b = dFdy(P), r = cross(b, N), t = cross(N, a);
        float d = dot(a, r);
        return normalize(abs(d) * N - sign(d) * (dFdx(h) * r + dFdy(h) * t));
    }
    void main() {
        vec3 P = vP, N = normalize(vN), V = normalize(uEye - P), F = cross(dFdx(P), dFdy(P));
        if (dot(F, V) * dot(F, N) < 0. && dot(N, V) < .1) N = -N;  // inside a sleeve
        gFace = N;
        float far = distance(P, uEye), close = ss(16., 5., far), H = uWho.x, y = vR.y / H, side = abs(vR.x) / H;
        // round the body, and along the arms, which hang aslant when the figure stands still
        bool arm = side > .118 && y > .5;
        vec2 u = arm ? vec2(vR.z, (side * H - vR.y) * .7) : vec2(atan(vR.x, vR.z) * .15, vR.y);
        float n1 = textureLod(uNoise, u * vec2(1.7, .5) + vSeed * 3., 0.).r,
              n2 = textureLod(uNoise, u * 3.1 + vSeed, 0.).g, fine = textureLod(uNoise, u * 23., 0.).a;
        vec3 alb = vec3(.5);
        float gloss = .16, f0 = .03, soft = 0., folds = 0., skin = 0.;
        if (vPart == 2) {  // shirts, blouses, dresses
            float t = dice(1.), what = dice(3.);
            bool shirt = uFigure == 1 || uFigure == 4 || uFigure == 5 || uFigure == 6,
                 dress = uFigure == 8 || uFigure == 11, blouse = uFigure == 10 || uFigure == 12 || uFigure == 13;
            alb = dye(t);
            vec3 other = lum(alb) > .2 ? dye(.15 + .2 * dice(4.)) : dye(.9 * dice(5.));
            if (abs(lum(other) - lum(alb)) < .08) other = lum(alb) > .2 ? vec3(.03, .04, .08) : vec3(.62, .6, .56);
            float w = max(fwidth(u.x) + fwidth(u.y), 1e-4);
            if (shirt) {
                if (what > .55) {  // checks
                    vec2 c = abs(fract(u / .052) - .5), l = ss2(vec2(.30) + w * 12., vec2(.30) - w * 12., c);
                    alb = mix(alb, other, (l.x + l.y) * .3);
                    alb = mix(alb, vec3(.6, .57, .5),
                              .35 * ss(.03 + w * 9., .0, abs(c.y - .42)) + .35 * ss(.03 + w * 9., .0, abs(c.x - .42)));
                } else if (what > .3)
                    alb = mix(alb, other, .55 * ss(.12, .06, abs(fract(u.x / .017) - .5)) * ss(.012, .004, w));
                else if (what < .18) alb = vec3(.62, .66, .7);
                if (vR.z > 0. && !arm) {  // the strip with the buttons
                    alb *= 1. - .35 * close * ss(.0022, .0008, abs(abs(vR.x) - .014));
                    alb = mix(alb, vec3(.5),
                              .8 * close * ss(.0052, .0035, length(vec2(vR.x, (fract(vR.y / .085) - .5) * .085))));
                }
            } else if ((dress && what > .3) || (blouse && what > .5)) {  // flowers, or dots
                vec2 q = u / (what > .75 ? .06 : .04), c = floor(q), o = fract(q) - .5;
                float r = h21(c + 7.);
                o += (vec2(h21(c), h21(c + 3.)) - .5) * .5;
                float a = atan(o.y, o.x) + r * 6., b = length(o) * (what > .65 ? 1. + .28 * cos(a * 5.) : 1.35);
                float s_ = w * 14.;
                alb = mix(alb, other, ss(.27 + s_, .23 - s_, b) * step(.25, r));
                if (what > .65) alb = mix(alb, vec3(.55, .42, .1), ss(.08 + s_, .06 - s_, b) * step(.25, r));
            } else if (!shirt && !blouse && !dress) {
                if (what < .16) alb = mix(alb, other, ss(.1 + w * 16., .1 - w * 16., abs(fract(u.y / .034) - .5)));
                else if (what < .28) alb = mix(alb, other, ss(.004, -.004, abs(y - .735) * H - .055) * (arm ? 0. : 1.));
                else if (what < .42 && vR.z > 0.) {  // a print on the chest
                    vec2 c = vec2(vR.x, (y - .735) * H) / .085;
                    alb = mix(alb, mix(other, dye(dice(6.)), step(.1, c.y) * .8),
                              ss(1.05, .95, max(abs(c.x), abs(c.y) * 1.3)) * ss(.35, .5, n2 + .3 * dice(7.)) * .85);
                } else if (what < .5 && arm) alb = other;
                alb *= 1. - .16 * close * ss(.003, .001, abs(side * H - (.118 * H)));
            }
            folds = 1.;
            soft = .5;
        } else if (vPart == 3) {  // trousers, skirts, and the flat cap
            alb = trousers(dice(2.));
            if (uFigure == 12) alb = dye(.15 + .5 * dice(2.)) * .8;
            if (lum(alb) > .02 && alb.b > alb.r * 1.5) {  // jeans: worn on the thighs, darker along the seams
                alb = mix(alb, vec3(.3, .37, .46), .5 * ss(.02, .09, vR.z) * ss(.24, .36, y) * ss(.52, .42, y) * (.4 + n1));
                alb *= .82 + .4 * n2;
                alb *= 1. - .3 * close * ss(.004, .001, abs(vR.z + .01)) * step(.05, side);
            }
            folds = .8;
            soft = .35;
        } else if (vPart == 0 || vPart == 8) {
            float t = dice(8.);
            alb = t < .34   ? vec3(.58, .37, .28)
                  : t < .68 ? vec3(.5, .31, .225)
                  : t < .88 ? vec3(.41, .245, .165)
                  : t < .96 ? vec3(.29, .165, .105)
                            : vec3(.1, .052, .034);
            alb *= .93 + .16 * n2;
            alb = mix(alb, alb * vec3(1.1, .84, .8), ss(.45, .7, n1) * .5);
            if (vPart == 8) alb *= uFigure < 7 || uFigure == 14 ? vec3(.86, .62, .6) : vec3(.88, .45, .46);
            gloss = vPart == 8 ? .5 : .4;
            f0 = .028;
            skin = 1.;
        } else if (vPart == 1) {
            float t = dice(9.), print_ = length(fwidth(vR)), lod = max(log2(4600. * print_), 0.);
            vec2 q = vec2(atan(vR.x, vR.z + .02), vR.y);  // strands run down from the crown
            float strand = textureLod(uNoise, q * vec2(1.6, .3) + vSeed, lod).r * .6 +
                           textureLod(uNoise, q * vec2(3.7, .5), lod + 1.2).g * .4;
            alb = t < .3    ? vec3(.016, .011, .009)
                  : t < .62 ? vec3(.034, .02, .012)
                  : t < .84 ? vec3(.07, .038, .02)
                  : t < .92 ? vec3(.1, .038, .016)
                            : vec3(.24, .16, .075);
            alb = mix(alb, vec3(.42, .41, .39), sat(uWho.y * 1.4 - .4 * dice(10.)));
            alb *= .45 + 1.1 * strand;
            N = raised(P, N, (strand - .5) * .006 * ss(14., 3., far));
            gloss = .3;
            f0 = .04;
            soft = .2;
        } else if (vPart == 4) {
            float t = dice(11.);
            alb = t < .3 ? vec3(.6, .6, .58) : t < .55 ? vec3(.02) : t < .8 ? vec3(.09, .048, .024) : vec3(.05, .06, .09);
            gloss = .4;
            f0 = .04;
        } else if (vPart == 5) {
            alb = dice(11.) < .55 ? vec3(.6, .59, .56) : vec3(.035, .03, .026);
            gloss = .25;
        } else if (vPart == 6) {
            alb = vec3(.55, .53, .5);
            gloss = .93;
            f0 = .035;
        } else if (vPart == 7) {
            alb = dice(12.) < .8 ? vec3(.022, .012, .007) : vec3(.05, .075, .08);
            gloss = .95;
            f0 = .035;
        } else if (vPart == 9) alb = vec3(.012);
        else {
            float t = dice(13.);
            alb = t < .4 ? vec3(.02) : t < .7 ? vec3(.13, .062, .028) : t < .85 ? vec3(.035, .05, .11) : vec3(.27, .2, .13);
            gloss = .42;
            f0 = .04;
        }
        if (folds > 0.) {
            float near = ss(30., 8., far);
            N = raised(P, N, ((n1 - .5) * .021 + (n2 - .5) * .006) * folds * near);
            alb *= 1. + (fine - .5) * .16 * close;
        }
        float ao = vShade;
        alb *= mix(.55, 1., ao);
        vec3 c = shade(P, N, V, alb, gloss, f0, ao, 0.);
        float nv = sat(dot(N, V)), nl = dot(N, uSun);
        c += alb * gLight * soft * pow(1. - nv, 3.) * ao;  // the nap of cloth and hair
        c += alb * vec3(.6, .15, .06) * uSunCol * gSunlit * skin * .5 * ss(0., .2, nl) *
             ss(.7, .1, nl);  // light that went through skin
        if (uMode == 1) c = mix(c, vec3(lum(c)), .75);
        put(c, N);
    })GLSL";
inline const char* const DARK_FS = R"GLSL(
    void main() {})GLSL";

// Colour of meadows and lawns from spot to spot: the ground and the blades that stand on it have to agree.
inline const char* const MEADOW = R"GLSL(
    vec3 meadow(sampler2D noise, vec2 g) {
        float a = textureLod(noise, g * .019, 0.).r, b = textureLod(noise, g * .083 + .3, 0.).g,
              c = textureLod(noise, g * .31 + .6, 0.).r;
        vec3 t = vec3(.82, .92, .6) * (.78 + .36 * a) * (.76 + .5 * c);
        t *= mix(vec3(1), vec3(1.34, 1.1, .82), smoothstep(.5, .74, b));                             // drier
        return t * mix(vec3(1), vec3(.68, .86, .8), smoothstep(.56, .68, c * .55 + (1. - b) * .5));  // clover
    }
)GLSL";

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
    uniform sampler2DArray uFar, uGround, uClass, uAlb, uNrm;
    uniform float uTexM[TEXN];
    uniform vec3 uTexAvg[TEXN];
    float crown(vec2 g, float lod) {  // how far from the middle of the nearest tree top; two patterns hide the repeats
        vec2 r = vec2(g.x * .81 - g.y * .59, g.x * .59 + g.y * .81);
        return min(textureLod(uNoise, g / 151., lod).a, textureLod(uNoise, r / 113. + .37, lod).a * 1.12);
    }
    // A rounder curve between the cells than straight lines. `at`: as spot() gives it.
    vec4 smoothly(sampler2DArray s, vec4 at, vec2 dx, vec2 dy) {
        vec2 p = at.xy - .5;
        vec2 i = floor(p), f = p - i, f2 = f * f, f3 = f2 * f;
        vec2 w0 = (1. - 3. * f + 3. * f2 - f3) / 6., w1 = (4. - 6. * f2 + 3. * f3) / 6., w3 = f3 / 6.,
             w2 = 1. - w0 - w1 - w3, g0 = w0 + w1, g1 = w2 + w3, h0 = (i - .5 + w1 / g0) / SHEET_N,
             h1 = (i + 1.5 + w3 / g1) / SHEET_N;
        dx /= SHEET_N * at.w;
        dy /= SHEET_N * at.w;
        return (textureGrad(s, vec3(h0, at.z), dx, dy) * g0.x + textureGrad(s, vec3(h1.x, h0.y, at.z), dx, dy) * g1.x) *
                   g0.y +
               (textureGrad(s, vec3(h0.x, h1.y, at.z), dx, dy) * g0.x + textureGrad(s, vec3(h1, at.z), dx, dy) * g1.x) *
                   g1.y;
    }
    void main() {
        vec3 P = vP, N = normalize(vN), V = normalize(uEye - P);
        gFace = N;
        vec2 g = vec2(P.x, -P.z), dx = dFdx(g), dy = dFdy(g);
        float dist = distance(P, uEye), near = ss(900., 60., dist);
        vec4 here = spot(g), base = smoothly(uGround, here, dx, dy);
        if (dot(g, g) > (REACH_END + 8.) * (REACH_END + 8.)) base.a = 0.;
        vec3 a = textureLod(uNoise, g * .09, 0.).rgb - .5, b = textureLod(uNoise, g * .6, 0.).rgb - .5;
        // The kind of ground is looked up at two spots close by. Where they differ, the one whose relief stands higher
        // shows, so borders fray like real ones.
        vec3 tint = vec3(1), n = vec3(0, 0, 1);
        float hollow = 1., best = 0.;
        vec2 lane = g;
        int kind = 0;
        // Paving ends in a clean line, drawn from a soft mask.
        vec2 q0 = here.xy - .5, f0 = floor(q0), t0 = q0 - f0;
        ivec3 i0 = ivec3(clamp(ivec2(f0), ivec2(0), ivec2(int(SHEET_N) - 2)), int(here.z));
        float mask =
            mix(mix(texelFetch(uClass, i0, 0).b, texelFetch(uClass, i0 + ivec3(1, 0, 0), 0).b, t0.x),
                mix(texelFetch(uClass, i0 + ivec3(0, 1, 0), 0).b, texelFetch(uClass, i0 + ivec3(1, 1, 0), 0).b, t0.x),
                t0.y) +
            (a.b + b.b * .5) * .03;
        float soft = max(fwidth(mask), .02), paved = ss(.47 - soft, .47 + soft, mask);
        bool hard = paved > .5;
        base.rgb = mix(base.rgb, vec3(.325, .272, .212) * (.9 + .5 * a.r + .3 * b.g), paved);  // small setts
        for (int i = 0; i < 2; i++) {
            vec2 j = i == 0 ? a.rg * 5. + b.gr * 1.6 : a.gr * 4.2 - b.rg * 2.4;
            vec2 cl = texelFetch(uClass, ivec3(clamp(here.xy + j / here.w, 0., SHEET_N - 1.), here.z), 0).rg;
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
        if (kind == 0 || kind == 1 || kind == 2) alb *= meadow(uNoise, g);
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
        float ao = base.a * mix(1., hollow, near), bare = ss(.2, .12, base.a);
        if (bare > 0. && uMode != 1) {  // outside the model: the colours of the land, woods as a sea of crowns
            float out_ = ss(FAR_NEAR * .42, FAR_NEAR * .48, max(abs(g.x), abs(g.y)));
            vec4 land = mix(textureGrad(uFar, vec3(g / FAR_NEAR + .5, 0.), dx / FAR_NEAR, dy / FAR_NEAR),
                            textureGrad(uFar, vec3(g / FAR_SPAN + .5, 1.), dx / FAR_SPAN, dy / FAR_SPAN), out_);
            float lod = max(log2(max(length(dx), length(dy)) * 2.), 0.), c0 = crown(g, lod),
                  wood = ss(.3, .62, land.a + (b.r + a.g) * .5);
            vec2 lean = vec2(crown(g + vec2(.8, 0.), lod) - c0, c0 - crown(g + vec2(0., .8), lod));
            float wide = length(dx) + length(dy), m0 = textureLod(uNoise, g * .0043, 0.).r,
                  m1 = textureLod(uNoise, g * .0171 + .3, max(log2(wide * 2.2), 0.)).g,
                  m2 = textureLod(uNoise, g * .093, max(log2(wide * 12.), 0.)).r;
            vec3 k = land.rgb * (.52 + .5 * m0 + .3 * m1 + .2 * m2) *
                     mix(vec3(1), vec3(1.2, 1.05, .78), ss(.5, .7, m1 * .6 + m0 * .4));
            k *= mix(1., (.22 + .72 * (1. - c0)) * (.8 + .5 * a.g), wood);
            alb = mix(alb, k, bare);
            n.xy = mix(n.xy, lean * wood * 2.2, bare);
            ao = mix(ao, mix(1., .5 + .6 * (1. - c0), wood), bare);
        } else if (bare > 0.) {  // asked what is real: relief only, with a line for every 5 metres of height
            float h = P.y / 5., w = max(fwidth(h), 1e-4), five = abs(fract(h / 5. + .5) - .5) * 5.,
                  l = ss(1.6, .5, abs(fract(h + .5) - .5) / w) * .5 * ss(.42, .16, w),
                  l5 = ss(2.2, .9, five / w) * .75 * ss(1.6, .7, w),
                  steep = ss(.004, .02, w * 5. / max(length(dx) + length(dy), 1e-4));  // not on level ground
            alb = mix(alb, base.rgb * (1. - .55 * steep * max(l, l5)) * (.94 + .12 * a.r), bare);
            n.xy *= 1. - bare;
            ao = mix(ao, 1., bare);
        }
        N = normalize(T * n.x + B * n.y + N * sqrt(max(.05, 1. - dot(n.xy, n.xy))));
        vec3 o = shade(P, N, V, alb, .06, .035, ao, 0.);
        if (uMode == 1) o = mix(o, vec3(lum(o)), .75);
        put(o, N);
    })GLSL";

// ---------------------------------------------------------------- grass around the walker: every blade is a bent
// strip, placed on the ground by the graphics card
inline const char* const GRA_VS = R"GLSL(
    uniform mat4 uVP;
    uniform vec3 uEyeV;
    uniform float uTimeV;
    uniform sampler2D uHgt, uNoiseV;
    uniform sampler2DArray uClassV, uGroundV;
    layout(location = 5) in vec2 aTile;  // the first of eight by eight plants
    uniform int uBlades;                 // of one plant
    uniform vec4 uField;                 // distance between plants, where the field begins and ends, width of a blade
    uniform vec4 uLook;  // where the camera looks on the map, how far behind it plants can be seen, size of a pixel
    uniform mat4 uWas;
    uniform float uTimeWas;
    out vec3 vHere, vThere;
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
        return (b.r * 255. + b.g * 65280.) / 150.;
    }
    vec2 windy(vec2 g, float e, float t) {
        float gust = textureLod(uNoiseV, g * .021 - vec2(t * .06, t * .023), 0.).r - .4;
        return vec2(.8, .5) * (gust * .5 + .06 * sin(t * 2.3 + g.x * 1.7 + g.y * 1.3 + e * 6.));
    }
    void main() {
        int plant = gl_VertexID / (15 * uBlades), blade = (gl_VertexID / 15) % uBlades, v = gl_VertexID % 15;
        vec2 here = vec2(uEyeV.x, -uEyeV.z), cell = aTile + vec2(float(plant & 7), float(plant >> 3));
        float a = r1(cell), b = r1(cell + 17.3), f = float(blade);
        float c = r1(cell + 41.7 + f * 3.1), e = r1(cell + 71.9 + f * 5.3), k0 = r1(cell + 7.7 + f * 1.7);
        vec2 g = (cell + vec2(a, b)) * uField.x;
        gl_Position = vec4(2, 2, 2, 1);
        vP = vec3(0);
        vN = vec3(0, 1, 0);
        vCol = vec4(0);
        vHere = vThere = vec3(0, 0, 1);
        float d = distance(g, here);
        if (d > uField.z || d < uField.y || dot(g - here, uLook.xy) < -uLook.z || length(g) > REACH_END - 2.) return;
        vec4 map = spot(g);
        vec2 o0 = map.xy - .5, o1 = floor(o0), o2 = o0 - o1;  // off the paving, the streets and the houses
        ivec3 oi = ivec3(clamp(ivec2(o1), ivec2(0), ivec2(int(SHEET_N) - 2)), int(map.z));
        vec2 off0 = mix(
            mix(texelFetch(uClassV, oi, 0).ba, texelFetch(uClassV, oi + ivec3(1, 0, 0), 0).ba, o2.x),
            mix(texelFetch(uClassV, oi + ivec3(0, 1, 0), 0).ba, texelFetch(uClassV, oi + ivec3(1, 1, 0), 0).ba, o2.x),
            o2.y);
        if (off0.x > .44 || off0.y > .46) return;
        vec4 k = texelFetch(uClassV, ivec3(clamp(map.xy, 0., SHEET_N - 1.), map.z), 0);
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
        if (cl == 1) h *= .6 + 1.1 * textureLod(uNoiseV, g * .31 + .6, 0.).r;
        h *= clamp((uField.z - d) / (uField.z * .25), 0., 1.) *
             clamp((d - uField.y) / 2. + 1. - step(.01, uField.y), 0., 1.);
        if (h < .015) return;
        g += (vec2(c, e) - .5) * uField.x * (wide > 1. ? .35 : 1.5);
        vec2 q = (g + TER_HALF) / TER_CELL;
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
        vec2 wind = windy(g, e, uTimeV) * h, before = windy(g, e, uTimeWas) * h;
        float reach = max(uField.w * wide * (.7 + .6 * e), d * uLook.w * .75) * (1. - .62 * t) * (v == 14 ? 0. : 1.);
        vec2 off = (dr * bend + wind) * t * t + across * side * reach;
        vP = vec3(g.x + off.x, y + h * t * (1. - .18 * t * bend / h) - .01, -(g.y + off.y));
        vec3 up = normalize(vec3(-dr.x * bend * t, h * .55, dr.y * bend * t));
        vN = normalize(up + vec3(across.x, 0, -across.y) * side * .55 + vec3(0, .5, 0));
        map = spot(g);
        vec3 gc = textureLod(uGroundV, vec3(map.xy / SHEET_N, map.z), 0.).rgb;
        vec3 tint = mix(vec3(1), vec3(1.26, 1.1, .7), smoothstep(.5, .75, dry + (e - .5) * .3));
        if (cl < 3) tint *= meadow(uNoiseV, g);
        vCol = vec4(gc * hue * tint * mix(.55, cl == 1 ? 1.25 : 1.45, t) * (.72 + .56 * c), t);
        if (cl != 1 && wide < 2. && r1(cell + 99.1) > .982 && blade == 0 && v > 11)
            vCol.rgb = a > .5 ? vec3(.75, .74, .7) : vec3(.72, .52, .04);
        if (cl == 1 && blade == 0 && v > 11 && r1(cell + 77.7) > .988 && textureLod(uNoiseV, g * .083 + .3, 0.).g < .5)
            vCol.rgb = vec3(.62, .6, .54);  // heads of white clover
        gl_Position = uVP * vec4(vP, 1);
        before = (before - wind) * t * t;
        vHere = (uWas * vec4(vP, 1)).xyw;
        vThere = (uWas * vec4(vP + vec3(before.x, 0, -before.y), 1)).xyw;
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
    uniform vec2 uLod, uBox[TREE_KINDS];  // the second: half size and centre height of the baked view, for every kind
    uniform int uOrtho;
    out vec3 vP;
    out vec3 vT;
    flat out vec3 vR;
    flat out vec3 vU;
    flat out vec3 vF;
    flat out vec2 vI;
    flat out float vOver;
    void main() {
        vec2 q = vec2(float(gl_VertexID & 1) * 2. - 1., float(gl_VertexID >> 1) * 2. - 1.);
        int kind = int(iB.w + .5);
        vec2 box = uBox[kind] * iA.w;
        vec3 c = iA.xyz + vec3(0, box.y, 0);
        vec3 F = uOrtho == 1 ? -uCamF : normalize(uEyeV - c);
        float d = distance(iA.xyz, uEyeV) * (.92 + .16 * fract(iA.x * .37 + iA.z * .71));
        vec3 R = normalize(cross(vec3(0, 1, 0), abs(F.y) > .999 ? vec3(0, 0, 1) : F)), U = cross(F, R);
        float el = asin(clamp(F.y, -1., 1.)) / 1.5707963;
        float fr = clamp(floor(max(el, 0.) * 3. + fract(iA.x * .53 + iA.z * .29) * .999), 0., 3.);
        vP = c + (R * q.x + U * q.y + F * .25) * box.x;
        vOver = 1.7 * box.x * smoothstep(250., 900., d);
        vT = vec3((fract(iB.x * 3.) > .5 ? -q.x : q.x) * .5 + .5, q.y * .5 + .5, float(kind * 4) + fr);
        vR = fract(iB.x * 3.) > .5 ? -R : R;
        vU = U;
        vF = F;
        vI = iB.yz;
        gl_Position = uVP * vec4(vP, 1);
        if (d < uLod.x || d >= uLod.y) gl_Position = vec4(2, 2, 2, 1);
    })GLSL";
inline const char* const IMP_FS = R"GLSL(
    in vec3 vP;
    in vec3 vT;
    flat in vec3 vR;
    flat in vec3 vU;
    flat in vec3 vF;
    flat in vec2 vI;
    flat in float vOver;  // of a wood far away one sees the sunlit crowns: its trees do not shade each other there
    uniform sampler2DArray uImpA, uImpN;
    void main() {
        vec4 t = texture(uImpA, vT);
        if (blended(vI.y)) discard;
        // small pictures of a tree are paler: it would vanish in the distance
        vec2 dot_ = max(abs(dFdx(vT.xy)), abs(dFdy(vT.xy))) * float(textureSize(uImpA, 0).x);
        t.a *= 1. + .3 * max(0., log2(max(dot_.x, dot_.y)));
        if (t.a < .3 || (t.a < .7 && t.a - .3 < grain() * .4)) discard;
        vec3 n = texture(uImpN, vT).xyz * 2. - 1.;
        vec3 N = normalize(vR * n.x + vU * n.y + vF * max(n.z, .05));
        vec3 V = normalize(uEye - vP);
        vec3 alb = t.rgb * t.rgb * mix(vec3(1.12, 1., .8), vec3(.86, .98, .92), vI.x) * (.84 + .32 * fract(vI.x * 13.7));
        gFace = normalize(mix(vF, vec3(0, 1, 0), .4));
        vec3 o = shade(vP + uSun * vOver, N, V, alb, .2, .03, .95, .6);
        if (uMode == 1) o = mix(o, vec3(lum(o)), .75);
        put(o, N);
    })GLSL";
// ---------------------------------------------------------------- depth-only versions
inline const char* const SHA_VS = R"GLSL(
    layout(location = 0) in vec3 aP;
    layout(location = 1) in uvec4 aN;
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
        vM = int(aN.w);
        vA = aC.a * 255.;
#ifdef INST
        float c = cos(iB.x), s = sin(iB.x);
        vec3 l = p * (uKind == 1 ? 1. : iA.w);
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
    flat in vec2 vI;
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
    layout(location = 0) out vec4 oC;  // vK.x: 0 box, 1 text, 2 minimap, 3 ring, 4 picture, 5 stitch, 6 cloth, 7 shadow
    float thread(vec2 p, vec2 a, vec2 b) {
        vec2 d = b - a;
        return length(p - a - d * clamp(dot(p - a, d) / dot(d, d), 0., 1.));
    }
    // A cross-stitch, p in stitches: one thread over the other, round, with its shadow on the cloth.
    // web/index.html draws them the same way.
    vec4 crossStitch(vec2 p, vec3 c, float dots, float r) {
        float d1 = thread(p, vec2(.13, .87), vec2(.87, .13)), d2 = thread(p, vec2(.13), vec2(.87)),
              a1 = clamp(.5 - (d1 - r) * dots, 0., 1.), a2 = clamp(.5 - (d2 - r) * dots, 0., 1.),
              s1 = .56 + .36 * sqrt(max(1. - d1 * d1 / (r * r), 0.)),
              s2 = .7 + .48 * sqrt(max(1. - d2 * d2 / (r * r), 0.));
        p -= vec2(.05, .1);
        float d = min(thread(p, vec2(.13, .87), vec2(.87, .13)), thread(p, vec2(.13), vec2(.87))),
              s = .34 * clamp(1. - (d - r * .6) / .2, 0., 1.), a = 1. - (1. - a1) * (1. - a2), all = a + s * (1. - a);
        return vec4(mix(vec3(.235, .17, .11), min(c * mix(s1, s2, a2), 1.), a / max(all, 1e-3)), all);
    }
    vec3 cloth(vec2 p, vec3 c, float t) {  // threads of t dots, over and under
        vec2 k = floor(p / t), f = p / t - k - .5;
        bool over = mod(k.x + k.y, 2.) < .5;
        float q = over ? f.x : f.y, s = 1. - .62 * q * q;
        s += (fract(sin(mod(over ? k.x : k.y + 31., 64.) * 12.9898) * 43758.5453) - .5) * .05;
        if (abs(f.x) > .36 && abs(f.y) > .36) s *= .8;
        return c * mix(.94, s, ss(1., 2., t));
    }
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
        } else if (vK.x < 3.5) {
            vec2 q = vT;
            float r = length(q);
            oC = vec4(vC.rgb, vC.a * clamp(vK.y - r + .5, 0., 1.) * clamp(r - vK.z + .5, 0., 1.));
        } else if (vK.x < 4.5) {
            vec4 c = texture(uMini, vT);
            oC = vec4(c.rgb / max(c.a, 1e-3), c.a * vC.a);
        } else if (vK.x < 5.5) {
            oC = crossStitch(vT, vC.rgb, vK.y, vK.z);
            oC.a *= vC.a;
        } else if (vK.x < 6.5) {
            vec3 c = cloth(vT, vC.rgb, vK.y * .5);
            if (vK.z > 0.) c *= 1.09 - .3 * length((vT / vK.zw - vec2(.42, .36)) * vec2(1.05, .95));  // a lamp above it
            oC = vec4(c, vC.a);
        } else {
            vec2 q = 1. - vec2(ss(-vK.w, vK.w, abs(vT.x) - vK.y), ss(-vK.w, vK.w, abs(vT.y) - vK.z));
            oC = vec4(vC.rgb, vC.a * q.x * q.y);
        }
    })GLSL";
}  // namespace glsl
}  // namespace vv
