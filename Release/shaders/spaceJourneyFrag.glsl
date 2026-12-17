#version 450 core
// The space journey (SpaceJourney.h): the background of the whole level.
// The C++ side decides what is in the sky (random planets, a black hole, an asteroid, the nebula colors) and sends it here.
// Everything here is in world units, the same as the game: the screen is about 14 units tall, x = 0 in the middle.
//
// Two passes with this one shader:
//   pass 0, a SMALL picture: the nebula (soft), the sun's glow and the black hole (ray traced, the heavy part)
//   pass 1, FULL size: that picture stretched, the stars, then the planets and the asteroid with the real
//           textures (textures/space, from Solar System Scope, CC BY 4.0), so they stay sharp, then the space dust
in vec2 uv;
out vec4 fragColor;

uniform float time;       // seconds, moves every animation
uniform float journey;    // how far we have flown, moves the stars and the dust
uniform float shipY;      // the ship's height, shifts the layers a little for depth
uniform vec2  view;       // the size of the screen in world units (width, height)
uniform float fade;       // 0..1, the whole sky fades in after the warp
uniform float bodyFade;   // 0..1, the planets, the sun, the black hole and the asteroid (off in the intro and the logos)
uniform float warp;
uniform float holeSharp;  // 1 = the black hole is traced at full size in pass 1 (sharp: Sky High and Ultra), 0 = in the small pass 0 (cheap)       // 0..1, the hyperspace jump in this same sky: the stars stretch into streaks, the planets fade away
uniform float pixWorld;   // how many world units one pixel of this pass covers (picks the texture detail)

uniform int   bodyCount;  // planets and black holes on screen now (up to 6)
uniform vec4  bodyA[6];   // x, y, radius, kind (0 sun, 1 rocky/lava, 2 gas giant, 3 ice giant, 4 ringed, 5 black hole)
uniform vec4  bodyB[6];   // spin speed, tilt, random seed, color shift
uniform vec3  nebA;       // the two nebula colors (they change slowly during the level)
uniform vec3  nebB;
uniform float nebSeed;    // a new nebula shape after a change
uniform vec4  comet;      // the asteroid: x, y, direction x, direction y
uniform float cometOn;
uniform int   passMode;
uniform sampler2D sky;    // pass 1 reads the small picture here (alpha = where the black hole covers the stars)

// the real textures (equirectangular maps: the whole planet unrolled, 2:1)
uniform sampler2D texSun;
uniform sampler2D texVenus;   // the lava world
uniform sampler2D texMars;    // the rocky desert world
uniform sampler2D texGas;     // Jupiter
uniform sampler2D texNeptune;
uniform sampler2D texUranus;
uniform sampler2D texSaturn;
uniform sampler2D texRing;    // Saturn's ring: one row, inside to outside, alpha = how see-through
uniform sampler2D texMoon;    // moons and the asteroid
uniform sampler2D texMercury;

const float PI = 3.14159265;
const vec3  kSunDir = vec3(-0.7, 0.45, 0.55) / 1.0124;   // the light comes from the top left (where the sun starts)

float h21(vec2 p){ p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float vnoise(vec2 p){ vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
  return mix(mix(h21(i), h21(i + vec2(1, 0)), f.x), mix(h21(i + vec2(0, 1)), h21(i + vec2(1, 1)), f.x), f.y); }
float fbm(vec2 p){ float s = 0.0, a = 0.5; for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = p * 2.03 + vec2(1.7, 9.2); a *= 0.5; } return s; }
vec3 hueShift(vec3 c, float a){   // turns a color around the color wheel (small amounts: every planet a bit different)
  const vec3 k = vec3(0.57735);
  float ca = cos(a); return c * ca + cross(k, c) * sin(a) + k * dot(k, c) * (1.0 - ca);
}

vec3 starField(vec2 p, float cell, float size, float density, float tw){
  vec2 g = p / cell; vec2 id = floor(g); vec2 f = fract(g) - 0.5;
  float r = h21(id); if (r > density) return vec3(0.0);
  vec2 o = vec2(h21(id + 3.1), h21(id + 7.7)) - 0.5; float d = length(f - o * 0.7);
  float b = smoothstep(size, 0.0, d) * (0.55 + 0.45 * sin(time * tw + r * 40.0));
  return mix(vec3(0.7, 0.8, 1.0), vec3(1.0, 0.85, 0.7), h21(id + 1.3)) * b;
}

// ---------- textured balls ----------
// Reads a planet map at the surface normal n. spin turns it (the planet rotates), tilt leans its axis.
// The detail level is worked out from the size on screen, so far away planets do not shimmer.
vec3 mapRead(sampler2D t, vec3 n, float spin, float tilt, float R){
  float ct = cos(tilt), st = sin(tilt);
  vec3 m = vec3(ct * n.x + st * n.y, -st * n.x + ct * n.y, n.z);
  float lon = atan(m.x, m.z) + time * spin;
  float lat = asin(clamp(m.y, -1.0, 1.0));
  vec2 tuv = vec2(lon / (2.0 * PI), 0.5 - lat / PI);
  float lod = log2(max(1.0, 326.0 * pixWorld / (R * max(n.z, 0.2))));   // 326 = 2048 texels / (2 pi)
  return textureLod(t, tuv, lod).rgb;
}
// light on the surface: a soft line between day and night, almost black at night, like a real photo
float dayLight(vec3 n){ float d = dot(n, kSunDir); return smoothstep(-0.12, 0.35, d) * (0.25 + 0.75 * max(d, 0.0)); }
// the thin air around a planet: a bright rim on the lit side
vec3 airRim(vec3 n, vec3 air){ float f = pow(1.0 - n.z, 3.0); return air * f * (0.15 + 1.1 * smoothstep(-0.2, 0.6, dot(n, kSunDir))); }

// inside the ball? n = surface normal, edge = 0..1 smooth edge (no jagged outline), halo = the air glow just outside
bool ballAt(vec2 p, vec2 c, float R, out vec3 n, out float edge, out float halo){
  vec2 q = (p - c) / R; float d = length(q);
  float aa = 1.5 * pixWorld / R;
  edge = smoothstep(1.0, 1.0 - aa, d);
  halo = smoothstep(1.06, 1.0, d) * step(1.0 - aa, d);
  vec2 qq = q / max(d, 1.0);
  n = vec3(qq, sqrt(max(0.0, 1.0 - dot(qq, qq))));
  return d < 1.0 + aa;
}

// one planet (kinds 1 to 4). Returns the color and how much it covers (alpha).
vec4 planet(vec2 p, vec2 c, float R, int kind, float spin, float tilt, float seed, float hue){
  vec3 n; float edge, halo;
  bool in_ = ballAt(p, c, R, n, edge, halo);
  float variant = fract(seed * 0.618);
  vec3 air;
  vec3 col = vec3(0.0);
  if (!in_ && halo <= 0.0) return vec4(0.0);
  vec3 lightN = n;
  if (kind == 1) {
    if (variant < 0.34) {                      // lava world (Venus' surface): dark crust, glowing cracks that pulse
      vec3 t = mapRead(texVenus, n, spin, tilt, R);
      float L = dot(t, vec3(0.33));
      col = t * vec3(0.55, 0.42, 0.36) * dayLight(n);
      float crack = pow(1.0 - clamp(L * 1.6, 0.0, 1.0), 5.0);
      col += vec3(1.0, 0.32, 0.06) * crack * (0.7 + 0.3 * sin(time * 1.7 + L * 20.0)) * 1.4;
      air = vec3(1.0, 0.45, 0.15) * 0.5;
    } else if (variant < 0.67) {               // rocky desert world (Mars)
      col = hueShift(mapRead(texMars, n, spin, tilt, R), hue * 0.15) * dayLight(n);
      air = vec3(1.0, 0.6, 0.45) * 0.35;
    } else {                                   // bare cratered world (Mercury), no air
      col = hueShift(mapRead(texMercury, n, spin, tilt, R), hue * 0.1) * dayLight(n);
      air = vec3(0.6, 0.6, 0.65) * 0.08;
    }
  } else if (kind == 2) {                      // gas giant (Jupiter), each one a little different
    vec3 t = mapRead(texGas, n, spin, tilt * 0.3, R);
    col = hueShift(t, hue * 0.35) * dayLight(n) * mix(0.7, 1.0, pow(n.z, 0.5));   // the edge is a bit darker (thick air)
    air = vec3(0.9, 0.8, 0.65) * 0.3;
  } else if (kind == 3) {                      // ice giant (Neptune or Uranus)
    vec3 t = variant < 0.5 ? mapRead(texNeptune, n, spin, tilt, R) : mapRead(texUranus, n, spin, tilt, R);
    col = hueShift(t, hue * 0.2) * dayLight(n) * mix(0.75, 1.0, pow(n.z, 0.5));
    air = vec3(0.45, 0.75, 1.0) * 0.6;
  } else {                                     // ringed planet (Saturn)
    vec3 t = mapRead(texSaturn, n, spin, 0.0, R);
    col = hueShift(t, hue * 0.3) * dayLight(n) * mix(0.75, 1.0, pow(n.z, 0.5));
    air = vec3(0.95, 0.85, 0.65) * 0.25;
  }
  col += airRim(n, air);
  vec4 body = vec4(col, edge);
  vec4 glow = vec4(air * halo * 0.6 * smoothstep(-0.3, 0.5, dot(vec3((p - c) / R, 0.0), kSunDir)), 0.0);
  return in_ ? body + glow * (1.0 - edge) : glow;
}

// Saturn's ring around a planet: front = the half in front of the planet, else the back half
vec4 ringAt(vec2 p, vec2 c, float R, float tilt, bool front){
  vec2 q = p - c;
  vec2 rq = vec2(q.x * cos(tilt) + q.y * sin(tilt), -q.x * sin(tilt) + q.y * cos(tilt)) / R;
  if ((rq.y <= 0.0) != front) return vec4(0.0);
  float rd = length(rq * vec2(1.0, 4.3));
  float u = (rd - 1.24) / (2.27 - 1.24);
  if (u < 0.0 || u > 1.0) return vec4(0.0);
  vec4 t = textureLod(texRing, vec2(u, 0.5), 0.0);
  // the ring turns: clumps and gaps in the ice travel around, the inner part faster (like real rings)
  float ang = atan(rq.y * 4.3, rq.x);
  float speed = 0.35 / pow(max(rd, 1.0), 1.5);
  float clumps = 0.8 + 0.4 * vnoise(vec2(ang * 9.0 - time * speed * 9.0, u * 38.0));
  t.rgb *= clumps; t.a = clamp(t.a * (0.85 + 0.3 * clumps), 0.0, 1.0);
  float shadow = 1.0;
  if (!front && abs(rq.x) < 1.0) shadow = 0.35;                    // the planet's shadow falls on the back of the ring
  float a = t.a * 0.9;
  return vec4(t.rgb * (0.85 * shadow), a);
}

// a small moon (textured, lit like the planets)
vec4 moonAt(vec2 p, vec2 c, float R, sampler2D t, float spin){
  vec3 n; float edge, halo;
  if (!ballAt(p, c, R, n, edge, halo)) return vec4(0.0);
  return vec4(mapRead(t, n, spin, 0.2, R) * 0.9 * dayLight(n), edge);
}

// the sun: the real sun texture, slowly boiling, darker toward the edge (limb darkening), very bright for the glow
vec4 sunDisk(vec2 p, vec2 c, float R){
  vec3 n; float edge, halo;
  if (!ballAt(p, c, R, n, edge, halo)) return vec4(0.0);
  vec3 a = mapRead(texSun, n, 0.04, 0.0, R), b = mapRead(texSun, n, -0.03, 0.4, R);
  vec3 t = mix(a, b, 0.5 + 0.5 * sin(time * 0.3));
  float limb = pow(n.z, 0.45);
  vec3 col = (t * 1.4 + vec3(0.35, 0.22, 0.08)) * mix(vec3(1.0, 0.45, 0.15), vec3(1.0, 0.95, 0.85), limb) * (0.6 + 1.2 * limb);
  return vec4(col, edge);
}

// the asteroid: a lumpy rock that tumbles, dark like real asteroids, lit from the sun's side
vec4 asteroid(vec2 p){
  const float AR = 0.55;
  vec2 q = (p - comet.xy) / AR;
  float a = atan(q.y, q.x);
  float spin = time * 0.5;
  float lump = 1.0 + 0.16 * (vnoise(vec2(a * 1.1 + spin, 3.0)) - 0.5) * 2.0 + 0.06 * (vnoise(vec2(a * 3.0 - spin, 8.0)) - 0.5) * 2.0;
  float d = length(q) / lump;
  float aa = 1.5 * pixWorld / AR;
  if (d > 1.0 + aa) return vec4(0.0);
  float edge = smoothstep(1.0, 1.0 - aa, d);
  vec2 qq = q / lump / max(d, 1.0);
  vec3 n = vec3(qq, sqrt(max(0.0, 1.0 - dot(qq, qq))));
  // the rock surface: the moon map tumbling around a slanted axis, plus a second, finer layer
  vec3 t = mapRead(texMoon, n, 0.35, 0.8, AR) * 0.6 + mapRead(texMercury, n.yxz, -0.2, 0.3, AR * 0.5) * 0.4;
  float L = dot(t, vec3(0.33));
  // bumps: brighter or darker depending on how the craters face the light
  vec3 bn = normalize(n + vec3(dFdx(L), dFdy(L), 0.0) * 6.0);
  vec3 col = t * vec3(0.62, 0.56, 0.5) * (smoothstep(-0.05, 0.4, dot(bn, kSunDir)) * (0.2 + 0.8 * max(dot(bn, kSunDir), 0.0)) + 0.02);
  return vec4(col, edge);
}

// ---------- the black hole, ray traced (Gargantua, like Interstellar) ----------
// Every pixel near the hole sends a light ray from the camera and follows it while gravity bends it
// (Schwarzschild black hole, units where the event horizon radius is 1). The ray can cross the flat disk
// in front, behind (bent over the top: the famous arc) and under the hole, or fall into the hole.
// Like the movie, no Doppler: the disk is the same warm color on both sides.
const float kCamDist = 22.0;      // camera distance from the hole
const float kIncl    = 0.09;      // how far the camera sits above the disk plane (radians), nearly edge-on like the film
const float kShadowB = 2.598;     // apparent radius of the hole's shadow (sqrt(27)/2), our body radius R maps to this
const float kDiskIn  = 2.6, kDiskOut = 8.5;

vec3 diskColor(float r, float ang, float hue){
  float t = clamp((r - kDiskIn) / (kDiskOut - kDiskIn), 0.0, 1.0);
  float spin = ang + time * 0.9 * pow(kDiskIn / r, 1.5);                 // the inside turns faster (Kepler)
  // hot clumps and streaks that travel around the disk (this is what you see moving)
  // long smooth bands that travel around (like the film), not fine grain: clumps stretched along the orbit
  float clumps = 0.6 + 0.4 * vnoise(vec2(spin * 3.0, r * 1.6));
  float streak = 0.9 + 0.1 * vnoise(vec2(spin * 6.0, r * 7.0));
  vec3 hot = mix(vec3(1.0, 0.93, 0.80), vec3(1.0, 0.55, 0.20), smoothstep(0.0, 0.9, t));
  float glow = smoothstep(0.0, 0.08, t) * pow(1.0 - t, 2.2) * 2.6;
  return hueShift(hot, hue * 0.4) * glow * clumps * streak;
}

vec4 traceHole(vec2 q, float hue){
  float si = sin(kIncl), ci = cos(kIncl);
  vec3 cam = vec3(0.0, kCamDist * si, kCamDist * ci);
  vec3 fwd = -normalize(cam);
  vec3 right = normalize(cross(fwd, vec3(0.0, 1.0, 0.0)));
  vec3 up = cross(right, fwd);
  vec2 b = q * kShadowB;                                     // where the ray passes the hole
  vec3 dir = normalize(fwd + (right * b.x + up * b.y) / kCamDist);
  vec3 pos = cam;
  vec3 h = cross(pos, dir); float h2 = dot(h, h);
  vec3 col = vec3(0.0); float alpha = 0.0;
  float closest = 1e9;
  for (int i = 0; i < 160; i++) {
    float r2 = dot(pos, pos); float r = sqrt(r2);
    closest = min(closest, r);
    if (r < 1.0) break;
    if (r > kCamDist * 1.6 && dot(pos, dir) > 0.0) break;
    float dt = clamp(0.06 * r, 0.03, 1.2);
    vec3 acc = -1.5 * h2 * pos / (r2 * r2 * r);
    vec3 npos = pos + dir * dt;
    dir = normalize(dir + acc * dt);
    if (pos.y * npos.y < 0.0) {                              // crossing the disk plane
      float k = pos.y / (pos.y - npos.y);
      vec3 hit = mix(pos, npos, k);
      float rr = length(hit.xz);
      if (rr > kDiskIn && rr < kDiskOut) {
        vec3 dc = diskColor(rr, atan(hit.z, hit.x), hue);
        float a = clamp(length(dc) * 0.9, 0.0, 0.95);
        col += dc * (1.0 - alpha);
        alpha += a * (1.0 - alpha);
      }
    }
    pos = npos;
    if (alpha > 0.98) break;
  }
  // the shadow: soft for one pixel instead of a hard jagged edge
  float shadow = smoothstep(1.35, 1.0, closest);
  alpha = max(alpha, shadow);
  return vec4(col, alpha);
}

// GRAVITY: heavy things bend the light behind them, so the nebula, stars and dust curve around them
vec2 gravityBend(vec2 p){
  vec2 bend = vec2(0.0);
  for (int i = 0; i < bodyCount; i++) {
    float kind = bodyA[i].w, R = bodyA[i].z;
    float mass = kind > 4.5 ? 4.5 : (kind > 1.5 ? 0.35 * R : 0.12 * R);
    vec2 d = p - bodyA[i].xy; float l = max(length(d), kind > 4.5 ? 0.6 : R);
    bend += d / l * (mass / l);
  }
  return bend;
}

void main(){
  vec2 p = (uv - 0.5) * view;     // world units, like the game
  vec2 p0 = p;
  vec2 bend = gravityBend(p);

  if (passMode == 0) {
    // ---- the small picture: nebula, the sun's glow, the black hole ----
    p -= bend;
    float cover = 0.0;
    vec2 pn = p * 0.11 + vec2(journey * 0.006, shipY * 0.004);
    pn.x /= 1.0 + warp * 5.0;                                    // in the jump the nebula smears sideways
    float sw = time * 0.02;
    float n1 = fbm(pn + fbm(pn * 0.7 + vec2(3.0, sw)) * 0.9 + nebSeed);
    float n2 = fbm(pn * 1.6 + 10.0 - sw + nebSeed);
    vec3 col = vec3(0.008, 0.010, 0.025);
    col += nebA * smoothstep(0.42, 0.95, n1) * 0.6;
    col += nebB * smoothstep(0.48, 1.00, n2) * 0.5;
    p = p0;
    for (int i = 0; i < bodyCount; i++) {
      vec2 c = bodyA[i].xy; float R = bodyA[i].z; int kind = int(bodyA[i].w + 0.5);
      if (warp > 0.6) continue;              // in the jump only the streaks and the nebula (the bodies are left behind)
      if (kind == 0) {                       // the sun's soft glow (the disk itself is drawn sharp in pass 1)
        vec2 q = p - c; float d = length(q) / R; float a = atan(q.y, q.x);
        float rays = 0.5 + 0.5 * sin(a * 12.0 + time * 0.3) * sin(a * 7.0 - time * 0.2);
        col += (vec3(1.0, 0.72, 0.38) * (0.9 / (1.0 + d * d * 1.5)) * 0.55 + vec3(1.0, 0.6, 0.3) * rays * 0.08 / (1.0 + d * d * 0.4)) * bodyFade;
      } else if (kind == 5) {
        vec2 q = (p - c) / R;
        if (holeSharp < 0.5 && dot(q, q) < 12.0 && bodyFade > 0.01) {   // the cheap way (sharp: drawn in pass 1)
          vec4 bh = traceHole(q, bodyB[i].w) * bodyFade;
          col = col * (1.0 - bh.a) + bh.rgb;
          cover = max(cover, bh.a);
        }
      }
    }
    fragColor = vec4(col * fade, cover);
    return;
  }

  // ---- full size: the small picture, the stars, the textured planets, the asteroid, the dust ----
  vec4 sk = texture(sky, uv);
  vec2 pb = p - bend;
  // the jump: the star field is stretched along x, so every star becomes a long streak, brighter and bluer
  float stretch = 1.0 + warp * warp * 45.0;
  vec2 s1 = pb + vec2(journey * 0.25, shipY * 0.01); s1.x /= stretch;
  vec2 s2 = pb + vec2(journey * 0.6,  shipY * 0.03); s2.x /= stretch;
  vec3 st = starField(s1, 0.55, 0.06, 0.55 + warp * 0.4, 2.0) * 0.55   // more stars in the jump: the stretch spreads them out
          + starField(s2, 1.4,  0.07, 0.35 + warp * 0.5, 3.0);
  st *= mix(vec3(1.0), vec3(0.85, 0.95, 1.5), warp) * (1.0 + warp * 1.5);
  vec3 col = sk.rgb + st * (1.0 - sk.a) * fade;
  float hole = sk.a;
  // the sharp black hole: traced for every screen pixel around it (only there, so the cost stays small)
  if (holeSharp > 0.5 && bodyFade > 0.01 && warp < 0.98) {
    for (int i = 0; i < bodyCount; i++) {
      if (int(bodyA[i].w + 0.5) != 5) continue;
      vec2 q = (p - bodyA[i].xy) / bodyA[i].z;
      if (dot(q, q) > 12.0) continue;
      vec4 bh = traceHole(q, bodyB[i].w) * bodyFade * (1.0 - smoothstep(0.15, 0.85, warp));
      col = col * (1.0 - bh.a) + bh.rgb * fade;
      hole = max(hole, bh.a);
    }
  }
  float covered = 0.0;   // how much a planet covers this pixel (the dust is fainter over planets)

  vec3 colNoBodies = col;   // the jump fades the planets out (they are left behind)
  for (int i = 0; i < bodyCount; i++) {
    vec2 c = bodyA[i].xy; float R = bodyA[i].z; int kind = int(bodyA[i].w + 0.5);
    if (kind == 5 || warp > 0.98) continue;
    vec2 d = p - c;
    if (dot(d, d) > R * R * (kind == 4 ? 5.3 : (kind == 2 ? 4.6 : 1.2))) continue;   // far from this one: nothing to do (cheap)
    float spin = bodyB[i].x, tilt = bodyB[i].y, seed = bodyB[i].z, hue = bodyB[i].w;
    if (kind == 0) { vec4 s = sunDisk(p, c, R); col = mix(col, s.rgb * fade, s.a); continue; }
    if (kind == 4) { vec4 r = ringAt(p, c, R, tilt, false); col = mix(col, r.rgb * fade, r.a); }
    // the gas giant's two moons go around it: behind the planet on one half of the orbit, in front on the other
    vec2 m1 = vec2(0.0), m2 = vec2(0.0); float z1 = 0.0, z2 = 0.0;
    if (kind == 2) {
      float a1 = time * 0.12 + seed, a2 = time * 0.08 + seed * 2.0;
      m1 = c + vec2(cos(a1) * R * 1.55, sin(a1) * R * 0.22); z1 = sin(a1);
      m2 = c + vec2(cos(a2) * R * 2.0,  sin(a2) * R * 0.3);  z2 = sin(a2);
      if (z1 < 0.0) { vec4 m = moonAt(p, m1, R * 0.11, texMoon, 0.05);    col = mix(col, m.rgb * fade, m.a); }
      if (z2 < 0.0) { vec4 m = moonAt(p, m2, R * 0.075, texMercury, 0.04); col = mix(col, m.rgb * fade, m.a); }
    }
    vec4 pl = planet(p, c, R, kind, spin, tilt, seed, hue);
    col = mix(col, pl.rgb * fade, pl.a) + pl.rgb * fade * (pl.a <= 0.0 ? 1.0 : 0.0);
    covered = max(covered, pl.a);   // alpha 0 = only the air glow, added
    if (kind == 4) { vec4 r = ringAt(p, c, R, tilt, true); col = mix(col, r.rgb * fade, r.a); }
    if (kind == 2) {
      if (z1 >= 0.0) { vec4 m = moonAt(p, m1, R * 0.11, texMoon, 0.05);    col = mix(col, m.rgb * fade, m.a); }
      if (z2 >= 0.0) { vec4 m = moonAt(p, m2, R * 0.075, texMercury, 0.04); col = mix(col, m.rgb * fade, m.a); }
    }
  }

  col = mix(colNoBodies, col, (1.0 - smoothstep(0.15, 0.85, warp)) * bodyFade);

  if (cometOn > 0.5 && warp < 0.5 && bodyFade > 0.5) { vec4 a = asteroid(p); col = mix(col, a.rgb * fade, a.a); }

  // the space dust (in front of everything, but not inside the black hole's shadow)
  vec2 pd = p0 - bend * 1.6 + vec2(journey * 2.0, shipY * 0.15);
  vec2 g = vec2(pd.x / (6.0 * (1.0 + warp * 6.0)), pd.y / 0.6); vec2 id = floor(g); vec2 f = fract(g);   // the dust lines get long in the jump
  if (h21(id) < 0.10 + warp * 0.15) { float y = abs(f.y - 0.5);
    col += vec3(0.5, 0.6, 0.8) * smoothstep(0.08, 0.0, y) * smoothstep(0.0, 0.6, f.x) * smoothstep(1.0, 0.6, f.x) * (0.22 + warp * 0.5) * fade * (1.0 - hole) * (1.0 - 0.85 * covered); }
  fragColor = vec4(col, 1.0);
}
