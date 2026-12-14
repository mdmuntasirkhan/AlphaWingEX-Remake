#version 450
#extension GL_ARB_separate_shader_objects : enable

layout(location = 0) in vec3 fragNormal;
layout(location = 1) in vec3 fragPos;
layout(location = 2) in vec3 fragLocalPos;
layout(location = 0) out vec4 fragColor;
layout(location = 3) in vec3 fragVertexColor;

uniform vec4  color;
uniform vec3  lightPos;
uniform vec3  viewPos;
uniform float emissive;
uniform float flash;
uniform float fxTime;   // seconds, moves the bands on the shield
uniform float pixelArt; // 1 = the game is in pixel art mode (P key): the shield draws bigger hexagons with thicker lines


// ---- helpers for the shield (hexagon grid) ----
float hash31(vec3 p) { p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
// distance to the nearest hexagon edge (0 on an edge), and which hexagon this is
float hexEdge(vec2 p, out vec2 cell) {
    const vec2 s = vec2(1.0, 1.7320508);
    vec4 hc = floor(vec4(p, p - vec2(0.5, 1.0)) / s.xyxy) + 0.5;
    vec4 h  = vec4(p - hc.xy * s, p - (hc.zw + 0.5) * s);
    vec2 q  = (dot(h.xy, h.xy) < dot(h.zw, h.zw)) ? h.xy : h.zw;
    cell    = p - q;
    q = abs(q);
    return 0.5 - max(dot(q, s * 0.5), q.x);
}

void main() {
    
    // for the red flash when taking damage
    // The player shield (emissive 3): a clear blue metal shell with an energy field in it.
    //   - a faint grid of hexagons, with waves of light running through its lines
    // fragLocalPos is the point on the shield mesh (an egg 3.5 x 2.5 x 3.0). On a round ball the same point
    // is u, and u is also a smooth normal (the mesh itself has few faces, its own normals would show facets).
    if (emissive > 2.5) {
        vec3  u      = normalize(fragLocalPos / vec3(3.5, 2.5, 3.0));
        float facing = max(u.z, 0.0);
        float rim    = 1.0 - facing;

        // the metal shell (the part you liked: clear in the middle, blue toward the edge, two shines)
        vec3  tint   = vec3(0.20, 0.55, 1.00);
        float spec1  = pow(max(dot(u, normalize(vec3(-0.45, 0.65, 0.62))), 0.0), 60.0);
        float spec2  = pow(max(dot(u, normalize(vec3(0.55, -0.55, 0.63))), 0.0), 18.0) * 0.35;
        vec3  col    = tint * (0.75 + 0.9 * rim * rim) + vec3(spec1 + spec2);
        float a      = 0.14 + 0.55 * pow(rim, 2.0) + spec1 * 0.6 + spec2 * 0.4;

        // the hexagon grid, laid on the ball (longitude and latitude), with waves of light running through it
        // In pixel art the picture is 3 times smaller, so the normal hexagons would be only 3 or 4 pixels wide and vanish.
        // There they are 2 times bigger, with lines about one pixel thick and a bit brighter.
        bool  px     = pixelArt > 0.5;
        float hexSize = px ? 1.5 : 3.0;
        vec2  sph    = vec2(atan(u.x, u.z) * 2.2, asin(clamp(u.y, -1.0, 1.0)) * 2.2) * hexSize;
        vec2  cell;
        float e      = hexEdge(sph, cell);
        float line   = px ? 1.0 - step(max(0.045, fwidth(e) * 0.7), e)        // hard line, about one pixel
                          : 1.0 - smoothstep(0.02, 0.07, e);                  // thin soft lines on the hexagon edges
        float wave   = pow(0.5 + 0.5 * sin(length(cell) * (px ? 1.6 : 0.9) - fxTime * 3.0), 6.0);   // rings of light that travel out
        float blink  = step(0.93, hash31(vec3(cell, floor(fxTime * 6.0))));    // now and then one cell lights up
        float base   = px ? 0.35 : 0.18;                                       // how bright a line is between the waves
        float hexGlow = line * (base + (1.0 - base) * wave) + blink * (1.0 - smoothstep(0.0, 0.45, e)) * (px ? 0.5 : 0.35);
        hexGlow     *= 0.35 + 0.65 * facing;                                    // softer toward the edge, where it is squeezed

        col  = col + vec3(0.35, 0.75, 1.0) * hexGlow;
        a    = a + hexGlow * 0.45;
        fragColor = vec4(col, clamp(a, 0.0, 0.95));
        return;
    }

    if (emissive > 1.5) {
        // flat, unlit color. A mesh with colors inside (the Hangar ships' glow parts) keeps them; a mesh without is white, so nothing changes
        fragColor = vec4(color.rgb * fragVertexColor, color.a);
        return;
    }
    
    if (emissive > 0.5) {
        // Fresnel rim: transparent at center, opaque at edge — classic shield bubble.
        // Back faces are culled by the caller so only the outer surface renders.
        vec3  n      = normalize(fragNormal);
        vec3  vDir   = normalize(viewPos - fragPos);
        float rim    = 1.0 - max(dot(n, vDir), 0.0);
        fragColor    = vec4(color.rgb, pow(rim, 1.5) * 0.8);
        return;
    }

    // Normal Phong lighting (your existing code)
    vec3 normal    = normalize(fragNormal);
    vec3 lightDir  = normalize(lightPos - fragPos);
    vec3 viewDir   = normalize(viewPos - fragPos);

    // the uniform color is multiplied by the vertex color from the mesh
    vec3 baseColor = color.rgb * fragVertexColor;
    vec3 ambient   = 0.3 * baseColor;
    float diff     = max(dot(normal, lightDir), 0.0);
    vec3 diffuse   = diff * baseColor;
    vec3 reflectDir = reflect(-lightDir, normal);
    float spec     = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
    vec3 specular  = 0.4 * spec * vec3(1.0);

    vec3 lit = ambient + diffuse + specular;

    // flash goes from 0 (normal) to 1 (full white), the boss will use it when it gets hit
    fragColor = vec4(mix(lit, vec3(1.0), flash), color.a);
}