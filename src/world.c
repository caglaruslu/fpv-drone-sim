// world.c - the map engine. See world.h. The maps themselves are in map_*.c.
#include "world.h"
#include <stdlib.h>
#include <string.h>

#define DEG 0.01745329252f
#define F_GATE 4

// ----------------------------------------------------------------------------- random numbers, noise, colour
static unsigned rs = 2463534242u;
float wrnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs & 0xFFFFFF) / 16777216.0f; }
float wrr(float a, float b) { return a + (b - a) * wrnd(); }
void wseed(unsigned seed) { rs = seed ? seed : 2463534242u; }
static float hash2(int x, int y) {
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
}
float vnoise(float x, float y) {
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = hash2(xi, yi), b = hash2(xi + 1, yi), c = hash2(xi, yi + 1), d = hash2(xi + 1, yi + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
float fbm(float x, float y, int oct) {
    float s = 0, a = 0.5f, t = 0;
    for (int i = 0; i < oct; i++) { s += a * vnoise(x, y); t += a; a *= 0.5f; x = x * 2.03f + 17.1f; y = y * 2.03f + 5.3f; }
    return s / t;
}
unsigned shade(unsigned rgb, float s) {
    int r = (int)(((rgb >> 16) & 255) * s), g = (int)(((rgb >> 8) & 255) * s), b = (int)((rgb & 255) * s);
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return (unsigned)(r << 16 | g << 8 | b);
}
static float lightf(const Env *e, V3 n) {
    float d = n.x * e->sun[0] + n.y * e->sun[1] + n.z * e->sun[2];
    return e->ambient + e->diffuse * (d > 0 ? d : 0) + (d < 0 ? 0.06f * d : 0);
}

// ----------------------------------------------------------------------------- meshes
void mesh_reset(Mesh *m) { m->n = 0; m->ni = 0; }
void mesh_free(Mesh *m) { free(m->v); free(m->idx); memset(m, 0, sizeof *m); }
static Vtx *mesh_addv(Mesh *m, int count) {
    if (m->n + count > m->cap) {
        m->cap = (m->n + count) * 2 + 64;
        m->v = realloc(m->v, sizeof(Vtx) * m->cap);
    }
    Vtx *p = m->v + m->n;
    m->n += count;
    return p;
}
static unsigned *mesh_addi(Mesh *m, int count) {
    if (m->ni + count > m->icap) {
        m->icap = (m->ni + count) * 2 + 96;
        m->idx = realloc(m->idx, sizeof(unsigned) * m->icap);
    }
    unsigned *p = m->idx + m->ni;
    m->ni += count;
    return p;
}
static void vset(Vtx *v, V3 p, unsigned rgb, int a, float u, float w, int tex) {
    v->x = p.x; v->y = p.y; v->z = p.z;
    v->r = rgb >> 16 & 255; v->g = rgb >> 8 & 255; v->b = rgb & 255; v->a = (unsigned char)a;
    v->u = u; v->v = w;
    v->t = (unsigned char)tex; v->pad[0] = v->pad[1] = v->pad[2] = 0;
}
static void quad_idx(Mesh *m, unsigned base) {
    unsigned *ix = mesh_addi(m, 6);
    ix[0] = base; ix[1] = base + 1; ix[2] = base + 2; ix[3] = base; ix[4] = base + 2; ix[5] = base + 3;
}
void mesh_tri(Mesh *m, V3 a, V3 b, V3 c, unsigned rgb, int alpha) {
    unsigned base = (unsigned)m->n;
    Vtx *v = mesh_addv(m, 3);
    vset(v, a, rgb, alpha, 0, 0, TEX_WHITE); vset(v + 1, b, rgb, alpha, 0, 0, TEX_WHITE); vset(v + 2, c, rgb, alpha, 0, 0, TEX_WHITE);
    unsigned *i = mesh_addi(m, 3);
    i[0] = base; i[1] = base + 1; i[2] = base + 2;
}
// A convex face (3 or 4 corners). It is turned to face away from `inside`, and lit by its normal.
// k = per-corner brightness factor (used for the darkening towards the base of walls).
typedef struct { V3 p; float u, v, k; } FV;
static float face_light = -1;                        // >= 0: use this light instead of the face's own
static void face(Mesh *m, const Env *e, const FV *f, int n, V3 inside, unsigned rgb, int alpha, int tex) {
    V3 nr = v3cross(v3sub(f[1].p, f[0].p), v3sub(f[2].p, f[0].p));
    float nl = v3len(nr);
    if (nl < 1e-9f) return;
    nr = v3mul(nr, 1.0f / nl);
    int flip = v3dot(nr, v3sub(f[0].p, inside)) < 0;
    if (flip) nr = v3mul(nr, -1);
    float l = face_light >= 0 ? face_light : e ? lightf(e, nr) : 1.0f;
    unsigned base = (unsigned)m->n;
    Vtx *v = mesh_addv(m, n);
    for (int i = 0; i < n; i++) {
        const FV *s = &f[flip ? n - 1 - i : i];
        vset(v + i, s->p, shade(rgb, l * s->k), alpha, s->u, s->v, tex);
    }
    unsigned *ix = mesh_addi(m, (n - 2) * 3);
    for (int i = 0; i < n - 2; i++) { ix[i * 3] = base; ix[i * 3 + 1] = base + i + 1; ix[i * 3 + 2] = base + i + 2; }
}

// A box rotated about Y. us/vs = metres per texture repeat (across / up); u starts at the left edge of each
// side, v at the bottom of the box. ao = how much the sides darken towards the base. bottom = draw the underside.
void mesh_box(Mesh *m, float cx, float cy, float cz, float hx, float hy, float hz, float yawdeg,
              unsigned rgb, int tex, float us, float vs, const Env *env, float ao, int bottom) {
    float yaw = yawdeg * DEG, cs = cosf(yaw), sn = sinf(yaw);
#define PT(lx, ly, lz) v3(cx + (lx) * cs + (lz) * sn, cy + (ly), cz - (lx) * sn + (lz) * cs)
    V3 in = v3(cx, cy, cz);
    float v1 = 2 * hy / vs, ux = 2 * hx / us, uz = 2 * hz / us, kb = 1.0f - ao;
    FV f[4];
#define SIDE(ax, az, bx, bz, uu) \
    f[0] = (FV){PT(ax, -hy, az), 0, 0, kb}; f[1] = (FV){PT(bx, -hy, bz), uu, 0, kb}; \
    f[2] = (FV){PT(bx, hy, bz), uu, v1, 1}; f[3] = (FV){PT(ax, hy, az), 0, v1, 1}; face(m, env, f, 4, in, rgb, 255, tex);
    SIDE(hx, hz, hx, -hz, uz)
    SIDE(-hx, -hz, -hx, hz, uz)
    SIDE(-hx, hz, hx, hz, ux)
    SIDE(hx, -hz, -hx, -hz, ux)
#undef SIDE
    f[0] = (FV){PT(-hx, hy, hz), 0, 0, 1}; f[1] = (FV){PT(hx, hy, hz), ux, 0, 1};
    f[2] = (FV){PT(hx, hy, -hz), ux, uz, 1}; f[3] = (FV){PT(-hx, hy, -hz), 0, uz, 1};
    face(m, env, f, 4, in, rgb, 255, tex);
    if (bottom) {
        f[0] = (FV){PT(-hx, -hy, -hz), 0, 0, 0.8f}; f[1] = (FV){PT(hx, -hy, -hz), ux, 0, 0.8f};
        f[2] = (FV){PT(hx, -hy, hz), ux, uz, 0.8f}; f[3] = (FV){PT(-hx, -hy, hz), 0, uz, 0.8f};
        face(m, env, f, 4, in, rgb, 255, tex);
    }
#undef PT
}

// ----------------------------------------------------------------------------- terrain
// The height grid is drawn as two triangles per cell, split along the diagonal from (i, j+1) to (i+1, j).
// Far away the same is done with every LOD1_STRIDE-th height. tri_h evaluates exactly those triangles.
static float tri_h(const World *w, float x, float z, int st, V3 *n) {
    float cs = w->cell * st, gx = (x + w->half) / cs, gz = (z + w->half) / cs;
    int N = HF_N / st;
    if (!w->hf || gx < 0 || gz < 0 || gx >= N || gz >= N) { if (n) *n = v3(0, 1, 0); return w->edge_h; }
    int i = (int)gx, j = (int)gz;
    float fx = gx - i, fz = gz - j;
    const float *h = w->hf + j * st * (HF_N + 1) + i * st;
    float h00 = h[0], h10 = h[st], h01 = h[st * (HF_N + 1)], h11 = h[st * (HF_N + 1) + st], dx, dz, y;
    if (fx + fz <= 1.0f) { dx = h10 - h00; dz = h01 - h00; y = h00 + dx * fx + dz * fz; }
    else { dx = h11 - h01; dz = h11 - h10; y = h11 - dx * (1 - fx) - dz * (1 - fz); }
    if (n) *n = v3norm(v3(-dx / cs, 1, -dz / cs));
    return y;
}
float terrain_h(const World *w, float x, float z, V3 *n) { return tri_h(w, x, z, 1, n); }
int world_wet(const World *w, float x, float z) { return w->map->water_alpha > 0 && tri_h(w, x, z, 1, 0) < w->map->water_y; }
float world_ground(void *world, float x, float z, V3 *n) {     // what the drone lands on: the terrain or the water
    const World *w = (const World *)world;
    float h = tri_h(w, x, z, 1, n);
    if (w->map->water_alpha > 0 && h < w->map->water_y) { h = w->map->water_y; if (n) *n = v3(0, 1, 0); }
    return h;
}
float gy(const World *w, float x, float z) { return tri_h(w, x, z, 1, 0); }
float world_floor(const World *w, float x, float y, float z) {
    float best = gy(w, x, z);
    for (int i = 0; i < w->nbox; i++) {
        const Box *B = &w->box[i];
        float dx = x - B->cx, dz = z - B->cz, top = B->cy + B->hy;
        if (top > y || top <= best || B->ps != 0.0f) continue;
        if (fabsf(dx * B->cs - dz * B->sn) <= B->hx && fabsf(dx * B->sn + dz * B->cs) <= B->hz) best = top;
    }
    return best;
}

static void default_ground(float x, float z, float h, float ny, float *c) {
    (void)h; (void)ny;
    float a = vnoise(x * 0.0052f, z * 0.0052f), b = vnoise(x * 0.018f + 31, z * 0.018f + 17);
    float gr = (0.50f + 0.30f * a + 0.14f * b) * 1.25f, dry = 0.25f + 0.5f * vnoise(x * 0.0032f + 90, z * 0.0032f);
    c[0] = (0.30f + 0.36f * dry) * gr; c[1] = 0.62f * gr; c[2] = 0.24f * gr;
}
static float pad_h(const World *w, float x, float z, float h) {      // levelled building plots
    const MapDef *M = w->map;
    for (int k = 0; k < M->npads; k++) {
        const Pad *p = &M->pads[k];
        float cs = cosf(p->yaw * DEG), sn = sinf(p->yaw * DEG), dx = x - p->x, dz = z - p->z;
        float lx = fmaxf(fabsf(dx * cs - dz * sn) - p->hx, 0), lz = fmaxf(fabsf(dx * sn + dz * cs) - p->hz, 0);
        // the grid is coarse: keep everything within a cell and a half of the plot level too
        float d = fmaxf(sqrtf(lx * lx + lz * lz) - w->cell * 1.5f, 0), m = p->margin > 1 ? p->margin : 1;
        if (d >= m) continue;
        float t = 1 - d / m;
        t = t * t * (3 - 2 * t);
        h += ((M->height ? M->height(p->x, p->z) : 0) - h) * t;
    }
    return h;
}
static void default_ground(float x, float z, float h, float ny, float *c);
static void terrain_fill(World *w) {
    const MapDef *M = w->map;
    const int N = HF_N + 1;
    w->cell = M->cell > 0 ? M->cell : 8.0f;
    w->half = w->cell * HF_N * 0.5f;
    w->hf = malloc(sizeof(float) * N * N);
    float sum = 0;
    for (int i = 0; i < N; i++) {
        float t = i * w->cell - w->half;
        if (M->height) sum += M->height(t, -w->half) + M->height(t, w->half) + M->height(-w->half, t) + M->height(w->half, t);
    }
    w->edge_h = sum / (4.0f * N);
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            float x = i * w->cell - w->half, z = j * w->cell - w->half;
            float h = pad_h(w, x, z, M->height ? M->height(x, z) : 0.0f);
            float d = fminf(w->half - fabsf(x), w->half - fabsf(z)) / 150.0f;      // blend to a flat rim
            float t = d >= 1 ? 1 : d <= 0 ? 0 : d * d * (3 - 2 * d);
            w->hf[j * N + i] = w->edge_h + (h - w->edge_h) * t;
        }
    if (M->ground_rgb) M->ground_rgb(w->half, 0, w->edge_h, 1, w->ring_rgb); else default_ground(w->half, 0, w->edge_h, 1, w->ring_rgb);
}
static int chunk_at(const World *w, float x, float z) {
    float cs = w->cell * CHUNK_CELLS;
    int ci = (int)floorf((x + w->half) / cs), cj = (int)floorf((z + w->half) / cs);
    ci = ci < 0 ? 0 : ci >= CHUNKS ? CHUNKS - 1 : ci;
    cj = cj < 0 ? 0 : cj >= CHUNKS ? CHUNKS - 1 : cj;
    return cj * CHUNKS + ci;
}
static Mesh *bucket(World *w, float x, float z, int slot) { return &w->bucket[chunk_at(w, x, z) * SLOTS + slot]; }
static unsigned ground_colour(const World *w, float x, float z) {
    const int N = HF_N + 1;
    float c[3], gx = (x + w->half) / w->cell, gz = (z + w->half) / w->cell;
    int i = (int)(gx + 0.5f), j = (int)(gz + 0.5f);
    i = i < 1 ? 1 : i > HF_N - 1 ? HF_N - 1 : i; j = j < 1 ? 1 : j > HF_N - 1 ? HF_N - 1 : j;
    float dx = (w->hf[j * N + i + 1] - w->hf[j * N + i - 1]) / (2 * w->cell), dz = (w->hf[(j + 1) * N + i] - w->hf[(j - 1) * N + i]) / (2 * w->cell);
    V3 n = v3norm(v3(-dx, 1, -dz));
    float h = gy(w, x, z);
    if (w->map->ground_rgb) w->map->ground_rgb(x, z, h, n.y, c); else default_ground(x, z, h, n.y, c);
    {                                                                   // towards the rim: the colour of the land outside
        float d = fminf(w->half - fabsf(x), w->half - fabsf(z)) / 150.0f, t = d >= 1 ? 1 : d <= 0 ? 0 : d * d * (3 - 2 * d);
        for (int k = 0; k < 3; k++) c[k] = w->ring_rgb[k] + (c[k] - w->ring_rgb[k]) * t;
    }
    float l = lightf(&w->env, n) / lightf(&w->env, v3(0, 1, 0));       // flat ground keeps the colour the map asked for
    int r = (int)(255 * c[0] * l), g = (int)(255 * c[1] * l), b = (int)(255 * c[2] * l);
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return (unsigned)(r << 16 | g << 8 | b);
}
// One chunk's ground at a given stride, plus a skirt hanging from its border (hides the cracks where a
// full-detail chunk meets a far one).
static void chunk_grid(World *w, Mesh *m, int ci, int cj, int st, float skirt) {
    const int N = HF_N + 1, C = CHUNK_CELLS / st, R = C + 1;
    const float UV = 1.0f / TEX_METRES[TEX_GROUND][0];
    unsigned base = (unsigned)m->n;
    Vtx *v = mesh_addv(m, R * R);
    for (int j = 0; j <= C; j++)
        for (int i = 0; i <= C; i++) {
            int gi = ci * CHUNK_CELLS + i * st, gj = cj * CHUNK_CELLS + j * st;
            float x = gi * w->cell - w->half, z = gj * w->cell - w->half;
            vset(v + j * R + i, v3(x, w->hf[gj * N + gi], z), ground_colour(w, x, z), 255, x * UV, z * UV, TEX_GROUND);
        }
    unsigned *ix = mesh_addi(m, C * C * 6);
    for (int j = 0; j < C; j++)
        for (int i = 0; i < C; i++) {
            unsigned a = base + j * R + i, b = a + 1, c = a + R, d = c + 1;
            *ix++ = a; *ix++ = c; *ix++ = b; *ix++ = b; *ix++ = c; *ix++ = d;
        }
    if (skirt <= 0) return;
    for (int e = 0; e < 4; e++)                         // 0: north (j = 0), 1: south, 2: west (i = 0), 3: east
        for (int k = 0; k < C; k++) {
            int i0 = e == 2 ? 0 : e == 3 ? C : k, j0 = e == 0 ? 0 : e == 1 ? C : k;
            int i1 = e < 2 ? i0 + 1 : i0, j1 = e < 2 ? j0 : j0 + 1;
            Vtx a = m->v[base + j0 * R + i0], b = m->v[base + j1 * R + i1], a2 = a, b2 = b;
            a2.y -= skirt; b2.y -= skirt;
            unsigned q = (unsigned)m->n;
            Vtx *s = mesh_addv(m, 4);
            // outward-facing: north and east edges run one way, south and west the other
            if (e == 0 || e == 3) { s[0] = a; s[1] = b; s[2] = b2; s[3] = a2; }
            else { s[0] = b; s[1] = a; s[2] = a2; s[3] = b2; }
            quad_idx(m, q);
        }
}
static void terrain_mesh(World *w) {
    const int N = HF_N + 1;
    for (int cj = 0; cj < CHUNKS; cj++)
        for (int ci = 0; ci < CHUNKS; ci++) {
            int c = cj * CHUNKS + ci;
            float err = 0;                              // how wrong is the far version?
            for (int j = 0; j <= CHUNK_CELLS; j++)
                for (int i = 0; i <= CHUNK_CELLS; i++) {
                    int gi = ci * CHUNK_CELLS + i, gj = cj * CHUNK_CELLS + j;
                    float x = gi * w->cell - w->half, z = gj * w->cell - w->half;
                    // sample just inside the chunk so the edge rows use this chunk's own triangles
                    float xx = x + (i == CHUNK_CELLS ? -0.01f : 0.01f), zz = z + (j == CHUNK_CELLS ? -0.01f : 0.01f);
                    float d = fabsf(w->hf[gj * N + gi] - tri_h(w, xx, zz, LOD1_STRIDE, 0));
                    if (d > err) err = d;
                }
            if (err < 0.03f) err = 0;
            w->chunk[c].err1 = err;
            float skirt = err > 0 ? 1.0f + err * 1.5f : 0;
            chunk_grid(w, &w->bucket[c * SLOTS + S_TERRAIN], ci, cj, 1, skirt);
            chunk_grid(w, &w->bucket[c * SLOTS + S_TERRAIN1], ci, cj, LOD1_STRIDE, skirt);
        }
}

// ----------------------------------------------------------------------------- group origin
void world_at_y(World *w, float x, float y, float z, float yawdeg) {
    w->org.x = x; w->org.y = y; w->org.z = z; w->org.yaw = yawdeg;
    w->org.cs = cosf(yawdeg * DEG); w->org.sn = sinf(yawdeg * DEG);
}
void world_at(World *w, float x, float z, float yawdeg) { world_at_y(w, x, gy(w, x, z), z, yawdeg); }
void world_at_reset(World *w) { world_at_y(w, 0, 0, 0, 0); }
static V3 op(const World *w, float x, float y, float z) {
    return v3(w->org.x + x * w->org.cs + z * w->org.sn, w->org.y + y, w->org.z - x * w->org.sn + z * w->org.cs);
}

// ----------------------------------------------------------------------------- decals (clipped to the terrain)
static int clip_half(float (*p)[2], int n, float a, float b, float c, float (*o)[2]) {   // keep a*x + b*z + c >= 0
    int k = 0;
    for (int i = 0; i < n; i++) {
        const float *s = p[i], *e = p[(i + 1) % n];
        float ds = a * s[0] + b * s[1] + c, de = a * e[0] + b * e[1] + c;
        if (ds >= 0) { o[k][0] = s[0]; o[k][1] = s[1]; k++; }
        if ((ds >= 0) != (de >= 0)) { float t = ds / (ds - de); o[k][0] = s[0] + (e[0] - s[0]) * t; o[k][1] = s[1] + (e[1] - s[1]) * t; k++; }
    }
    return k;
}
// Cut a convex polygon into the terrain triangles (at stride st) it covers, so each piece lies exactly in one.
static void clip_decal(World *w, const float (*p)[2], int n, unsigned rgb, int alpha, int st, int slot) {
    float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f, cs = w->cell * st, inv = 1.0f / cs;
    int NC = HF_N / st;
    for (int i = 0; i < n; i++) { x0 = fminf(x0, p[i][0]); x1 = fmaxf(x1, p[i][0]); z0 = fminf(z0, p[i][1]); z1 = fmaxf(z1, p[i][1]); }
    int i0 = (int)floorf((x0 + w->half) * inv), i1 = (int)floorf((x1 + w->half) * inv);
    int j0 = (int)floorf((z0 + w->half) * inv), j1 = (int)floorf((z1 + w->half) * inv);
    i0 = i0 < 0 ? 0 : i0; j0 = j0 < 0 ? 0 : j0; i1 = i1 > NC - 1 ? NC - 1 : i1; j1 = j1 > NC - 1 ? NC - 1 : j1;
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++) {
            float ox = i * cs - w->half, oz = j * cs - w->half;
            float loc[16][2];
            for (int k = 0; k < n; k++) { loc[k][0] = (p[k][0] - ox) * inv; loc[k][1] = (p[k][1] - oz) * inv; }
            const float *h = w->hf + j * st * (HF_N + 1) + i * st;
            float h00 = h[0], h10 = h[st], h01 = h[st * (HF_N + 1)], h11 = h[st * (HF_N + 1) + st];
            for (int t = 0; t < 2; t++) {
                float a[24][2], b[24][2];
                int k;
                if (t == 0) { k = clip_half(loc, n, 1, 0, 0, a); k = clip_half(a, k, 0, 1, 0, b); k = clip_half(b, k, -1, -1, 1, a); }
                else { k = clip_half(loc, n, -1, 0, 1, a); k = clip_half(a, k, 0, -1, 1, b); k = clip_half(b, k, 1, 1, -1, a); }
                if (k < 3) continue;
                Mesh *m = bucket(w, ox + cs * 0.5f, oz + cs * 0.5f, slot);
                unsigned base = (unsigned)m->n;
                Vtx *v = mesh_addv(m, k);
                for (int q = 0; q < k; q++) {
                    float fx = a[q][0], fz = a[q][1];
                    float y = t == 0 ? h00 + (h10 - h00) * fx + (h01 - h00) * fz : h11 - (h11 - h01) * (1 - fx) - (h11 - h10) * (1 - fz);
                    vset(v + q, v3(ox + fx * cs, y, oz + fz * cs), rgb, alpha, 0, 0, TEX_WHITE);
                }
                unsigned *ix = mesh_addi(m, (k - 2) * 3);
                for (int q = 0; q < k - 2; q++) { ix[q * 3] = base; ix[q * 3 + 1] = base + q + 1; ix[q * 3 + 2] = base + q + 2; }
            }
        }
}
static void decal_put(World *w, const float (*p)[2], int n, unsigned rgb, int alpha, int far, int shadow) {
    if (n < 3 || n > 16) return;
    int b = shadow ? S_SHADOW_FAR : S_DECAL_FAR;            // the FAR, FAR1 and NEAR slots follow each other
    if (far) { clip_decal(w, p, n, rgb, alpha, 1, b); clip_decal(w, p, n, rgb, alpha, LOD1_STRIDE, b + 1); }
    else clip_decal(w, p, n, rgb, alpha, 1, b + 2);
}
void decal_poly(World *w, const float (*p)[2], int n, unsigned rgb, int alpha, int far) { decal_put(w, p, n, rgb, alpha, far, 0); }
void decal_rect(World *w, float cx, float cz, float hx, float hz, float yawdeg, unsigned rgb, int alpha, int far) {
    float yaw = yawdeg * DEG, cs = cosf(yaw), sn = sinf(yaw);
    float p[4][2] = { {cx - hx * cs + hz * sn, cz + hx * sn + hz * cs}, {cx + hx * cs + hz * sn, cz - hx * sn + hz * cs},
                      {cx + hx * cs - hz * sn, cz - hx * sn - hz * cs}, {cx - hx * cs - hz * sn, cz + hx * sn - hz * cs} };
    // long decals are cut into pieces so no polygon spans too many cells
    float len = hx > hz ? hx : hz;
    int parts = (int)(len / 40.0f) + 1;
    if (parts == 1) { decal_poly(w, p, 4, rgb, alpha, far); return; }
    for (int k = 0; k < parts; k++) {
        float t0 = (float)k / parts, t1 = (float)(k + 1) / parts, q[4][2];
        for (int c = 0; c < 2; c++) {
            if (hx > hz) {
                q[0][c] = p[0][c] + (p[1][c] - p[0][c]) * t0; q[1][c] = p[0][c] + (p[1][c] - p[0][c]) * t1;
                q[2][c] = p[3][c] + (p[2][c] - p[3][c]) * t1; q[3][c] = p[3][c] + (p[2][c] - p[3][c]) * t0;
            } else {
                q[0][c] = p[0][c] + (p[3][c] - p[0][c]) * t0; q[1][c] = p[1][c] + (p[2][c] - p[1][c]) * t0;
                q[2][c] = p[1][c] + (p[2][c] - p[1][c]) * t1; q[3][c] = p[0][c] + (p[3][c] - p[0][c]) * t1;
            }
        }
        decal_poly(w, q, 4, rgb, alpha, far);
    }
}
void decal_road(World *w, const float (*pts)[2], int n, float width, unsigned rgb, int far) {
    for (int i = 0; i + 1 < n; i++) {
        float dx = pts[i + 1][0] - pts[i][0], dz = pts[i + 1][1] - pts[i][1], l = sqrtf(dx * dx + dz * dz);
        if (l < 0.01f) continue;
        float yaw = atan2f(-dz, dx) / DEG;              // local x along the segment
        decal_rect(w, (pts[i][0] + pts[i + 1][0]) * 0.5f, (pts[i][1] + pts[i + 1][1]) * 0.5f, l * 0.5f, width * 0.5f, yaw, rgb, 255, far);
        if (i + 2 < n) decal_disc(w, pts[i + 1][0], pts[i + 1][1], width * 0.5f, width * 0.5f, rgb, 255, far);   // round the corner
    }
}
static void disc_put(World *w, float x, float z, float rx, float rz, unsigned rgb, int alpha, int far, int shadow) {
    float p[10][2];
    for (int i = 0; i < 10; i++) { p[i][0] = x + cosf(0.62832f * i) * rx; p[i][1] = z + sinf(0.62832f * i) * rz; }
    decal_put(w, p, 10, rgb, alpha, far, shadow);
}
void decal_disc(World *w, float x, float z, float rx, float rz, unsigned rgb, int alpha, int far) { disc_put(w, x, z, rx, rz, rgb, alpha, far, 0); }
static int hull(float (*p)[2], int n, float (*out)[2]) {     // monotone chain convex hull
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && (p[j][0] < p[j - 1][0] || (p[j][0] == p[j - 1][0] && p[j][1] < p[j - 1][1])); j--) {
            float tx = p[j][0], ty = p[j][1]; p[j][0] = p[j - 1][0]; p[j][1] = p[j - 1][1]; p[j - 1][0] = tx; p[j - 1][1] = ty;
        }
    int k = 0;
#define CR(o, a, b) ((a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]))
    for (int i = 0; i < n; i++) {
        while (k >= 2 && CR(out[k - 2], out[k - 1], p[i]) <= 0) k--;
        out[k][0] = p[i][0]; out[k][1] = p[i][1]; k++;
    }
    for (int i = n - 2, t = k + 1; i >= 0; i--) {
        while (k >= t && CR(out[k - 2], out[k - 1], p[i]) <= 0) k--;
        out[k][0] = p[i][0]; out[k][1] = p[i][1]; k++;
    }
#undef CR
    return k - 1;
}
// Shadow of a yaw-rotated box standing over world point (x, z); y0 / y1 = bottom / top above the ground there.
void shadow_box(World *w, float x, float z, float hx, float hz, float yawdeg, float y0, float y1) {
    if (w->env.shadow <= 0 || w->env.sun[1] < 0.05f) return;
    float yaw = yawdeg * DEG, cs = cosf(yaw), sn = sinf(yaw);
    float shx = -w->env.sun[0] / w->env.sun[1], shz = -w->env.sun[2] / w->env.sun[1];
    float p[8][2], o[18][2];
    int k = 0;
    for (int s = 0; s < 2; s++) {
        float h = s ? y1 : y0;
        for (int i = 0; i < 4; i++) {
            float lx = (i & 1) ? hx : -hx, lz = (i & 2) ? hz : -hz;
            p[k][0] = x + lx * cs + lz * sn + shx * h;
            p[k][1] = z - lx * sn + lz * cs + shz * h;
            k++;
        }
    }
    int n = hull(p, 8, o);
    // the shadows of buildings stay visible from far away
    decal_put(w, o, n, 0x0c1218, (int)(255 * w->env.shadow), (y1 > 3.0f && hx * hz > 12.0f) ? 1 : 0, 1);
}
// Water: one quad per chunk over the cells whose ground dips below the map's water level.
static void water_mesh(World *w) {
    const MapDef *M = w->map;
    const int N = HF_N + 1;
    if (M->water_alpha <= 0) return;
    float y = M->water_y;
    unsigned rgb = M->water_rgb;
    int alpha = M->water_alpha;
    for (int cj = 0; cj < CHUNKS; cj++)
        for (int ci = 0; ci < CHUNKS; ci++) {
            int i0 = 999, i1 = -1, j0 = 999, j1 = -1;
            for (int j = 0; j < CHUNK_CELLS; j++)
                for (int i = 0; i < CHUNK_CELLS; i++) {
                    const float *h = w->hf + (cj * CHUNK_CELLS + j) * N + ci * CHUNK_CELLS + i;
                    if (h[0] < y || h[1] < y || h[N] < y || h[N + 1] < y) {
                        if (i < i0) i0 = i;
                        if (i > i1) i1 = i;
                        if (j < j0) j0 = j;
                        if (j > j1) j1 = j;
                    }
                }
            if (i1 < 0) continue;
            float ax = (ci * CHUNK_CELLS + i0) * w->cell - w->half, bx = (ci * CHUNK_CELLS + i1 + 1) * w->cell - w->half;
            float az = (cj * CHUNK_CELLS + j0) * w->cell - w->half, bz = (cj * CHUNK_CELLS + j1 + 1) * w->cell - w->half;
            Mesh *m = &w->bucket[(cj * CHUNKS + ci) * SLOTS + S_WATER];
            unsigned base = (unsigned)m->n;
            Vtx *v = mesh_addv(m, 4);
            vset(v, v3(ax, y, bz), rgb, alpha, 0, 0, TEX_WHITE); vset(v + 1, v3(bx, y, bz), rgb, alpha, 0, 0, TEX_WHITE);
            vset(v + 2, v3(bx, y, az), rgb, alpha, 0, 0, TEX_WHITE); vset(v + 3, v3(ax, y, az), rgb, alpha, 0, 0, TEX_WHITE);
            quad_idx(m, base);
        }
}

// ----------------------------------------------------------------------------- solid props
static void colp_abs(World *w, float cx, float cy, float cz, float hx, float hy, float hz, float yawdeg, float ps) {
    if (w->nbox >= w->boxcap) {
        w->boxcap = w->boxcap * 2 + 256;
        w->box = realloc(w->box, sizeof(Box) * w->boxcap);
        w->boxr = realloc(w->boxr, sizeof(float) * w->boxcap);
    }
    Box b = { cx, cy, cz, hx, hy, hz, cosf(yawdeg * DEG), sinf(yawdeg * DEG), ps };
    w->box[w->nbox] = b;
    w->boxr[w->nbox] = sqrtf(hx * hx + hy * hy + hz * hz);
    w->nbox++;
}
static void col_abs(World *w, float cx, float cy, float cz, float hx, float hy, float hz, float yawdeg) {
    colp_abs(w, cx, cy, cz, hx, hy, hz, yawdeg, 0);
}
void add_colp(World *w, float x, float y, float z, float hx, float hy, float hz, float yawdeg, float pitchdeg) {
    V3 p = op(w, x, y, z);
    colp_abs(w, p.x, p.y, p.z, hx, hy, hz, yawdeg + w->org.yaw, -sinf(pitchdeg * DEG));
}
void add_col(World *w, float x, float y, float z, float hx, float hy, float hz, float yawdeg) {
    V3 p = op(w, x, y, z);
    col_abs(w, p.x, p.y, p.z, hx, hy, hz, yawdeg + w->org.yaw);
}
static int slot_of(int flags, int tex) { return tex >= TEX_FIRST_CUTOUT ? S_CUTOUT : (flags & F_DETAIL) ? S_DETAIL : S_MAIN; }
static void glow(Mesh *m, int from, int flags) { if (flags & F_GLOW) for (int i = from; i < m->n; i++) m->v[i].a = 0; }
static void box_abs(World *w, V3 p, float hx, float hy, float hz, float yaw, unsigned rgb, int tex, float us, float vs, int flags) {
    if (us <= 0) us = TEX_METRES[tex][0];
    if (vs <= 0) vs = TEX_METRES[tex][1];
    float g = gy(w, p.x, p.z);
    if (p.y - hy <= g + 0.3f && !(flags & F_GATE)) {      // standing on the ground: reach down to the lowest ground under it
        float cs = cosf(yaw * DEG), sn = sinf(yaw * DEG), lo = g;
        for (int k = 0; k < 4; k++) {
            float lx = (k & 1) ? hx : -hx, lz = (k & 2) ? hz : -hz;
            lo = fminf(lo, gy(w, p.x + lx * cs + lz * sn, p.z - lx * sn + lz * cs));
        }
        if (lo < p.y - hy - 0.02f) { float top = p.y + hy; hy = (top - (lo - 0.25f)) * 0.5f; p.y = top - hy; }
    }
    float ao = (flags & F_NOAO) ? 0 : 0.20f * fminf(1.0f, 2.0f / (hy + 0.3f));
    if (p.y - hy > g + 1.0f) ao *= 0.4f;                                    // not standing on the ground
    Mesh *m = (flags & F_GATE) ? &w->gates : bucket(w, p.x, p.z, slot_of(flags, tex));
    int n0 = m->n;
    mesh_box(m, p.x, p.y, p.z, hx, hy, hz, yaw, rgb, tex, us, vs, &w->env, ao, p.y - hy > g + 0.05f);
    glow(m, n0, flags);
    if (flags & F_COL) col_abs(w, p.x, p.y, p.z, hx, hy, hz, yaw);
    if (flags & F_SHADOW) shadow_box(w, p.x, p.z, hx, hz, yaw, fmaxf(0, p.y - hy - g), fmaxf(0, p.y + hy - g));
}
void add_box(World *w, float x, float y, float z, float hx, float hy, float hz, float yawdeg,
             unsigned rgb, int tex, float us, float vs, int flags) {
    box_abs(w, op(w, x, y, z), hx, hy, hz, yawdeg + w->org.yaw, rgb, tex, us, vs, flags);
}
void add_roof(World *w, float x, float y, float z, float hx, float hz, float h, float yawdeg, unsigned rgb, int tex, int flags) {
    float yaw = (yawdeg + w->org.yaw) * DEG, cs = cosf(yaw), sn = sinf(yaw);
    V3 c = op(w, x, y, z);
#define PT(lx, ly, lz) v3(c.x + (lx) * cs + (lz) * sn, c.y + (ly), c.z - (lx) * sn + (lz) * cs)
    Mesh *m = bucket(w, c.x, c.z, slot_of(flags, tex));
    float us = TEX_METRES[tex][0], vs = TEX_METRES[tex][1], sl = sqrtf(hz * hz + h * h);
    V3 in = v3(c.x, c.y + h * 0.3f, c.z);
    FV f[4];
    for (int s = -1; s <= 1; s += 2) {
        f[0] = (FV){PT(-hx, 0, s * hz), 0, 0, 0.92f}; f[1] = (FV){PT(hx, 0, s * hz), 2 * hx / us, 0, 0.92f};
        f[2] = (FV){PT(hx, h, 0), 2 * hx / us, sl / vs, 1}; f[3] = (FV){PT(-hx, h, 0), 0, sl / vs, 1};
        face(m, &w->env, f, 4, in, rgb, 255, tex);
        f[0] = (FV){PT(s * hx, 0, -hz), 0, 0, 0.9f}; f[1] = (FV){PT(s * hx, 0, hz), 2 * hz / us, 0, 0.9f}; f[2] = (FV){PT(s * hx, h, 0), hz / us, h / vs, 0.9f};
        face(m, &w->env, f, 3, in, shade(rgb, 0.9f), 255, tex);
    }
    if (flags & F_COL) {
        const float th = 0.12f;
        for (int s = -1; s <= 1; s += 2) {             // a slab under each slope: its top face is the roof surface
            float ny = hz / sl, nz = s * h / sl;         // outward normal in the roof's frame
            V3 q = PT(0, h * 0.5f - ny * th, s * hz * 0.5f - nz * th);
            colp_abs(w, q.x, q.y, q.z, hx, th, sl * 0.5f, yaw / DEG, nz);
        }
        col_abs(w, c.x, c.y + h * 0.25f, c.z, hx, h * 0.25f, hz * 0.5f, yaw / DEG);   // fills the gable ends
    }
#undef PT
    if (flags & F_SHADOW) { float g = gy(w, c.x, c.z); shadow_box(w, c.x, c.z, hx, hz * 0.5f, yaw / DEG, fmaxf(0, c.y - g), fmaxf(0, c.y + h - g)); }
}
static void cyl_abs(World *w, Mesh *m, V3 c, float r0, float hgt, float r1, int sides, unsigned rgb, int tex, float twist, int bottom) {
    float us = TEX_METRES[tex][0], vs = TEX_METRES[tex][1];
    V3 in = v3(c.x, c.y + hgt * 0.5f, c.z);
    if (bottom && sides <= 12) {
        FV b[12];
        for (int i = 0; i < sides; i++) {
            float a = 6.2832f * i / sides + twist;
            b[i] = (FV){v3(c.x + cosf(a) * r0, c.y, c.z + sinf(a) * r0), cosf(a) * r0 / us, sinf(a) * r0 / us, 0.8f};
        }
        face(m, &w->env, b, sides, in, rgb, 255, tex);
    }
    for (int i = 0; i < sides; i++) {
        float a0 = 6.2832f * i / sides + twist, a1 = 6.2832f * (i + 1) / sides + twist;
        float u0 = 6.2832f * r0 * i / sides / us, u1 = 6.2832f * r0 * (i + 1) / sides / us;
        FV f[4];
        f[0] = (FV){v3(c.x + cosf(a0) * r0, c.y, c.z + sinf(a0) * r0), u0, 0, 0.88f};
        f[1] = (FV){v3(c.x + cosf(a1) * r0, c.y, c.z + sinf(a1) * r0), u1, 0, 0.88f};
        if (r1 > 0.001f) {
            f[2] = (FV){v3(c.x + cosf(a1) * r1, c.y + hgt, c.z + sinf(a1) * r1), u1, hgt / vs, 1};
            f[3] = (FV){v3(c.x + cosf(a0) * r1, c.y + hgt, c.z + sinf(a0) * r1), u0, hgt / vs, 1};
            face(m, &w->env, f, 4, in, rgb, 255, tex);
            FV t[3] = { {v3(c.x, c.y + hgt, c.z), 0, 0, 1}, f[3], f[2] };
            face(m, &w->env, t, 3, in, rgb, 255, tex);
        } else {
            f[2] = (FV){v3(c.x, c.y + hgt, c.z), (u0 + u1) * 0.5f, hgt / vs, 1};
            face(m, &w->env, f, 3, in, rgb, 255, tex);
        }
    }
}
void add_cyl(World *w, float x, float y0, float z, float r0, float y1, float r1, int sides, unsigned rgb, int tex, int flags) {
    V3 c = op(w, x, y0, z);
    Mesh *m = bucket(w, c.x, c.z, slot_of(flags, tex));
    int n0 = m->n;
    cyl_abs(w, m, c, r0, y1 - y0, r1, sides, rgb, tex, w->org.yaw * DEG, c.y > gy(w, c.x, c.z) + 0.05f);
    glow(m, n0, flags);
    float r = (r0 + r1) * 0.5f * 0.85f, h = (y1 - y0) * 0.5f;
    if (flags & F_COL) col_abs(w, c.x, c.y + h, c.z, r, h, r, w->org.yaw);
    if (flags & F_SHADOW) { float g = gy(w, c.x, c.z); shadow_box(w, c.x, c.z, r, r, w->org.yaw, fmaxf(0, c.y - g), fmaxf(0, c.y + 2 * h - g)); }
}
void add_quad(World *w, V3 a, V3 b, V3 c, V3 d, unsigned rgb, int tex, float ur, float vr, int twoside, int flags) {
    V3 A = op(w, a.x, a.y, a.z), B = op(w, b.x, b.y, b.z), C = op(w, c.x, c.y, c.z), D = op(w, d.x, d.y, d.z);
    V3 n = v3norm(v3cross(v3sub(B, A), v3sub(C, A))), mid = v3mul(v3add(v3add(A, B), v3add(C, D)), 0.25f);
    Mesh *m = bucket(w, mid.x, mid.z, slot_of(flags, tex));
    FV f[4] = { {A, 0, 0, 1}, {B, ur, 0, 1}, {C, ur, vr, 1}, {D, 0, vr, 1} };
    int n0 = m->n;
    if (twoside && (flags & F_EVEN)) face_light = fmaxf(lightf(&w->env, n), lightf(&w->env, v3mul(n, -1)));
    face(m, &w->env, f, 4, v3sub(mid, n), rgb, 255, tex);
    if (twoside) face(m, &w->env, f, 4, v3add(mid, n), rgb, 255, tex);
    face_light = -1;
    glow(m, n0, flags);
}
// upright two-sided card; both sides get the same (average) light so a fence does not flip brightness
static void card_abs(World *w, V3 a, V3 b, float h, unsigned rgb, int tex, int flags) {
    float len = sqrtf((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z));
    Mesh *m = bucket(w, (a.x + b.x) * 0.5f, (a.z + b.z) * 0.5f, slot_of(flags, tex));
    float ur = len / TEX_METRES[tex][0], vr = fminf(h / TEX_METRES[tex][1], tex == TEX_FOLIAGE ? 0.97f : 1e9f);
    unsigned c = shade(rgb, w->env.ambient + w->env.diffuse * 0.55f);
    FV f[4] = { {a, 0, 0, 0.9f}, {b, ur, 0, 0.9f}, {v3(b.x, b.y + h, b.z), ur, vr, 1}, {v3(a.x, a.y + h, a.z), 0, vr, 1} };
    V3 n = v3norm(v3cross(v3sub(f[1].p, f[0].p), v3sub(f[2].p, f[0].p))), mid = v3mul(v3add(f[0].p, f[2].p), 0.5f);
    face(m, 0, f, 4, v3sub(mid, n), c, 255, tex);
    if (tex < TEX_FIRST_CUTOUT) face(m, 0, f, 4, v3add(mid, n), c, 255, tex);   // cut-outs are drawn without culling
}
void add_card(World *w, float x0, float z0, float x1, float z1, float y, float h, unsigned rgb, int tex, int flags) {
    card_abs(w, op(w, x0, y, z0), op(w, x1, y, z1), h, rgb, tex, flags);
}
void add_fence(World *w, const float (*pts)[2], int n, float h, unsigned rgb, int tex) {
    for (int i = 0; i + 1 < n; i++) {
        float dx = pts[i + 1][0] - pts[i][0], dz = pts[i + 1][1] - pts[i][1], l = sqrtf(dx * dx + dz * dz);
        int parts = (int)(l / 6.0f) + 1;
        for (int k = 0; k < parts; k++) {
            float t0 = (float)k / parts, t1 = (float)(k + 1) / parts;
            V3 a = v3(pts[i][0] + dx * t0, 0, pts[i][1] + dz * t0), b = v3(pts[i][0] + dx * t1, 0, pts[i][1] + dz * t1);
            a.y = gy(w, a.x, a.z); b.y = gy(w, b.x, b.z);
            card_abs(w, a, b, h, rgb, tex, F_DETAIL);
            card_abs(w, v3(a.x, a.y + h - 0.05f, a.z), v3(b.x, b.y + h - 0.05f, b.z), 0.07f, shade(rgb, 0.75f), TEX_WHITE, F_DETAIL);
            if (k > 0) mesh_box(bucket(w, a.x, a.z, S_DETAIL), a.x, a.y + h * 0.5f - 0.2f, a.z, 0.04f, h * 0.5f + 0.22f, 0.04f, 0, shade(rgb, 0.8f), TEX_WHITE, 1, 1, &w->env, 0, 0);
            float lo = fminf(a.y, b.y), hi = fmaxf(a.y, b.y) + h;
            col_abs(w, (a.x + b.x) * 0.5f, (lo + hi) * 0.5f, (a.z + b.z) * 0.5f, l / parts * 0.5f, (hi - lo) * 0.5f, 0.04f, atan2f(-dz, dx) / DEG);
        }
        for (int e = 0; e < (i + 2 == n ? 2 : 1); e++) {             // posts at the corners
            V3 p = v3(pts[i + e][0], gy(w, pts[i + e][0], pts[i + e][1]), pts[i + e][1]);
            mesh_box(bucket(w, p.x, p.z, S_DETAIL), p.x, p.y + h * 0.52f - 0.2f, p.z, 0.05f, h * 0.52f + 0.2f, 0.05f, 0, shade(rgb, 0.8f), TEX_WHITE, 1, 1, &w->env, 0, 0);
        }
    }
}
// a blob: `rings` rings of `sides` points between a bottom and a top point, radius profile sin-shaped, jittered
static void blob(World *w, Mesh *m, V3 c, float rx, float ry, float rz, int sides, int rings, float jit, unsigned rgb, float dark_low, int tex) {
    V3 pt[8][12];
    float tw = wrr(0, 6.28f);
    for (int r = 0; r < rings; r++) {
        float ph = 3.14159f * (r + 1) / (rings + 1), yy = -cosf(ph), rr = sinf(ph);
        for (int s = 0; s < sides; s++) {
            float a = 6.2832f * s / sides + tw + r * 0.5f, j = 1.0f + wrr(-jit, jit);
            pt[r][s] = v3(c.x + cosf(a) * rx * rr * j, c.y + yy * ry * (1.0f + wrr(-jit, jit) * 0.5f), c.z + sinf(a) * rz * rr * j);
        }
    }
    V3 bot = v3(c.x, c.y - ry, c.z), top = v3(c.x, c.y + ry, c.z);
    float uvs = 1.0f / TEX_METRES[tex][0];
#define FVP(p, k) (FV){p, ((p).x + (p).z) * uvs, (p).y * uvs, k}
    for (int s = 0; s < sides; s++) {
        int s1 = (s + 1) % sides;
        FV t[3] = { FVP(bot, dark_low), FVP(pt[0][s1], dark_low), FVP(pt[0][s], dark_low) };
        face(m, &w->env, t, 3, c, rgb, 255, tex);
        for (int r = 0; r + 1 < rings; r++) {
            float k0 = dark_low + (1 - dark_low) * (r + 1.0f) / rings, k1 = dark_low + (1 - dark_low) * (r + 2.0f) / rings;
            // jittered rings are not planar: two triangles
            FV t1[3] = { FVP(pt[r][s], k0), FVP(pt[r][s1], k0), FVP(pt[r + 1][s1], k1) };
            FV t2[3] = { FVP(pt[r][s], k0), FVP(pt[r + 1][s1], k1), FVP(pt[r + 1][s], k1) };
            face(m, &w->env, t1, 3, c, rgb, 255, tex); face(m, &w->env, t2, 3, c, rgb, 255, tex);
        }
        FV u[3] = { FVP(top, 1), FVP(pt[rings - 1][s], 1), FVP(pt[rings - 1][s1], 1) };
        face(m, &w->env, u, 3, c, rgb, 255, tex);
    }
#undef FVP
}
void add_rock(World *w, float x, float z, float r, float squash, unsigned rgb, int flags) {
    V3 c = op(w, x, 0, z);
    c.y = gy(w, c.x, c.z) + r * squash * 0.45f;
    blob(w, bucket(w, c.x, c.z, slot_of(flags, TEX_ROCK)), c, r, r * squash, r * wrr(0.75f, 1.1f), 6, 2, 0.22f, rgb, 0.7f, TEX_ROCK);
    if (flags & F_COL) col_abs(w, c.x, c.y, c.z, r * 0.68f, r * squash * 0.8f, r * 0.68f, wrr(0, 90));
    if (flags & F_SHADOW) shadow_box(w, c.x, c.z, r * 0.7f, r * 0.7f, 0, 0, r * squash * 1.3f);
}
static void blob_shadow(World *w, float x, float z, float h, float r) {
    if (w->env.shadow <= 0) return;
    float sx = -w->env.sun[0] / fmaxf(0.05f, w->env.sun[1]), sz = -w->env.sun[2] / fmaxf(0.05f, w->env.sun[1]);
    disc_put(w, x + sx * h, z + sz * h, r, r, 0x0c1218, (int)(255 * w->env.shadow), 0, 1);
}
void add_pine(World *w, float x, float z, float h) {
    V3 c = op(w, x, 0, z);
    c.y = gy(w, c.x, c.z) - 0.5f;
    float r = h * wrr(0.20f, 0.27f);
    unsigned g = shade(0x2f7a3c, wrr(0.72f, 1.12f));
    cyl_abs(w, bucket(w, c.x, c.z, h > 16 ? S_MAIN : S_DETAIL), c, 0.14f + h * 0.012f, h * 0.36f, 0.10f + h * 0.008f, 5, 0x6b4a2e, TEX_WOOD, 0, 0);
    Mesh *m = bucket(w, c.x, c.z, S_MAIN);
    float tw = wrr(0, 1);
    cyl_abs(w, m, v3(c.x, c.y + h * 0.24f, c.z), r, h * 0.42f, 0, 6, shade(g, 0.86f), TEX_WHITE, tw, 1);
    cyl_abs(w, m, v3(c.x, c.y + h * 0.48f, c.z), r * 0.74f, h * 0.34f, 0, 6, g, TEX_WHITE, tw + 0.5f, 1);
    cyl_abs(w, m, v3(c.x, c.y + h * 0.70f, c.z), r * 0.48f, h * 0.30f, 0, 5, shade(g, 1.13f), TEX_WHITE, tw + 1.0f, 1);
    col_abs(w, c.x, c.y + h * 0.2f, c.z, 0.16f + h * 0.012f, h * 0.2f, 0.16f + h * 0.012f, 0);
    col_abs(w, c.x, c.y + h * 0.46f, c.z, r * 0.55f, h * 0.18f, r * 0.55f, 0);
    col_abs(w, c.x, c.y + h * 0.78f, c.z, r * 0.3f, h * 0.18f, r * 0.3f, 0);
    blob_shadow(w, c.x, c.z, h * 0.5f, r * 1.15f);
}
void add_tree(World *w, float x, float z, float h, unsigned leaf) {
    V3 c = op(w, x, 0, z);
    c.y = gy(w, c.x, c.z) - 0.5f;
    float r = h * wrr(0.30f, 0.38f);
    cyl_abs(w, bucket(w, c.x, c.z, h > 12 ? S_MAIN : S_DETAIL), c, 0.18f + h * 0.015f, h * 0.5f, 0.12f + h * 0.01f, 5, 0x6a5038, TEX_WOOD, 0, 0);
    blob(w, bucket(w, c.x, c.z, S_MAIN), v3(c.x, c.y + h * 0.68f, c.z), r, h * 0.33f, r, 6, 2, 0.16f, shade(leaf, wrr(0.8f, 1.1f)), 0.62f, TEX_WHITE);
    col_abs(w, c.x, c.y + h * 0.22f, c.z, 0.2f + h * 0.015f, h * 0.22f, 0.2f + h * 0.015f, 0);
    col_abs(w, c.x, c.y + h * 0.68f, c.z, r * 0.62f, h * 0.26f, r * 0.62f, 0);
    blob_shadow(w, c.x, c.z, h * 0.68f, r * 1.05f);
}
void add_bush(World *w, float x, float z, float r, unsigned rgb) {
    V3 c = op(w, x, 0, z);
    c.y = gy(w, c.x, c.z) + r * 0.35f;
    blob(w, bucket(w, c.x, c.z, S_DETAIL), c, r, r * 0.62f, r, 5, 1, 0.2f, shade(rgb, wrr(0.8f, 1.1f)), 0.6f, TEX_WHITE);
}

// ----------------------------------------------------------------------------- gates
void gate_axes(const Gate *g, V3 *c, V3 *right, V3 *fwd) {
    float yaw = g->yaw * DEG;
    if (c) *c = v3(g->x, g->cy, g->z);
    if (right) *right = v3(cosf(yaw), 0, -sinf(yaw));
    if (fwd) *fwd = v3(-sinf(yaw), 0, -cosf(yaw));
}
int gate_passed(const Gate *g, V3 p0, V3 p1) {
    V3 c, r, f;
    gate_axes(g, &c, &r, &f);
    if (gate_down(g)) {
        if (!(p0.y > c.y && p1.y <= c.y)) return 0;
        float t = (p0.y - c.y) / (p0.y - p1.y);
        V3 p = v3sub(v3add(p0, v3mul(v3sub(p1, p0), t)), c);
        return fabsf(v3dot(p, r)) < g->w * 0.5f && fabsf(v3dot(p, f)) < g->h * 0.5f;
    }
    float d0 = v3dot(v3sub(p0, c), f), d1 = v3dot(v3sub(p1, c), f);
    if (!(d0 < 0 && d1 >= 0)) return 0;
    float t = d0 / (d0 - d1);
    V3 p = v3sub(v3add(p0, v3mul(v3sub(p1, p0), t)), c);
    return fabsf(v3dot(p, r)) < g->w * 0.5f && fabsf(p.y) < g->h * 0.5f;
}
static void gate_box(World *w, float x, float y, float z, float hx, float hy, float hz, float yaw, unsigned rgb, float us) {
    box_abs(w, v3(x, y, z), hx, hy, hz, yaw, rgb, TEX_CHECK, us, us, F_COL | F_GATE | F_NOAO);
}
static void add_gate(World *w, const Gate *g, unsigned rgb) {       // g->cy absolute
    if (g->type == GATE_WINDOW || g->type == GATE_DIVE) return;
    V3 c, r, f;
    gate_axes(g, &c, &r, &f);
    float t = 0.13f * fminf(2.0f, fmaxf(1.0f, g->w / 5.0f));        // big gates get thicker tubes
    if (g->type == GATE_PAD) {                                      // a square frame lying flat, on four legs (floating if high up)
        float a = g->w * 0.5f + t, b = g->h * 0.5f + t, gr = gy(w, c.x, c.z) - 0.3f;
        for (int s = -1; s <= 1; s += 2) {
            gate_box(w, c.x + f.x * b * s, c.y, c.z + f.z * b * s, a + t, t, t, g->yaw, rgb, 1);
            gate_box(w, c.x + r.x * a * s, c.y, c.z + r.z * a * s, t, t, b - t, g->yaw, rgb, 1);
            for (int e = -1; e <= 1; e += 2) {
                float px = c.x + r.x * a * s + f.x * b * e, pz = c.z + r.z * a * s + f.z * b * e;
                if (c.y - t - gr > 0.2f && c.y - gr < 14) gate_box(w, px, (c.y - t + gr) * 0.5f, pz, 0.05f, (c.y - t - gr) * 0.5f, 0.05f, g->yaw, 0x30333a, 1);
            }
        }
        return;
    }
    if (g->type == GATE_HOOP) {                                     // a floating frame
        float off = g->w * 0.5f + t, hh = g->h * 0.5f;
        for (int s = -1; s <= 1; s += 2) {
            gate_box(w, c.x + r.x * off * s, c.y, c.z + r.z * off * s, t, hh + 2 * t, t, g->yaw, rgb, 1);
            gate_box(w, c.x, c.y + (hh + t) * s, c.z, g->w * 0.5f, t, t, g->yaw, rgb, 1);
        }
        return;
    }
    float top = c.y + g->h * 0.5f, off = g->w * 0.5f + t;
    for (int s = -1; s <= 1; s += 2) {
        float px = c.x + r.x * off * s, pz = c.z + r.z * off * s, gr = gy(w, px, pz) - 0.3f;
        gate_box(w, px, (top + 2 * t + gr) * 0.5f, pz, t, (top + 2 * t - gr) * 0.5f, t, g->yaw, rgb, 1);
    }
    gate_box(w, c.x, top + t, c.z, g->w * 0.5f, t, t, g->yaw, rgb, 1);
    gate_box(w, c.x, top + 2 * t + 0.32f * t / 0.13f, c.z, off + t, 0.32f * t / 0.13f, 0.04f, g->yaw, 0xf4f4f4, 1.28f * t / 0.13f);
    if (c.y - g->h * 0.5f - gy(w, c.x, c.z) > 0.8f)
        gate_box(w, c.x, c.y - g->h * 0.5f - t, c.z, g->w * 0.5f, t, t, g->yaw, rgb, 1);
}
void world_set_track(World *w, const Track *track) {
    static const unsigned cols[3] = { 0xff7a1a, 0x24b4ff, 0xff3d6e };
    const MapDef *M = w->map;
    w->nbox = w->nstatic;
    mesh_reset(&w->gates);
    w->track = track;
    for (int t = 0; t < (track ? 1 : M->ntracks); t++) {
        const Track *T = track ? track : &M->tracks[t];
        for (int i = 0; i < T->n; i++) {
            Gate g = T->g[i];
            g.cy += g.ref ? gy(w, g.rx, g.rz) : gy(w, g.x, g.z);
            if (track) w->gate[i] = g;
            add_gate(w, &g, cols[t % 3]);
        }
    }
    if (w->env.night)                                               // gates glow in the dark
        for (int i = 0; i < w->gates.n; i++) w->gates.v[i].a = 30;
}

// ----------------------------------------------------------------------------- sky dome (unit directions * 100)
static V3 dirv(float az, float el) { return v3(cosf(el) * sinf(az) * 100, sinf(el) * 100, -cosf(el) * cosf(az) * 100); }
static unsigned lerp_rgb(const float *a, const float *b, float t) {
    int r = (int)((a[0] + (b[0] - a[0]) * t) * 255), g = (int)((a[1] + (b[1] - a[1]) * t) * 255), bl = (int)((a[2] + (b[2] - a[2]) * t) * 255);
    return (unsigned)(r << 16 | g << 8 | bl);
}
static void sky(World *w) {
    Mesh *m = &w->sky;
    const Env *E = &w->env;
    static const float el[] = {-90, -6, 0, 5, 14, 30, 55, 90};
    unsigned col[8];
    for (int i = 0; i < 8; i++) {
        float e = el[i];
        col[i] = e <= 0 ? lerp_rgb(E->fog, E->fog, 0) : e < 14 ? lerp_rgb(E->fog, E->sky_mid, e / 14) : lerp_rgb(E->sky_mid, E->sky_zenith, (e - 14) / 76);
    }
    const int S = 24;
    for (int i = 0; i < 7; i++)
        for (int s = 0; s < S; s++) {
            float a0 = 6.2832f * s / S, a1 = 6.2832f * (s + 1) / S;
            V3 p00 = dirv(a0, el[i] * DEG), p10 = dirv(a1, el[i] * DEG), p01 = dirv(a0, el[i + 1] * DEG), p11 = dirv(a1, el[i + 1] * DEG);
            unsigned base = (unsigned)m->n;
            Vtx *v = mesh_addv(m, 4);
            vset(v, p00, col[i], 255, 0, 0, TEX_WHITE); vset(v + 1, p10, col[i], 255, 0, 0, TEX_WHITE);
            vset(v + 2, p11, col[i + 1], 255, 0, 0, TEX_WHITE); vset(v + 3, p01, col[i + 1], 255, 0, 0, TEX_WHITE);
            quad_idx(m, base);
        }
    for (int c = 0; c < E->stars; c++) {
        float az = wrr(0, 6.2832f), e = asinf(wrr(0.04f, 1.0f)), r = wrr(0.10f, 0.26f) * DEG;
        mesh_tri(m, dirv(az - r / cosf(e), e - r), dirv(az + r / cosf(e), e - r), dirv(az, e + r), shade(0xffffff, wrr(0.45f, 1.0f)), 255);
    }
    for (int c = 0; c < E->clouds; c++) {       // flat stretched blobs at fixed directions
        float az = wrr(0, 6.2832f), e = wrr(9, 50) * DEG, sw = wrr(5, 13) * DEG, sh = sw * wrr(0.16f, 0.26f);
        float white[3] = {1, 1, 1};
        unsigned cc = shade(lerp_rgb(white, E->fog, wrr(0.05f, 0.3f)), E->night ? 0.25f : 1.0f);
        V3 ctr = dirv(az, e);
        for (int i = 0; i < 10; i++) {
            float t0 = 6.2832f * i / 10, t1 = 6.2832f * (i + 1) / 10;
            float k0 = 1 + 0.18f * sinf(t0 * 3 + c), k1 = 1 + 0.18f * sinf(t1 * 3 + c);
            mesh_tri(m, ctr, dirv(az + cosf(t0) * sw * k0 / cosf(e), e + sinf(t0) * sh * k0), dirv(az + cosf(t1) * sw * k1 / cosf(e), e + sinf(t1) * sh * k1), cc, 255);
        }
    }
    // sun or moon: a soft glow behind a disc
    float saz = atan2f(E->sun[0], -E->sun[2]), sel = asinf(E->sun[1]);
    unsigned sc = lerp_rgb(E->sun_rgb, E->sun_rgb, 0);
    for (int ring = 0; ring < 2; ring++)
        for (int i = 0; i < 16; i++) {
            float t0 = 6.2832f * i / 16, t1 = 6.2832f * (i + 1) / 16, r = (ring ? 2.6f : 7.0f) * DEG;
            mesh_tri(m, dirv(saz, sel), dirv(saz + cosf(t0) * r / cosf(sel), sel + sinf(t0) * r), dirv(saz + cosf(t1) * r / cosf(sel), sel + sinf(t1) * r),
                     sc, ring ? 255 : 55);
        }
    for (int ring = 0; ring < 2; ring++) {      // distant mountains: two jagged rings, hazy
        if (!E->mountain[ring]) continue;
        const int N = 96;
        for (int s = 0; s < N; s++) {
            float a0 = 6.2832f * s / N, a1 = 6.2832f * (s + 1) / N;
            int s1 = (s + 1) % N;
            float h0 = (0.6f + (ring ? 4.2f : 6.5f) * vnoise(s * 0.37f + ring * 40, ring * 9.0f) * (0.4f + vnoise(s * 0.11f, 5 + ring))) * DEG;
            float h1 = (0.6f + (ring ? 4.2f : 6.5f) * vnoise(s1 * 0.37f + ring * 40, ring * 9.0f) * (0.4f + vnoise(s1 * 0.11f, 5 + ring))) * DEG;
            V3 b0 = dirv(a0, -1 * DEG), b1 = dirv(a1, -1 * DEG), t0 = dirv(a0, h0), t1 = dirv(a1, h1);
            mesh_tri(m, b0, b1, t1, E->mountain[ring], 255);
            mesh_tri(m, b0, t1, t0, E->mountain[ring], 255);
        }
    }
}

// ----------------------------------------------------------------------------- build
static Range append(World *w, Mesh *m, Chunk *c) {
    Range r = { w->all.ni, m->ni };
    if (!m->ni) return r;
    unsigned base = (unsigned)w->all.n;
    memcpy(mesh_addv(&w->all, m->n), m->v, sizeof(Vtx) * m->n);
    unsigned *ix = mesh_addi(&w->all, m->ni);
    for (int i = 0; i < m->ni; i++) ix[i] = m->idx[i] + base;
    if (c)
        for (int i = 0; i < m->n; i++) {
            const Vtx *v = &m->v[i];
            if (v->x < c->min[0]) c->min[0] = v->x;
            if (v->x > c->max[0]) c->max[0] = v->x;
            if (v->y < c->min[1]) c->min[1] = v->y;
            if (v->y > c->max[1]) c->max[1] = v->y;
            if (v->z < c->min[2]) c->min[2] = v->z;
            if (v->z > c->max[2]) c->max[2] = v->z;
        }
    return r;
}
void world_build(World *w, const MapDef *map) {
    if (w->hf) {                                   // drop the previous map
        free(w->hf); mesh_free(&w->all); mesh_free(&w->sky); mesh_free(&w->gates); free(w->box); free(w->boxr);
    }
    memset(w, 0, sizeof(*w));
    w->map = map; w->env = map->env;
    rs = 2463534242u;
    terrain_fill(w);
    const int NB = CHUNKS * CHUNKS * SLOTS;
    w->bucket = calloc(NB, sizeof(Mesh));
    world_at_reset(w);
    sky(w);
    if (map->build) map->build(w);
    world_at_reset(w);
    terrain_mesh(w);
    water_mesh(w);
    for (int c = 0; c < CHUNKS * CHUNKS; c++)
        for (int k = 0; k < 3; k++) { w->chunk[c].min[k] = 1e9f; w->chunk[c].max[k] = -1e9f; }
    // what is drawn far away comes first, super-chunk by super-chunk and layer by layer, so each layer of a
    // super-chunk is one contiguous range
    static const int far_slot[4] = { S_TERRAIN1, S_DECAL_FAR1, S_SHADOW_FAR1, S_MAIN };
    for (int sj = 0; sj < CHUNKS / SUPER; sj++)
        for (int si = 0; si < CHUNKS / SUPER; si++) {
            Super *S = &w->super[sj * (CHUNKS / SUPER) + si];
            Range *R[4] = { &S->terrain, &S->decal, &S->shadow, &S->main };
            for (int k = 0; k < 4; k++) {
                R[k]->first = w->all.ni;
                for (int j = 0; j < SUPER; j++)
                    for (int i = 0; i < SUPER; i++) {
                        int c = (sj * SUPER + j) * CHUNKS + si * SUPER + i;
                        w->chunk[c].r[far_slot[k]] = append(w, &w->bucket[c * SLOTS + far_slot[k]], &w->chunk[c]);
                    }
                R[k]->count = w->all.ni - R[k]->first;
            }
        }
    for (int c = 0; c < CHUNKS * CHUNKS; c++)
        for (int s = 0; s < SLOTS; s++)
            if (s != S_TERRAIN1 && s != S_DECAL_FAR1 && s != S_SHADOW_FAR1 && s != S_MAIN)
                w->chunk[c].r[s] = append(w, &w->bucket[c * SLOTS + s], &w->chunk[c]);
    w->tris = 0;                                   // statistics: everything at full detail (not the far versions)
    for (int c = 0; c < CHUNKS * CHUNKS; c++)
        for (int s = 0; s < SLOTS; s++)
            if (s != S_TERRAIN1 && s != S_DECAL_FAR1 && s != S_SHADOW_FAR1) w->tris += w->chunk[c].r[s].count / 3;
    for (int i = 0; i < NB; i++) mesh_free(&w->bucket[i]);
    free(w->bucket); w->bucket = 0;
    {                                              // flat ground outside the map
        Mesh ring = {0};
        // it starts a little inside the map and a hair lower, so no gap can open along the rim
        const float F = 9000, H = w->half - 2.0f, UV = 1.0f / TEX_METRES[TEX_GROUND][0], y = w->edge_h - 0.06f;
        unsigned c = (unsigned)(clampf(w->ring_rgb[0], 0, 1) * 255) << 16 | (unsigned)(clampf(w->ring_rgb[1], 0, 1) * 255) << 8 | (unsigned)(clampf(w->ring_rgb[2], 0, 1) * 255);
        float r[4][4] = {{-F, -H, -F, F}, {H, F, -F, F}, {-H, H, -F, -H}, {-H, H, H, F}};
        for (int i = 0; i < 4; i++) {
            unsigned base = (unsigned)ring.n;
            Vtx *v = mesh_addv(&ring, 4);
            vset(v, v3(r[i][0], y, r[i][3]), c, 255, r[i][0] * UV, r[i][3] * UV, TEX_GROUND); vset(v + 1, v3(r[i][1], y, r[i][3]), c, 255, r[i][1] * UV, r[i][3] * UV, TEX_GROUND);
            vset(v + 2, v3(r[i][1], y, r[i][2]), c, 255, r[i][1] * UV, r[i][2] * UV, TEX_GROUND); vset(v + 3, v3(r[i][0], y, r[i][2]), c, 255, r[i][0] * UV, r[i][2] * UV, TEX_GROUND);
            quad_idx(&ring, base);
        }
        w->ring = append(w, &ring, 0);
        mesh_free(&ring);
    }
    w->nstatic = w->nbox;
    world_set_track(w, 0);
}
