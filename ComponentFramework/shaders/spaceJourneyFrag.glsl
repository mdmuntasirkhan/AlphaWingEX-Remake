#version 450 core
// The space journey (SpaceJourney.h): the background of the whole level, made only from math (no image files).
// The C++ side decides what is in the sky (random planets, a black hole, comets, the nebula colors) and sends it here.
// Everything here is in world units, the same as the game: the screen is about 14 units tall, x = 0 in the middle.
in vec2 uv;
out vec4 fragColor;

uniform float time;       // seconds, moves every animation
uniform float journey;    // how far we have flown, moves the stars and the dust
uniform float shipY;      // the ship's height, shifts the layers a little for depth
uniform vec2  view;       // the size of the screen in world units (width, height)
uniform float fade;       // 0..1, the whole sky fades in after the warp

uniform int   bodyCount;  // planets and black holes on screen now (up to 6)
uniform vec4  bodyA[6];   // x, y, radius, kind (0 sun, 1 lava, 2 gas giant, 3 ice, 4 ringed, 5 black hole)
uniform vec4  bodyB[6];   // spin speed, tilt, random seed, color shift
uniform vec3  nebA;       // the two nebula colors (they change slowly during the level)
uniform vec3  nebB;
uniform float nebSeed;    // a new nebula shape after a change
uniform vec4  comet;      // head x, head y, direction x, direction y
uniform float cometOn;
uniform int   passMode;   // 0 = the slow part (nebula, planets, comet) into a small picture,
                          // 1 = full size: that small picture stretched + the stars and dust (sharp, and cheap)
uniform sampler2D sky;    // pass 1 reads the small picture here (alpha = where a planet covers the stars)

float h21(vec2 p){ p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float vnoise(vec2 p){ vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
  return mix(mix(h21(i), h21(i + vec2(1, 0)), f.x), mix(h21(i + vec2(0, 1)), h21(i + vec2(1, 1)), f.x), f.y); }
float fbm(vec2 p){ float s = 0.0, a = 0.5; for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = p * 2.03 + vec2(1.7, 9.2); a *= 0.5; } return s; }

vec3 starField(vec2 p, float cell, float size, float density, float tw){
  vec2 g = p / cell; vec2 id = floor(g); vec2 f = fract(g) - 0.5;
  float r = h21(id); if (r > density) return vec3(0.0);
  vec2 o = vec2(h21(id + 3.1), h21(id + 7.7)) - 0.5; float d = length(f - o * 0.7);
  float b = smoothstep(size, 0.0, d) * (0.55 + 0.45 * sin(time * tw + r * 40.0));
  return mix(vec3(0.7, 0.8, 1.0), vec3(1.0, 0.85, 0.7), h21(id + 1.3)) * b;
}

// a lit ball: true inside (gives the surface normal), rim = the glow just outside
bool ball(vec2 p, vec2 c, float R, out vec3 n, out float rim){
  vec2 q = (p - c) / R; float d = dot(q, q); rim = 0.0; n = vec3(0.0, 0.0, 1.0);
  if (d >= 1.0) { rim = smoothstep(1.25, 1.0, sqrt(d)); return false; }
  n = vec3(q, sqrt(1.0 - d)); return true;
}
float sunLight(vec3 n){ return clamp(dot(n, normalize(vec3(-0.7, 0.45, 0.55))), 0.0, 1.0); }
vec3 hueShift(vec3 c, float a){   // turns a color around the color wheel (gives every planet its own colors)
  const vec3 k = vec3(0.57735);
  float ca = cos(a); return c * ca + cross(k, c) * sin(a) + k * dot(k, c) * (1.0 - ca);
}

// The surfaces. lon turns with time, so every planet really rotates.
vec3 gasGiant(vec3 n, float spin, float seed, vec3 a, vec3 b){
  float lon = atan(n.x, n.z) + time * spin, lat = n.y;
  float bands = fbm(vec2(lon * 1.5 + seed, lat * 9.0 + fbm(vec2(lon * 2.0, lat * 4.0) + seed) * 1.5));
  vec3 c = mix(a, b, smoothstep(0.3, 0.7, bands));
  vec2 sd = vec2(mod(lon + seed * 7.0, 6.28318) - 3.14, (lat + 0.25) * 2.4);   // the storm turns with the planet
  return mix(c, vec3(0.75, 0.25, 0.15), smoothstep(0.35, 0.15, length(sd * vec2(0.8, 1.6))) * 0.8);
}
vec3 lavaWorld(vec3 n, float spin, float seed){
  float lon = atan(n.x, n.z) + time * spin;
  vec2 q = vec2(lon * 2.0, n.y * 3.0) + seed;
  float crust = fbm(q * 1.6);
  float crack = 1.0 - smoothstep(0.0, 0.06, abs(fbm(q * 2.3 + 3.0) - 0.5));
  float pulse = 0.6 + 0.4 * sin(time * 2.0 + crust * 8.0);
  return mix(vec3(0.12, 0.06, 0.05), vec3(0.25, 0.12, 0.08), crust) + vec3(1.0, 0.35, 0.05) * crack * pulse * 1.4;
}
vec3 iceWorld(vec3 n, float spin, float seed){
  float lon = atan(n.x, n.z) + time * spin;
  return mix(vec3(0.55, 0.75, 0.95), vec3(0.9, 0.97, 1.0), fbm(vec2(lon * 2.5, n.y * 5.0) + seed));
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

  if (passMode == 1) {
    // full size: the small picture, then the stars (hidden where a planet covers them) and the dust on top
    vec4 sk = texture(sky, uv);
    vec2 pb = p - bend;
    vec3 st = starField(pb + vec2(journey * 0.25, shipY * 0.01), 0.55, 0.06, 0.55, 2.0) * 0.55
            + starField(pb + vec2(journey * 0.6,  shipY * 0.03), 1.4,  0.07, 0.35, 3.0);
    vec3 col = sk.rgb + st * (1.0 - sk.a) * fade;
    vec2 pd = p0 - bend * 1.6 + vec2(journey * 2.0, shipY * 0.15);
    vec2 g = vec2(pd.x / 6.0, pd.y / 0.6); vec2 id = floor(g); vec2 f = fract(g);
    if (h21(id) < 0.10) { float y = abs(f.y - 0.5);
      col += vec3(0.5, 0.6, 0.8) * smoothstep(0.08, 0.0, y) * smoothstep(0.0, 0.6, f.x) * smoothstep(1.0, 0.6, f.x) * 0.22 * fade; }
    fragColor = vec4(col, 1.0);
    return;
  }
  p -= bend;
  float cover = 0.0;   // 1 where a planet (or the black hole, or the sun) hides the stars behind it

  // 1. the nebula (very far, moves slowly, swirls, colors come from the C++ side)
  vec2 pn = p * 0.11 + vec2(journey * 0.006, shipY * 0.004);
  float sw = time * 0.02;
  float n1 = fbm(pn + fbm(pn * 0.7 + vec2(3.0, sw)) * 0.9 + nebSeed);
  float n2 = fbm(pn * 1.6 + 10.0 - sw + nebSeed);
  vec3 col = vec3(0.008, 0.010, 0.025);
  col += nebA * smoothstep(0.42, 0.95, n1) * 0.6;
  col += nebB * smoothstep(0.48, 1.00, n2) * 0.5;

  // 2. the stars are added in pass 1, at full size

  // 3. the bodies, drawn where they really are
  p = p0;
  for (int i = 0; i < bodyCount; i++) {
    vec2 c = bodyA[i].xy; float R = bodyA[i].z; int kind = int(bodyA[i].w + 0.5);
    float spin = bodyB[i].x, tilt = bodyB[i].y, seed = bodyB[i].z, hue = bodyB[i].w;
    vec3 n; float rim;
    if (kind == 0) {                       // the sun: a glowing disk with turning rays
      vec2 q = p - c; float d = length(q) / R; float a = atan(q.y, q.x);
      float rays = 0.5 + 0.5 * sin(a * 12.0 + time * 0.6) * sin(a * 7.0 - time * 0.4);
      col += vec3(1.0, 0.75, 0.4) * (0.9 / (1.0 + d * d * 1.5)) * 0.6 + vec3(1.0, 0.6, 0.3) * rays * 0.15 / (1.0 + d * d * 0.4);
      col = mix(col, vec3(1.0, 0.95, 0.85), smoothstep(1.0, 0.82, d)); cover = max(cover, smoothstep(1.0, 0.82, d));
    } else if (kind == 1) {                // lava world: glowing cracks that pulse
      if (ball(p, c, R, n, rim)) { col = lavaWorld(n, spin, seed) * (0.25 + 0.85 * sunLight(n)); cover = 1.0; }
      else col += vec3(1.0, 0.35, 0.05) * rim * 0.25;
    } else if (kind == 2) {                // gas giant with a storm and two moons
      float a1 = time * 0.25 + seed, a2 = time * 0.17 + seed * 2.0;
      vec2 m1 = c + vec2(cos(a1) * R * 1.45, sin(a1) * R * 0.25); float z1 = sin(a1);
      vec2 m2 = c + vec2(cos(a2) * R * 1.8,  sin(a2) * R * 0.33); float z2 = sin(a2);
      vec3 mn; float mr;
      if (z1 < 0.0 && ball(p, m1, R * 0.12, mn, mr)) cover = 1.0, col = vec3(0.75, 0.72, 0.7) * (0.15 + 0.85 * sunLight(mn));
      if (z2 < 0.0 && ball(p, m2, R * 0.08, mn, mr)) cover = 1.0, col = vec3(0.8, 0.6, 0.45) * (0.15 + 0.85 * sunLight(mn));
      if (ball(p, c, R, n, rim)) { col = hueShift(gasGiant(n, spin, seed, vec3(0.78, 0.55, 0.35), vec3(0.95, 0.85, 0.65)), hue) * (0.12 + 0.9 * sunLight(n)); cover = 1.0; }
      else col += hueShift(vec3(0.9, 0.7, 0.5), hue) * rim * 0.2;
      if (z1 >= 0.0 && ball(p, m1, R * 0.12, mn, mr)) cover = 1.0, col = vec3(0.75, 0.72, 0.7) * (0.15 + 0.85 * sunLight(mn));
      if (z2 >= 0.0 && ball(p, m2, R * 0.08, mn, mr)) cover = 1.0, col = vec3(0.8, 0.6, 0.45) * (0.15 + 0.85 * sunLight(mn));
    } else if (kind == 3) {                // ice world with a shimmering aurora
      if (ball(p, c, R, n, rim)) {
        cover = 1.0;
        col = hueShift(iceWorld(n, spin, seed), hue * 0.3) * (0.15 + 0.9 * sunLight(n));
        col += vec3(0.2, 1.0, 0.6) * smoothstep(0.55, 0.95, n.y) * (0.5 + 0.5 * sin(atan(n.x, n.z) * 8.0 + time * 2.5)) * 0.6;
      } else {
        vec2 q = (p - c) / R;
        col += vec3(0.3, 0.9, 0.7) * rim * 0.35 * smoothstep(0.0, 1.0, q.y) * (0.6 + 0.4 * sin(atan(q.y, q.x) * 10.0 + time * 3.0));
      }
    } else if (kind == 4) {                // ringed planet, the ring sparkles as it turns
      vec2 q = p - c;
      vec2 rq = vec2(q.x * cos(tilt) + q.y * sin(tilt), -q.x * sin(tilt) + q.y * cos(tilt)) / R;
      float rd = length(rq * vec2(1.0, 4.3));
      float ring = (smoothstep(0.12, 0.0, abs(rd - 1.8)) * 0.8 + smoothstep(0.07, 0.0, abs(rd - 1.47)) * 0.5)
                 * (0.7 + 0.3 * vnoise(vec2(atan(rq.y * 4.3, rq.x) * 30.0 + time * 0.8, rd * 24.0)));
      vec3 rc = hueShift(vec3(0.85, 0.78, 0.65), hue * 0.5);
      if (rq.y > 0.0) col = mix(col, rc, ring * 0.55);
      if (ball(p, c, R, n, rim)) { col = hueShift(gasGiant(n, spin, seed, vec3(0.45, 0.55, 0.75), vec3(0.75, 0.85, 0.95)), hue) * (0.12 + 0.9 * sunLight(n)); cover = 1.0; }
      else col += hueShift(vec3(0.6, 0.7, 0.9), hue) * rim * 0.2;
      if (rq.y <= 0.0) col = mix(col, rc, ring * 0.6);
    } else {                               // black hole: black center, a ring of bent light, a hot disk that swirls
      vec2 q = (p - c) / R; float d = length(q); float a = atan(q.y, q.x);
      vec2 dq = vec2(q.x, q.y * 3.2); float dd = length(dq);
      float disk = smoothstep(3.6, 1.4, dd) * smoothstep(0.9, 1.3, dd);
      float swirl = 0.55 + 0.45 * sin(atan(dq.y, dq.x) * 3.0 - time * 2.2 + dd * 2.5) * (0.6 + 0.4 * vnoise(vec2(a * 6.0 - time * 1.5, dd * 3.0)));
      vec3 hot = hueShift(mix(vec3(1.0, 0.35, 0.15), vec3(1.0, 0.85, 0.55), smoothstep(3.6, 1.2, dd)), hue * 0.4);
      if (q.y > 0.0 || d > 1.0) col += hot * disk * swirl * 1.1;
      col = mix(col, vec3(0.0), smoothstep(1.05, 0.9, d)); cover = max(cover, smoothstep(1.05, 0.9, d));
      col += vec3(1.0, 0.8, 0.6) * smoothstep(0.12, 0.0, abs(d - 1.12)) * (0.8 + 0.2 * sin(time * 3.0 + a * 4.0));
      if (q.y <= 0.0 && d > 0.9) col += hot * disk * swirl * 1.1;
    }
  }

  // 4. a comet, when the C++ side sends one
  if (cometOn > 0.5) {
    vec2 dir = normalize(comet.zw); vec2 q = p - comet.xy;
    float along = dot(q, -dir), side = abs(dot(q, vec2(-dir.y, dir.x)));
    float tail = step(0.0, along) * exp(-along * 0.18) * smoothstep(0.25 + along * 0.05, 0.0, side);
    col += vec3(0.6, 0.85, 1.0) * tail * 0.7 + vec3(1.0) * smoothstep(0.18, 0.0, length(q));
  }

  // 5. the dust is added in pass 1, at full size

  fragColor = vec4(col * fade, cover);
}
