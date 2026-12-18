/* A Christmas tree made of light.
   Reads a time in seconds on stdin, writes one RGB frame on stdout. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define W 1080
#define H 1200
#define PI 3.14159265f
#define TREE_H 5.6f
#define TREE_R 2.3f
#define MAX 22000

typedef struct { float x, y, z; } v3;
static v3 V(float x, float y, float z) { v3 r = {x, y, z}; return r; }
static float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float ease(float t, float a, float b) {
    t = clamp01((t - a) / (b - a));
    return t * t * (3 - 2 * t);
}
static uint32_t seed = 2026;
static float rnd(void) {
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (seed & 0xffffff) / 16777216.0f;
}

/* ---------- every light in the scene ---------- */
enum { RIBBON, BULB, NEEDLE, STAR, GROUND, SNOW };
typedef struct {
    v3 pos, col;
    float size, born, phase, speed;
    int kind;
} Light;
static Light L[MAX];
static int n;

static void add(v3 p, v3 c, float size, float born, int kind) {
    Light *l = &L[n++];
    l->pos = p; l->col = c; l->size = size; l->born = born;
    l->kind = kind; l->phase = rnd() * 2 * PI; l->speed = 1.5f + rnd() * 3;
}

static void build(void) {
    /* two ribbons of light winding up the tree */
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 1600; i++) {
            float s = i / 1599.0f, a = s * 2 * PI * 7.5f + k * PI;
            float r = TREE_R * (1 - s) + 0.04f;
            v3 c = k ? V(1.0f, 0.22f, 0.28f) : V(1.0f, 0.72f, 0.28f);
            add(V(r * cosf(a), s * TREE_H, r * sinf(a)), c, 0.9f,
                0.6f + 4.2f * s, RIBBON);
        }
    /* bulbs on the branches */
    v3 pal[5] = {V(1, .85f, .6f), V(1, .6f, .15f), V(1, .15f, .15f),
                 V(.3f, 1, .4f), V(.4f, .6f, 1)};
    for (int i = 0; i < 4200; i++) {
        float s = 1 - sqrtf(rnd()), a = rnd() * 2 * PI;
        float r = TREE_R * (1 - s) * (0.8f + 0.2f * rnd());
        float pick = rnd();
        v3 c = pal[pick < .45f ? 0 : pick < .65f ? 1 : pick < .82f ? 2
                   : pick < .92f ? 3 : 4];
        add(V(r * cosf(a), s * TREE_H, r * sinf(a)), c,
            0.7f + 1.5f * rnd() * rnd(), 0.6f + 4.2f * s + 0.3f * rnd(),
            BULB);
    }
    /* a green haze inside, so it reads as a tree */
    for (int i = 0; i < 3500; i++) {
        float s = 1 - sqrtf(rnd()), a = rnd() * 2 * PI;
        float r = TREE_R * (1 - s) * sqrtf(rnd());
        add(V(r * cosf(a), s * TREE_H, r * sinf(a)),
            V(0.03f, 0.20f, 0.07f), 1.3f, 0.6f + 4.2f * s, NEEDLE);
    }
    /* the star: points of a 5-pointed outline, in screen space */
    for (int i = 0; i < 700; i++) {
        float u = rnd() * 10, f = u - floorf(u);
        int k = (int)u;
        float r0 = k % 2 ? 0.16f : 0.42f, r1 = k % 2 ? 0.42f : 0.16f;
        float a0 = k * PI / 5 - PI / 2, a1 = (k + 1) * PI / 5 - PI / 2;
        float x = (1 - f) * r0 * cosf(a0) + f * r1 * cosf(a1);
        float y = (1 - f) * r0 * sinf(a0) + f * r1 * sinf(a1);
        float fill = i < 400 ? 1 : sqrtf(rnd());
        add(V(x * fill, -y * fill, 0), V(1, .82f, .45f), 0.9f, 5.0f, STAR);
    }
    /* snow on the ground */
    for (int i = 0; i < 3000; i++) {
        float r = 7 * sqrtf(rnd()), a = rnd() * 2 * PI;
        add(V(r * cosf(a), 0, r * sinf(a)), V(.55f, .65f, .9f), 1.0f, 0,
            GROUND);
    }
    /* falling snow */
    for (int i = 0; i < 1500; i++)
        add(V(rnd() * 20 - 10, rnd() * 13, rnd() * 20 - 10),
            V(.85f, .9f, 1), 0.8f + rnd() * 0.8f, 0, SNOW);
}

/* ---------- where a light is at time t ---------- */
static v3 place(Light *l, float t, float *glow) {
    v3 p = l->pos;
    float twinkle = 0.55f + 0.45f * sinf(l->phase + t * l->speed);
    if (l->kind == SNOW) {
        p.y = fmodf(p.y - t * (0.35f + 0.1f * l->speed), 13.0f);
        if (p.y < 0) p.y += 13;
        p.x += 0.3f * sinf(t * 0.7f + l->phase);
        *glow = 0.35f * twinkle + 0.15f;
        return p;
    }
    if (l->kind == GROUND) {
        *glow = (0.08f + 0.22f * ease(t, 0.5f, 6)) * twinkle;
        return p;
    }
    if (l->kind == STAR) {
        *glow = t < l->born ? 0 : 1.6f;
        return p;
    }
    float since = t - l->born;
    if (since <= 0) { *glow = 0; return p; }
    if (l->kind == RIBBON) {                 /* a fuse climbing up */
        *glow = 0.9f + 5.0f * expf(-since * 7) + 0.25f * twinkle;
    } else {                                  /* fly in on a spiral */
        float e = clamp01(since / 0.9f);
        e = 1 - (1 - e) * (1 - e) * (1 - e);
        float a = (1 - e) * 2.5f * PI, grow = 1 + (1 - e) * 1.8f;
        float c = cosf(a), s = sinf(a);
        p = V((p.x * c - p.z * s) * grow, p.y * e,
              (p.x * s + p.z * c) * grow);
        float pop = 2.5f * expf(-powf((since - 0.9f) / 0.15f, 2));
        *glow = l->kind == NEEDLE ? e : e * (0.4f + twinkle) + pop;
    }
    float spin = t * 0.22f, c = cosf(spin), s = sinf(spin);
    return V(p.x * c - p.z * s, p.y, p.x * s + p.z * c);
}

/* ---------- drawing a soft dot of light ---------- */
static float img[H][W][3];

static void dot(float sx, float sy, float r, v3 c, float energy) {
    if (r < 0.6f) r = 0.6f;
    float peak = energy / (r * r);
    int x0 = (int)(sx - r - 2), x1 = (int)(sx + r + 2);
    int y0 = (int)(sy - r - 2), y1 = (int)(sy + r + 2);
    if (x1 < 0 || y1 < 0 || x0 >= W || y0 >= H) return;
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < H; y++)
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < W; x++) {
            float dx = x + 0.5f - sx, dy = y + 0.5f - sy;
            float d = sqrtf(dx * dx + dy * dy), w;
            if (r < 2) w = expf(-d * d / (r * r * 0.7f));
            else w = clamp01(r - d + 0.5f) * (0.8f + 0.2f * d / r);
            w *= peak;
            img[y][x][0] += c.x * w;
            img[y][x][1] += c.y * w;
            img[y][x][2] += c.z * w;
        }
}

/* ---------- camera ---------- */
static void render(float t, uint8_t *out) {
    float rise = ease(t, 0.3f, 6.5f), back = ease(t, 11.0f, 16.0f);
    float dist = 8.0f + 4.5f * rise + 2.5f * back;
    v3 eye = V(0, 0.9f + 2.9f * rise - 0.4f * back, dist);
    float look = 2.0f + 1.0f * rise - 0.8f * back;
    float tilt = atan2f(eye.y - look, dist), ct = cosf(tilt), st = sinf(tilt);
    float f = 1500, focus = dist;

    for (int y = 0; y < H; y++) {                    /* night sky */
        float k = (float)y / H;
        for (int x = 0; x < W; x++) {
            img[y][x][0] = 0.002f + 0.004f * k;
            img[y][x][1] = 0.003f + 0.006f * k;
            img[y][x][2] = 0.009f + 0.014f * k;
        }
    }
    for (int i = 0; i < n; i++) {
        Light *l = &L[i];
        float g;
        v3 p = place(l, t, &g);
        if (g <= 0.001f) continue;
        float rx = p.x, ry = p.y - eye.y, rz = eye.z - p.z;
        float yc = ry * ct + rz * st, z = rz * ct - ry * st;
        if (l->kind == STAR) {                       /* faces the camera */
            float s = ease(t, 5.0f, 5.5f) * (1 + 0.25f * expf(-(t - 5.5f) * 4));
            rx = p.x * s;
            float sy0 = TREE_H + 0.32f - eye.y, sz0 = eye.z;
            yc = sy0 * ct + sz0 * st + p.y * s;
            z = sz0 * ct - sy0 * st;
        }
        if (z < 0.5f) continue;
        float sx = W / 2 + rx * f / z, sy = H * 0.5f - yc * f / z;
        float r0 = l->size * f * 0.013f / z;
        float coc = fminf(14 * fabsf(z - focus) / z, 34);
        float r = sqrtf(r0 * r0 + coc * coc);
        dot(sx, sy, r, l->col, g * r0 * r0 * 0.55f);
    }
    if (t > 5.0f) {                                  /* star flare */
        float sy0 = TREE_H + 0.32f - eye.y, sz0 = eye.z;
        float z = sz0 * ct - sy0 * st, yc = sy0 * ct + sz0 * st;
        float sx = W / 2, sy = H * 0.5f - yc * f / z;
        float burst = 6 * expf(-(t - 5.0f) * 2.5f);
        float pulse = 0.8f + 0.2f * sinf(t * 3);
        dot(sx, sy, 60, V(1, .7f, .35f), (0.4f + burst) * 160 * pulse);
        for (int k = 0; k < 4; k++) {                /* rays */
            float a = k * PI / 4 + t * 0.15f;
            for (int j = 1; j < 90; j++) {
                float d = j * 3.0f, fade = expf(-j * 0.05f);
                float e = (k % 2 ? 0.5f : 1.0f) * fade * (0.6f + burst);
                dot(sx + d * cosf(a), sy + d * sinf(a), 1.2f,
                    V(1, .85f, .6f), e);
                dot(sx - d * cosf(a), sy - d * sinf(a), 1.2f,
                    V(1, .85f, .6f), e);
            }
        }
    }
    for (int y = 0; y < H; y++)                      /* tone map */
        for (int x = 0; x < W; x++)
            for (int k = 0; k < 3; k++) {
                float v = 1 - expf(-img[y][x][k] * 1.2f);
                out[3 * (y * W + x) + k] =
                    (uint8_t)(255 * powf(clamp01(v), 1 / 2.2f));
            }
}

int main(void) {
    static uint8_t frame[W * H * 3];
    float t;
    build();
    while (scanf("%f", &t) == 1) {
        render(t, frame);
        fwrite(frame, 1, sizeof frame, stdout);
        fflush(stdout);
    }
    return 0;
}
