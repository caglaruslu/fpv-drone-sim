/* Procedural texture pack for the FPV simulator. See textures.h.
 *
 * How it works: every generator paints into a float RGB buffer (0..1) with y = 0 at the BOTTOM of the
 * texture, using a few scratch layers of periodic value noise and some "max" masks for stamped
 * features (cracks, blobs). Everything wraps on TEX_SIZE, so the result tiles.
 * Deterministic: integer hash only, no rand(), no state kept between calls.
 */
#include "textures.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define S TEX_SIZE
#define SM (TEX_SIZE - 1) /* TEX_SIZE is a power of two */
#define NPIX (TEX_SIZE * TEX_SIZE)
#define TAU 6.2831853f

const float TEX_METRES[TEX_COUNT][2] = {
    [TEX_WHITE] = {1.0f, 1.0f},   [TEX_GROUND] = {8.0f, 8.0f},  [TEX_WALL] = {8.0f, 6.4f},    [TEX_CONCRETE] = {5.0f, 5.0f},
    [TEX_CORR] = {2.4f, 2.4f},    [TEX_CHECK] = {1.0f, 1.0f},   [TEX_BRICK] = {2.0f, 2.0f},   [TEX_WOOD] = {2.0f, 2.0f},
    [TEX_ROCK] = {6.0f, 6.0f},    [TEX_ROOF] = {2.0f, 2.0f},    [TEX_ASPHALT] = {6.0f, 6.0f}, [TEX_PLASTER] = {4.0f, 4.0f},
    [TEX_HOUSE] = {4.0f, 3.0f},   [TEX_METAL] = {2.0f, 2.0f},   [TEX_TILE] = {2.0f, 2.0f},    [TEX_SHOJI] = {2.0f, 2.0f},
    [TEX_FENCE] = {2.0f, 2.0f},   [TEX_FOLIAGE] = {2.0f, 1.0f}, [TEX_BARS] = {2.0f, 2.0f},
};

typedef struct {
    float *c;    /* colour, NPIX * 3, 0..1 */
    float *a;    /* alpha, NPIX, 0 or 1 (cut-outs only) */
    float *n[4]; /* scratch layers, NPIX each */
} Work;

/* ------------------------------------------------------------------------------------------- basics */
static unsigned hashu(unsigned x, unsigned y, unsigned s) {
    unsigned h = x * 0x8da6b343u ^ y * 0xd8163841u ^ s * 0xcb1ab31fu;
    h ^= h >> 13; h *= 0x5bd1e995u;
    h ^= h >> 15; h *= 0x27d4eb2du;
    h ^= h >> 13;
    return h;
}
/* 0..1 */
static float hf(unsigned x, unsigned y, unsigned s) { return (float)(hashu(x, y, s) >> 8) * (1.0f / 16777216.0f); }

static inline float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
static inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
/* smoothstep; also works with a > b (falling edge) */
static inline float sstep(float a, float b, float x) {
    float t = clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
/* distance to the nearest multiple of p */
static inline float rep(float x, float p) { return fabsf(x - p * floorf(x / p + 0.5f)); }
/* x wrapped into [-S/2, S/2) */
static inline float wrapd(float d) { return d - (float)S * floorf(d / (float)S + 0.5f); }
static inline float lay(const float *n, int x, int y) { return n[((y & SM) * S) + (x & SM)]; }
static inline void setg(float *p, float g) { p[0] = p[1] = p[2] = g; }
static inline void set3(float *p, float r, float g, float b) { p[0] = r; p[1] = g; p[2] = b; }
static inline void mul3(float *p, float k) { p[0] *= k; p[1] *= k; p[2] *= k; }
static inline void mix3(float *p, float r, float g, float b, float t) {
    p[0] += (r - p[0]) * t; p[1] += (g - p[1]) * t; p[2] += (b - p[2]) * t;
}

/* ------------------------------------------------------------------------------------------- noise layers */
/* dst += amp * value noise with fx x fy cells across the tile (periodic). fx, fy <= 128. */
static void noise_add(float *dst, int fx, int fy, float amp, unsigned seed) {
    float lat[128 * 128];
    int x0[S], x1[S];
    float wx[S];
    for (int j = 0; j < fy; j++)
        for (int i = 0; i < fx; i++) lat[j * fx + i] = hf(i, j, seed) * amp;
    for (int x = 0; x < S; x++) {
        float p = (x + 0.5f) * fx / S;
        int i = (int)p;
        float t = p - i;
        x0[x] = i % fx; x1[x] = (i + 1) % fx; wx[x] = t * t * (3 - 2 * t);
    }
    for (int y = 0; y < S; y++) {
        float p = (y + 0.5f) * fy / S;
        int j = (int)p;
        float t = p - j, ty = t * t * (3 - 2 * t);
        const float *a = lat + (j % fy) * fx, *b = lat + ((j + 1) % fy) * fx;
        float *d = dst + y * S;
        for (int x = 0; x < S; x++) {
            float top = a[x0[x]] + (a[x1[x]] - a[x0[x]]) * wx[x];
            float bot = b[x0[x]] + (b[x1[x]] - b[x0[x]]) * wx[x];
            d[x] += top + (bot - top) * ty;
        }
    }
}

/* Fractal noise, base frequency fx x fy cells per tile, normalised so the layer spans exactly 0..1. */
static void fbm_fill(float *dst, int fx, int fy, int oct, unsigned seed) {
    float amp = 1.0f, lo = 1e9f, hi = -1e9f;
    memset(dst, 0, NPIX * sizeof(float));
    for (int o = 0; o < oct && fx <= 128 && fy <= 128; o++) {
        noise_add(dst, fx, fy, amp, seed + (unsigned)o * 101u);
        fx *= 2; fy *= 2; amp *= 0.5f;
    }
    for (int i = 0; i < NPIX; i++) {
        if (dst[i] < lo) lo = dst[i];
        if (dst[i] > hi) hi = dst[i];
    }
    float k = hi > lo ? 1.0f / (hi - lo) : 0.0f;
    for (int i = 0; i < NPIX; i++) dst[i] = (dst[i] - lo) * k;
}

/* ------------------------------------------------------------------------------------------- masks */
/* All mask primitives write max(coverage) so overlapping stamps do not add up, and wrap on the tile. */
static void m_line(float *m, float x0, float y0, float x1, float y1, float hw) {
    float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, pad = hw + 1.0f;
    int xa = (int)floorf(fminf(x0, x1) - pad), xb = (int)ceilf(fmaxf(x0, x1) + pad);
    int ya = (int)floorf(fminf(y0, y1) - pad), yb = (int)ceilf(fmaxf(y0, y1) + pad);
    for (int y = ya; y <= yb; y++)
        for (int x = xa; x <= xb; x++) {
            float px = x + 0.5f - x0, py = y + 0.5f - y0;
            float t = l2 > 0 ? clamp01((px * dx + py * dy) / l2) : 0;
            float ex = px - t * dx, ey = py - t * dy;
            float cov = clamp01(hw + 0.5f - sqrtf(ex * ex + ey * ey));
            float *p = m + ((y & SM) * S) + (x & SM);
            if (cov > *p) *p = cov;
        }
}

/* Soft ellipse; the edge is roughened by the noise layer nz (rough 0 = clean), soft = width of the falloff (0..1). */
static void m_blob(float *m, float cx, float cy, float rx, float ry, const float *nz, float rough, float soft) {
    float k = 1.0f + rough;
    int xa = (int)floorf(cx - rx * k - 1), xb = (int)ceilf(cx + rx * k + 1);
    int ya = (int)floorf(cy - ry * k - 1), yb = (int)ceilf(cy + ry * k + 1);
    for (int y = ya; y <= yb; y++)
        for (int x = xa; x <= xb; x++) {
            float ex = (x + 0.5f - cx) / rx, ey = (y + 0.5f - cy) / ry;
            float d = sqrtf(ex * ex + ey * ey);
            if (nz) d += (lay(nz, x, y) - 0.5f) * 2.0f * rough;
            float cov = sstep(1.0f, 1.0f - soft, d);
            float *p = m + ((y & SM) * S) + (x & SM);
            if (cov > *p) *p = cov;
        }
}

/* A wandering crack: random walk around a main direction, tapering, with the odd branch. */
static void m_crack(float *m, float x, float y, float ang, int steps, float hw, unsigned seed) {
    float a = ang;
    for (int i = 0; i < steps; i++) {
        float len = 4.0f + 5.0f * hf(i, 1, seed);
        a = ang + (a - ang) * 0.7f + (hf(i, 2, seed) - 0.5f) * 1.5f;
        float nx = x + cosf(a) * len, ny = y + sinf(a) * len;
        m_line(m, x, y, nx, ny, hw * (1.0f - 0.5f * (float)i / (float)steps));
        x = nx; y = ny;
        if (steps > 8 && hf(i, 3, seed) < 0.07f)
            m_crack(m, x, y, ang + (hf(i, 4, seed) < 0.5f ? 0.9f : -0.9f), steps / 3, hw * 0.75f, seed * 31u + (unsigned)i);
    }
}

static void m_clear(float *m) { memset(m, 0, NPIX * sizeof(float)); }

/* ------------------------------------------------------------------------------------------- Voronoi */
#define VMAX 12
typedef struct {
    int n;
    float cs;                                                                /* cell size in texels */
    float x[VMAX * VMAX], y[VMAX * VMAX];                                    /* site position */
    float dx[VMAX * VMAX], dy[VMAX * VMAX], tone[VMAX * VMAX];               /* per-site facet slope + brightness */
} Sites;

/* jit = how far a site may wander inside its lattice cell (0..1); lower values give more even cells */
static void sites_init(Sites *s, int n, float jit, unsigned seed) {
    s->n = n; s->cs = (float)S / (float)n;
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            int k = j * n + i;
            float a = hf(i, j, seed + 2) * TAU;
            s->x[k] = (i + 0.5f + jit * (hf(i, j, seed) - 0.5f)) * s->cs;
            s->y[k] = (j + 0.5f + jit * (hf(i, j, seed + 1) - 0.5f)) * s->cs;
            s->dx[k] = cosf(a); s->dy[k] = sinf(a);
            s->tone[k] = hf(i, j, seed + 3);
        }
}

/* Nearest site: returns its index, the vector from the site (ox, oy), the distance to the cell edge and the
   index of the site on the other side of that edge. */
static int voro(const Sites *s, float px, float py, float *ox, float *oy, float *edge, int *other) {
    int n = s->n, ci = (int)floorf(px / s->cs), cj = (int)floorf(py / s->cs), best = 0, second = 0;
    float d1 = 1e9f, d2 = 1e9f, x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    for (int j = cj - 1; j <= cj + 1; j++)
        for (int i = ci - 1; i <= ci + 1; i++) {
            int wi = ((i % n) + n) % n, wj = ((j % n) + n) % n, k = wj * n + wi;
            float vx = px - (s->x[k] + (float)(i - wi) * s->cs), vy = py - (s->y[k] + (float)(j - wj) * s->cs);
            float d = vx * vx + vy * vy;
            if (d < d1) { d2 = d1; x2 = x1; y2 = y1; second = best; d1 = d; x1 = vx; y1 = vy; best = k; }
            else if (d < d2) { d2 = d; x2 = vx; y2 = vy; second = k; }
        }
    *ox = x1; *oy = y1;
    float sx = x1 - x2, sy = y1 - y2, sl = sqrtf(sx * sx + sy * sy);
    *edge = sl > 1e-4f ? (d2 - d1) / (2.0f * sl) : 0.0f;
    *other = second;
    return best;
}

/* ------------------------------------------------------------------------------------------- TEX_GROUND */
static void gen_ground(Work *w) {
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1], *n2 = w->n[2], *m = w->n[3];
    fbm_fill(n0, 7, 7, 3, 11u);
    fbm_fill(n1, 13, 13, 2, 12u);
    fbm_fill(n2, 40, 40, 2, 13u);
    for (int i = 0; i < NPIX; i++)
        setg(c + 3 * i, 0.885f + (n0[i] - 0.5f) * 0.07f + (n1[i] - 0.5f) * 0.15f + (n2[i] - 0.5f) * 0.05f);

    /* dark tufts seen from above: an irregular clump (a few overlapping soft blobs) with some short blades lying
       across it, near-parallel, each from its own base, in any direction (there is no common "up" from above).
       They grow in patches (none where n0 is low) and the centres are fully jittered so no grid shows. */
    m_clear(m);
    for (int j = 0; j < 20; j++)
        for (int i = 0; i < 20; i++) {
            float cx = (i + hf(i, j, 15u) * 1.8f - 0.4f) * (S / 20.0f), cy = (j + hf(i, j, 16u) * 1.8f - 0.4f) * (S / 20.0f);
            float dens = lay(n0, (int)floorf(cx), (int)floorf(cy));
            if (dens < 0.45f || hf(i, j, 14u) > 0.35f + 1.3f * (dens - 0.45f)) continue;
            int nb = 3 + (int)(hf(i, j, 17u) * 3.0f);
            float a0 = hf(i, j, 18u) * TAU, sz = 0.7f + 0.8f * hf(i, j, 26u);
            for (int k = 0; k < nb; k++) {
                unsigned q = (unsigned)(j * 11 + k);
                float ox = (hf(i, q, 27u) - 0.5f) * 7.0f * sz, oy = (hf(i, q, 28u) - 0.5f) * 7.0f * sz;
                float a = a0 + (hf(i, q, 29u) - 0.5f) * 0.3f, l = (3.5f + 3.5f * hf(i, q, 25u)) * sz;
                m_blob(m, cx + ox, cy + oy, (2.0f + 1.8f * hf(i, q, 30u)) * sz, (2.0f + 1.8f * hf(i, q, 36u)) * sz, n2, 0.7f, 0.9f);
                m_line(m, cx + ox, cy + oy, cx + ox + cosf(a) * l, cy + oy + sinf(a) * l, 0.6f);
            }
        }
    for (int i = 0; i < NPIX; i++) mul3(c + 3 * i, 1.0f - 0.085f * m[i]);

    /* light flecks (dry blades, small stones), lying in any direction */
    m_clear(m);
    for (int j = 0; j < 14; j++)
        for (int i = 0; i < 14; i++) {
            if (hf(i, j, 19u) > 0.50f) continue;
            float cx = (i + hf(i, j, 20u) * 1.8f - 0.4f) * (S / 14.0f), cy = (j + hf(i, j, 21u) * 1.8f - 0.4f) * (S / 14.0f);
            float a = hf(i, j, 22u) * TAU, l = 2.0f + 3.0f * hf(i, j, 23u);
            m_line(m, cx, cy, cx + cosf(a) * l, cy + sinf(a) * l, 0.7f);
        }
    for (int i = 0; i < NPIX; i++) {
        float *p = c + 3 * i;
        p[0] += 0.07f * m[i]; p[1] += 0.07f * m[i]; p[2] += 0.055f * m[i];
    }

    /* a few bare spots of dry soil: darker and warm, so a green tint turns them olive-brown */
    m_clear(m);
    for (int k = 0; k < 4; k++) {
        float r = 10.0f + 9.0f * hf(k, 3, 24u);
        m_blob(m, hf(k, 0, 24u) * S, hf(k, 1, 24u) * S, r * (0.8f + 0.6f * hf(k, 2, 24u)), r, n1, 0.8f, 0.8f);
    }
    for (int i = 0; i < NPIX; i++) {
        float t = 0.96f + 0.12f * (n2[i] - 0.5f) + 0.06f * (n1[i] - 0.5f);
        mix3(c + 3 * i, 0.87f * t, 0.79f * t, 0.68f * t, 0.8f * m[i]);
    }
    for (int i = 0; i < NPIX * 3; i++) c[i] = c[i] < 0.72f ? 0.72f : c[i];
}

/* ------------------------------------------------------------------------------------------- TEX_WALL */
/* 2 columns x 2 floors; a column is 128 texels (4 m), a floor 128 texels (3.2 m). */
static void gen_wall(Work *w) {
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1];
    /* how far the blinds are let down in each of the 8 panes (0 = none) */
    static const float blind[8] = {0.0f, 0.0f, 0.62f, 0.85f, 0.0f, 0.0f, 0.0f, 0.3f};
    fbm_fill(n0, 3, 3, 2, 26u);
    fbm_fill(n1, 48, 3, 2, 27u);
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            float *p = c + 3 * (y * S + x);
            int cx = x & 127, fy = y & 127, win = (x >> 7) | ((y >> 7) << 1);
            float fx = cx + 0.5f, fyf = fy + 0.5f;
            if (fy < 44) { /* spandrel band */
                float g = 0.90f + 0.035f * (hf((x >> 6) & 3, y >> 7, 28u) - 0.5f) * 2.0f;
                g -= 0.07f * sstep(0.5f, 0.95f, lay(n1, x, y)) * (fyf / 44.0f); /* dirt runs below the sill */
                g *= 1.0f - 0.22f * sstep(1.7f, 0.5f, rep(fx, 64.0f));           /* panel joints */
                g *= 1.0f - 0.20f * sstep(34.0f, 41.0f, fyf);                    /* shadow under the sill */
                g *= 1.0f - 0.18f * sstep(2.5f, 0.5f, fyf);                      /* drip edge at the bottom */
                if (fy >= 41) g = 0.98f - 0.05f * (float)(43 - fy);              /* sill ledge */
                setg(p, g);
                continue;
            }
            float dm = rep(fx, 128.0f), dt = fabsf(fx - 64.0f); /* thick mullion on the column line, thin one in the middle */
            if (dm < 5.0f || dt < 2.5f) {
                float g = dm < 5.0f ? 0.93f - 0.03f * (fx < 64 ? fx : fx - 128.0f) : 0.90f - 0.04f * (fx - 64.0f);
                setg(p, g);
                continue;
            }
            float e = fminf(dm - 5.0f, dt - 2.5f); /* distance to the nearest mullion edge */
            if (e < 2.0f || fy < 47 || fy >= 124) { /* dark window frame */
                float g = fy >= 124 ? 0.34f : 0.40f;
                set3(p, g, g + 0.01f, g + 0.03f);
                continue;
            }
            /* glass */
            int pane = win * 2 + (cx >= 64);
            float t = (fyf - 47.0f) / 77.0f;
            float k = 0.86f + 0.28f * lay(n0, x + win * 53, y + win * 31);
            float s = fx + fyf * 0.55f + (float)pane * 37.0f;
            k += 0.10f * sstep(18.0f, 6.0f, rep(s, 110.0f)); /* soft diagonal reflection streak */
            float tt = t * t * (3 - 2 * t);
            float r = mixf(0.15f, 0.36f, tt) * k, g = mixf(0.19f, 0.43f, tt) * k, b = mixf(0.26f, 0.53f, tt) * k;
            if (win == 2) { r = r * 1.15f + 0.07f; g = g * 1.15f + 0.07f; b = b * 1.12f + 0.06f; } /* lighter room behind */
            k = 1.0f - 0.35f * sstep(8.0f, 0.0f, 124.0f - fyf); /* shadow of the head */
            r *= k; g *= k; b *= k;
            if (blind[pane] > 0 && t > 1.0f - blind[pane]) {
                float sl = rep(fyf, 6.0f) / 3.0f; /* slats, 6 texels pitch */
                float bg = 0.80f - 0.16f * sl * sl;
                if (t - (1.0f - blind[pane]) < 0.04f) bg = 0.55f; /* bottom rail */
                r = mixf(bg, r, 0.22f); g = mixf(bg, g, 0.22f); b = mixf(bg * 0.97f, b, 0.22f);
            }
            set3(p, r, g, b);
        }
}

/* ------------------------------------------------------------------------------------------- TEX_CONCRETE */
/* 2 x 2 formwork panels of 128 texels; the joints sit at 64 and 192 so none lies on the tile border. */
static void gen_concrete(Work *w) {
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1], *n2 = w->n[2], *n3 = w->n[3];
    fbm_fill(n0, 4, 4, 3, 31u);
    fbm_fill(n1, 44, 2, 2, 32u);
    fbm_fill(n2, 20, 20, 2, 33u);
    fbm_fill(n3, 7, 7, 2, 35u);
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x;
            float lx = (float)((x + 64) & 127) + 0.5f, ly = (float)((y + 64) & 127) + 0.5f;
            float dj = fminf(fminf(lx, 128.0f - lx), fminf(ly, 128.0f - ly));
            float g = 0.86f + 0.07f * hf(((x + 64) >> 7) & 1, ((y + 64) >> 7) & 1, 34u);
            g += (n0[i] - 0.5f) * 0.09f + (n2[i] - 0.5f) * 0.06f;
            g -= 0.07f * sstep(0.58f, 0.80f, n3[i]);                 /* blotchy stains, several per panel */
            g -= 0.03f * sstep(1.6f, 0.4f, rep(ly, 32.0f));          /* faint board marks */
            float t = 128.0f - ly;                                   /* texels below the top joint of the panel */
            g -= (0.20f * sstep(0.50f, 0.80f, n1[i]) + 0.03f) * expf(-t / 42.0f) + 0.05f * expf(-t / 8.0f); /* dirt drips */
            /* tie holes, 4 per panel, each with a short run below it */
            float hx = fabsf(lx - 64.0f) - 40.0f, hy = fabsf(ly - 64.0f) - 40.0f;
            float ty = (ly < 64.0f ? 24.0f : 104.0f) - ly;
            if (ty > 0 && ty < 22.0f && fabsf(hx) < 2.2f) g -= 0.07f * (1.0f - ty / 22.0f);
            float dh = sqrtf(hx * hx + hy * hy);
            g += 0.04f * sstep(6.5f, 4.5f, dh);
            g = mixf(g, 0.40f, sstep(3.6f, 2.4f, dh));
            /* joint: dark groove with a slightly lighter chamfer */
            g += 0.035f * sstep(6.0f, 3.5f, dj);
            g *= 1.0f - 0.42f * sstep(2.6f, 0.8f, dj);
            setg(c + 3 * i, g);
        }
}

/* ------------------------------------------------------------------------------------------- TEX_CORR */
static void gen_corr(Work *w) {
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1];
    float shade[16], prof[16];
    const float seam = 150.0f;
    fbm_fill(n0, 3, 3, 2, 41u);
    fbm_fill(n1, 36, 2, 2, 42u);
    for (int i = 0; i < 16; i++) {
        /* Quarter-rib phase shift: crests at x = 12 + 16k, valleys at 4 + 16k. Each 8-texel mip cell then holds
           a symmetric half rib, so the side-light term cancels there instead of leaving 1-texel stripes. */
        float ph = (i + 4.5f) / 16.0f * TAU;
        prof[i] = cosf(ph);                                   /* +1 on the crest, -1 in the valley */
        shade[i] = 0.855f + 0.080f * sinf(ph) + 0.035f * prof[i]; /* lit from one side, valleys a bit darker */
    }
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x;
            float fx = x + 0.5f, fy = y + 0.5f;
            float g = shade[x & 15] + (n0[i] - 0.5f) * 0.07f;
            float dy = seam + 1.6f * prof[x & 15] - fy; /* > 0: below the edge of the upper sheet */
            if (dy > 0) g *= 1.0f - 0.34f * sstep(7.0f, 0.5f, dy);
            else g += 0.05f * sstep(-2.5f, -0.3f, dy);
            /* sheet overlap, one vertical line in a valley */
            float dv = fx - 100.0f;
            if (dv > 0) g *= 1.0f - 0.16f * sstep(4.0f, 0.3f, dv);
            /* bolts on every second crest, just above the seam */
            float bx = rep(fx - 12.0f, 32.0f), by = fy - (seam + 9.0f), db = sqrtf(bx * bx + by * by);
            g = mixf(g, 0.50f, sstep(3.0f, 1.8f, db));
            float r = g, gg = g, b = g;
            /* rust runs below the seam */
            float t = dy > 0 ? dy : dy + (float)S;
            float ru = sstep(0.55f, 0.85f, n1[i]) * expf(-t / 75.0f) * 0.55f + sstep(0.80f, 1.0f, n1[i]) * 0.12f;
            ru = clamp01(ru);
            r = mixf(r, 0.80f * g + 0.06f, ru); gg = mixf(gg, 0.55f * g + 0.02f, ru); b = mixf(b, 0.36f * g, ru);
            set3(c + 3 * i, r, gg, b);
        }
}

/* ------------------------------------------------------------------------------------------- TEX_CHECK */
static void gen_check(Work *w) {
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) setg(w->c + 3 * (y * S + x), (((x >> 7) ^ (y >> 7)) & 1) ? 120.0f / 255.0f : 1.0f);
}

/* ------------------------------------------------------------------------------------------- TEX_BRICK */
/* Running bond, 8 bricks x 16 courses: 32 x 16 texels per brick (25 x 12.5 cm), 2 texel mortar. */
static float brick_tone(int bx, int row, unsigned seed) {
    float h = hf(bx, row, seed), t = 0.74f + 0.13f * hf(bx, row, seed + 1);
    if (h < 0.04f) t = 0.62f + 0.05f * hf(bx, row, seed + 2); /* a few darker, burnt bricks */
    else if (h > 0.93f) t = 0.90f;
    return t;
}
static void gen_brick(Work *w) {
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1];
    fbm_fill(n0, 24, 48, 2, 51u);
    fbm_fill(n1, 5, 5, 2, 52u);
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x, row = y >> 4, xo = x + ((row & 1) ? 16 : 0);
            int bx = (xo >> 5) & 7, lx = xo & 31, ly = y & 15;
            float g, wth = (n1[i] - 0.5f) * 0.10f;
            if (lx < 2 || ly < 2) {
                g = 0.95f + (n0[i] - 0.5f) * 0.05f;
                if (ly == 1 && lx >= 2) g -= 0.10f; /* shadow of the brick above */
            } else {
                g = brick_tone(bx, row, 53u) + (n0[i] - 0.5f) * 0.09f;
                if (ly == 15) g += 0.04f;
                if (ly == 2) g -= 0.05f;
                if (lx == 2) g += 0.02f;
                if (lx == 31) g -= 0.04f;
            }
            setg(c + 3 * i, g + wth);
        }
}

/* ------------------------------------------------------------------------------------------- TEX_WOOD */
/* 8 vertical planks of 32 texels; the gaps sit at 16 + 32k. */
static void gen_wood(Work *w) {
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1];
    enum { NK = 7 };
    float kx[NK], ky[NK], kr[NK];
    int kp[NK];
    fbm_fill(n0, 64, 3, 3, 61u);
    fbm_fill(n1, 4, 2, 2, 62u);
    for (int k = 0; k < NK; k++) {
        kp[k] = (int)(hashu(k, 0, 63u) % 8u);
        kx[k] = kp[k] * 32.0f + (hf(k, 1, 63u) - 0.5f) * 12.0f;
        ky[k] = hf(k, 2, 63u) * S;
        kr[k] = 3.5f + 3.0f * hf(k, 3, 63u);
    }
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x, pi = ((x + 16) >> 5) & 7;
            float fx = x + 0.5f, fy = y + 0.5f, lx = (float)((x + 16) & 31) + 0.5f;
            float sp = hf(pi, 0, 64u), tone = 0.86f + 0.10f * (sp - 0.5f) * 2.0f;
            int yo = (int)(sp * 256.0f), xo = pi * 13;
            float joint = 0;
            if (hf(pi, 1, 64u) < 0.55f) { /* this plank is made of two boards: two butt joints */
                float ya = hf(pi, 2, 64u) * S, yb = ya + 80.0f + 90.0f * hf(pi, 3, 64u);
                float da = wrapd(fy - ya), db = wrapd(fy - yb);
                float rel = fy - ya - (float)S * floorf((fy - ya) / (float)S);
                if (rel < yb - ya) { tone += 0.09f * (hf(pi, 4, 64u) - 0.5f) * 2.0f; yo += 91; xo += 7; }
                joint = fmaxf(sstep(1.6f, 0.5f, fabsf(da)), sstep(1.6f, 0.5f, fabsf(db)));
            }
            float gr = lay(n0, x + xo, y + yo), ph = lx / 32.0f * 3.0f + lay(n1, x + xo, y + yo) * 1.1f + sp * 7.0f, core = 0;
            for (int k = 0; k < NK; k++) {
                if (kp[k] != pi) continue;
                float dx = wrapd(fx - kx[k]), dy = wrapd(fy - ky[k]) * 0.55f, d2 = (dx * dx + dy * dy) / (kr[k] * kr[k]);
                if (d2 > 30.0f) continue;
                ph += 1.6f * expf(-d2 * 0.22f);
                core = fmaxf(core, sstep(1.0f, 0.35f, d2));
            }
            float g = tone - 0.065f * (0.5f + 0.5f * sinf(ph * TAU)) - 0.13f * (gr - 0.5f);
            g = mixf(g, 0.47f, core * 0.85f);
            /* nail heads on two rails */
            float nx = fminf(fabsf(lx - 10.0f), fabsf(lx - 24.0f)), ny = fminf(fabsf(fy - 40.0f), fabsf(fy - 216.0f));
            g = mixf(g, 0.36f, sstep(2.6f, 1.4f, sqrtf(nx * nx + ny * ny)));
            g = mixf(g, 0.42f, joint);
            /* gap between planks, soft edges */
            g *= 1.0f - 0.16f * sstep(5.0f, 2.0f, lx) - 0.10f * sstep(29.5f, 32.0f, lx);
            if (lx < 2.0f) g = 0.30f;
            setg(c + 3 * i, g);
        }
}

/* ------------------------------------------------------------------------------------------- TEX_ROCK */
static void gen_rock(Work *w) {
    static const float bnd[7] = {0, 10, 17, 31, 39, 55, 64};
    static const float btone[6] = {0.075f, -0.105f, 0.03f, -0.075f, 0.09f, -0.03f};
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1], *n2 = w->n[2];
    Sites *sa = malloc(2 * sizeof(Sites));
    if (!sa) { for (int i = 0; i < NPIX * 3; i++) c[i] = 0.8f; return; }
    Sites *sb = sa + 1;
    sites_init(sa, 4, 0.72f, 71u); /* a few big planes carry the read at a distance */
    sites_init(sb, 9, 0.76f, 75u); /* small facets, kept subtle */
    fbm_fill(n0, 3, 3, 3, 79u);
    fbm_fill(n1, 8, 8, 2, 80u);
    fbm_fill(n2, 3, 3, 1, 85u);
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x, a2, b2;
            float fx = x + 0.5f, fy = y + 0.5f, ox, oy, ea, eb;
            float wx = fx + (n1[i] - 0.5f) * 5.0f, wy = fy + (lay(n1, x + 97, y + 41) - 0.5f) * 5.0f;
            /* the big facets are also bent by a slow, smooth warp, otherwise the 4 x 4 lattice shows as a quilt */
            float bx = wx + (n2[i] - 0.5f) * 32.0f, by = wy + (lay(n2, x + 111, y + 77) - 0.5f) * 32.0f;
            int a = voro(sa, bx, by, &ox, &oy, &ea, &a2);
            float g = 0.715f + 0.19f * sa->tone[a] + (ox * sa->dx[a] + oy * sa->dy[a]) * 0.0032f;
            int b = voro(sb, wx, wy, &ox, &oy, &eb, &b2);
            g += (sb->tone[b] - 0.5f) * 0.10f + (ox * sb->dx[b] + oy * sb->dy[b]) * 0.0040f;
            /* strata: tilted bands of uneven thickness, period 64 texels along s (slope 1/4 keeps it periodic) */
            float s = fy - fx * 0.25f + (n0[i] - 0.5f) * 40.0f;
            s -= 64.0f * floorf(s / 64.0f);
            int k = 0;
            while (k < 5 && s >= bnd[k + 1]) k++;
            float dn = fminf(s - bnd[k], bnd[k + 1] - s);
            g += btone[k] * sstep(0.0f, 2.5f, dn) - 0.035f * sstep(1.6f, 0.3f, dn);
            g += (n0[i] - 0.5f) * 0.08f;
            /* the small facets only get a soft crease */
            g *= 1.0f - 0.06f * sstep(2.0f, 0.3f, eb);
            /* cracks: chosen per edge of the big facets (so no cell is outlined all round); along the edge the
               crack widens, tapers and stops with the noise instead of being a line of constant width */
            if (ea < 3.2f && hf(a < a2 ? a : a2, a < a2 ? a2 : a, 88u) < 0.42f) {
                float along = sstep(0.34f, 0.60f, lay(n0, x + 31, y + 170)) * sstep(0.22f, 0.50f, lay(n1, x + 57, y + 13));
                g *= 1.0f - 0.34f * along * sstep(0.8f + 2.2f * along, 0.4f, ea);
            }
            if (g > 0.92f) g = 0.92f + (g - 0.92f) * 0.4f; /* soft shoulder instead of clipping to white */
            setg(c + 3 * i, g < 0.46f ? 0.46f : g);
        }
    free(sa);
}

/* ------------------------------------------------------------------------------------------- TEX_ROOF */
/* 8 x 8 scalloped tiles of 32 texels, every other row shifted by half a tile; the rounded edge points down. */
static float roof_tone(int tx, int row) {
    float h = hf(tx & 7, row & 7, 82u), t = 0.80f + 0.17f * hf(tx & 7, row & 7, 81u);
    if (h < 0.09f) t -= 0.16f; /* an older, darker tile here and there */
    return t;
}
static void gen_roof(Work *w) {
    float *c = w->c, *n0 = w->n[0];
    fbm_fill(n0, 7, 7, 3, 83u);
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x, row = y >> 5, off = (row & 1) ? 16 : 0;
            float lx = ((float)((x + off) & 31) + 0.5f - 16.0f) / 16.0f; /* -1..1 across the tile */
            float ly = ((float)(y & 31) + 0.5f) / 32.0f;                 /* 0 at the lower edge of the row */
            float edge = 0.44f * (1.0f - sqrtf(fmaxf(0.0f, 1.0f - lx * lx)));
            float d = (ly - edge) * 32.0f, g; /* texels above the rounded lower edge */
            if (d >= 0) {
                g = roof_tone((x + off) >> 5, row);
                g *= 1.0f - 0.05f * lx;                              /* slight barrel shading */
                g *= 1.0f + 0.07f * sstep(4.0f, 0.5f, d);            /* lit lip */
                g *= 1.0f - 0.30f * sstep(0.62f, 1.05f, ly);         /* shadow of the row above */
                g *= 1.0f - 0.18f * sstep(0.90f, 1.0f, fabsf(lx)) * sstep(0.0f, 6.0f, d); /* joint to the neighbour */
            } else { /* between two scallops: the tile of the row below, in shadow */
                g = roof_tone((x + (off ^ 16)) >> 5, row - 1) * (0.60f - 0.14f * sstep(-3.0f, 0.0f, d));
            }
            setg(c + 3 * i, g * (1.0f + (n0[i] - 0.5f) * 0.14f));
        }
}

/* ------------------------------------------------------------------------------------------- TEX_ASPHALT */
static void gen_asphalt(Work *w) {
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1], *n2 = w->n[2], *m = w->n[3];
    fbm_fill(n0, 4, 4, 3, 91u);
    fbm_fill(n1, 56, 56, 2, 92u);
    fbm_fill(n2, 14, 14, 2, 93u);
    /* repair: a utility trench that runs right across the tile (so tiling gives one continuous strip, not a
       stamped rectangle), wobbly edges, sealed with tar only here and there */
    const float pcy = 92.0f, phy = 22.0f;
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x;
            float g = 0.82f + (n0[i] - 0.5f) * 0.12f + (n1[i] - 0.5f) * 0.055f + (n2[i] - 0.5f) * 0.05f;
            float d = fabsf(y + 0.5f - pcy) - phy + (n2[i] - 0.5f) * 10.0f + (lay(n0, x + 70, y + 128) - 0.5f) * 8.0f;
            float in = sstep(1.0f, -1.0f, d);
            g = mixf(g, 0.775f + (n1[i] - 0.5f) * 0.04f + (n0[i] - 0.5f) * 0.05f, in); /* newer, a bit darker, smoother */
            /* aggregate: stones of 2 x 2 texels, low contrast (fewer in the fresh patch) */
            float h = hf((unsigned)x >> 1, (unsigned)y >> 1, 97u);
            g += (h > 0.90f ? 0.06f : (h < 0.08f ? -0.05f : 0.0f)) * (1.0f - 0.5f * in);
            g *= 1.0f - 0.12f * sstep(2.4f, 0.6f, fabsf(d)) * sstep(0.35f, 0.60f, lay(n0, x + 150, y + 40));
            setg(c + 3 * i, g);
        }
    /* cracks */
    m_clear(m);
    m_crack(m, 20.0f, 200.0f, 0.35f, 30, 1.0f, 94u);
    m_crack(m, 96.0f, 30.0f, 1.9f, 22, 0.9f, 95u);
    m_crack(m, 230.0f, 170.0f, -2.2f, 16, 0.8f, 96u);
    for (int i = 0; i < NPIX; i++) mul3(c + 3 * i, 1.0f - 0.42f * m[i]);
    /* oil stains */
    m_clear(m);
    m_blob(m, 60.0f, 110.0f, 15.0f, 11.0f, n2, 0.45f, 0.7f);
    m_blob(m, 74.0f, 121.0f, 6.0f, 6.0f, n2, 0.4f, 0.7f);
    m_blob(m, 205.0f, 215.0f, 10.0f, 13.0f, n2, 0.5f, 0.7f);
    m_blob(m, 120.0f, 236.0f, 7.0f, 5.0f, n2, 0.4f, 0.8f);
    for (int i = 0; i < NPIX; i++) mul3(c + 3 * i, 1.0f - 0.24f * m[i]);
}

/* ------------------------------------------------------------------------------------------- plaster (shared) */
/* Fills the colour buffer with painted plaster. Uses n[0] (unevenness), n[1] (fine), n[2] (vertical streaks). */
static void plaster_base(Work *w, unsigned seed) {
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1], *n2 = w->n[2];
    fbm_fill(n0, 4, 4, 3, seed);
    fbm_fill(n1, 18, 18, 2, seed + 1);
    fbm_fill(n2, 36, 2, 2, seed + 2);
    for (int i = 0; i < NPIX; i++)
        setg(c + 3 * i, 0.905f + (n0[i] - 0.5f) * 0.085f + (n1[i] - 0.5f) * 0.035f - 0.035f * sstep(0.55f, 0.95f, n2[i]));
}

/* ------------------------------------------------------------------------------------------- TEX_PLASTER */
static void gen_plaster(Work *w) {
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1], *m = w->n[3];
    plaster_base(w, 101u);
    /* damp rising from the bottom in two or three separate patches of different height, each with a faint tide
       line; it fades out towards v = 0 along an uneven edge so the texture still tiles */
    for (int y = 0; y < 100; y++)
        for (int x = 0; x < S; x++) {
            float fy = y + 0.5f, h = 10.0f + 70.0f * lay(n0, x, 40) + 10.0f * lay(n1, x, 9);
            float s = 0.09f * sstep(h, h * 0.35f, fy) + 0.04f * sstep(3.5f, 0.5f, fabsf(fy - h));
            s *= sstep(0.0f, 5.0f + 12.0f * lay(n1, x, y) + 26.0f * lay(n0, x + 160, 220), fy);
            s *= sstep(0.42f, 0.68f, lay(n0, x + 90, 170));
            float *p = c + 3 * (y * S + x);
            p[0] *= 1.0f - s * 0.90f; p[1] *= 1.0f - s; p[2] *= 1.0f - s * 1.22f;
        }
    /* hairline cracks */
    m_clear(m);
    m_crack(m, 118.0f, 168.0f, 0.5f, 22, 0.55f, 104u);
    m_crack(m, 60.0f, 132.0f, -1.9f, 14, 0.55f, 105u);
    m_crack(m, 200.0f, 90.0f, 1.7f, 26, 0.55f, 106u);
    m_crack(m, 30.0f, 230.0f, 2.8f, 10, 0.5f, 107u);
    for (int i = 0; i < NPIX; i++) mul3(c + 3 * i, 1.0f - 0.36f * m[i]);
    /* a ragged strip where the plaster has fallen off: masonry only a little darker than the wall (so it does
       not turn into a dot at a distance), lit from above (shadow under the upper lip) */
    m_clear(m);
    m_blob(m, 72.0f, 160.0f, 20.0f, 13.0f, n1, 0.55f, 0.06f);
    m_blob(m, 92.0f, 151.0f, 22.0f, 15.0f, n1, 0.55f, 0.06f);
    m_blob(m, 111.0f, 141.0f, 17.0f, 12.0f, n1, 0.55f, 0.06f);
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x;
            float *p = c + 3 * i, k = m[i];
            if (k > 0) {
                int row = y / 9, xo = x + ((row & 1) ? 12 : 0), bx = xo / 24, lx = xo % 24, ly = y % 9;
                float g = (lx < 2 || ly < 2) ? 0.86f : 0.68f + 0.12f * hf(bx, row, 108u);
                g += (n1[i] - 0.5f) * 0.08f;
                g *= 1.0f - 0.22f * (1.0f - lay(m, x, y + 4)); /* shadow cast by the plaster edge above */
                mix3(p, g, g * 0.97f, g * 0.93f, k);
            } else if (lay(m, x, y + 2) > 0.5f) {
                mul3(p, 1.05f); /* lit lower lip */
            } else if (lay(m, x, y - 2) > 0.5f || lay(m, x - 2, y) > 0.5f || lay(m, x + 2, y) > 0.5f) {
                mul3(p, 0.94f);
            }
        }
}

/* ------------------------------------------------------------------------------------------- TEX_HOUSE */
/* 4 x 3 m, so 64 texels per metre across and 85.3 up. One window of 1.25 x 1.35 m, sill 0.9 m above v = 0. */
static void gen_house(Work *w) {
    float *c = w->c, *n0 = w->n[0], *m = w->n[3];
    const float X0 = 88.0f, X1 = 168.0f, Y0 = 77.0f, Y1 = 192.0f; /* outer edge of the frame */
    const float FW = 5.0f, FH = 7.0f, TX = 6.0f, TY = 8.0f;       /* frame and plaster trim widths */
    plaster_base(w, 111u);
    m_clear(m);
    m_crack(m, X1 + TX, Y1 + TY, 0.9f, 9, 0.5f, 114u);
    m_crack(m, X0 - TX - 1, Y0 - 12.0f, -2.2f, 7, 0.5f, 115u);
    for (int i = 0; i < NPIX; i++) mul3(c + 3 * i, 1.0f - 0.30f * m[i]);
    for (int y = 30; y < 215; y++)
        for (int x = 70; x < 190; x++) {
            float *p = c + 3 * (y * S + x), fx = x + 0.5f, fy = y + 0.5f;
            /* dirt runs below the ends of the sill */
            if (fy < 68.0f) {
                float dxs = fminf(fabsf(fx - 83.0f), fabsf(fx - 173.0f));
                mul3(p, 1.0f - 0.10f * sstep(3.5f, 0.5f, dxs) * sstep(30.0f, 66.0f, fy));
            }
            /* shadow under the sill */
            if (fy < 68.0f && fy > 50.0f) {
                float k = sstep(50.0f, 68.0f, fy);
                mul3(p, 1.0f - 0.36f * k * sstep(79.0f, 83.0f, fx) * sstep(181.0f, 177.0f, fx));
            }
            /* sill */
            if (fx > 80.0f && fx < 176.0f && fy >= 68.0f && fy < 77.0f) {
                setg(p, fy >= 74.0f ? 1.0f : (fy < 69.0f ? 0.70f : 0.87f));
                continue;
            }
            int in_trim = fx > X0 - TX && fx < X1 + TX && fy >= Y0 && fy < Y1 + TY;
            int in_open = fx > X0 && fx < X1 && fy > Y0 && fy < Y1;
            if (!in_trim) {
                /* thin shadow to the right of the raised trim */
                if (fx >= X1 + TX && fx < X1 + TX + 2.0f && fy >= Y0 && fy < Y1 + TY) mul3(p, 0.88f);
                continue;
            }
            if (!in_open) { /* plaster trim around the opening, a bit lighter than the wall */
                float g = 0.965f + (lay(n0, x, y) - 0.5f) * 0.04f;
                if (fx > X1 + TX - 1.5f) g -= 0.06f;
                if (fx > X0 - 1.5f && fx < X1 + 1.5f && fy < Y1 + 2.0f) g -= 0.10f; /* reveal next to the frame */
                setg(p, g);
                continue;
            }
            float ex = fminf(fx - X0, X1 - fx), ey = fminf(fy - Y0, Y1 - fy);
            float bv = fabsf(fx - 128.0f), bh = fabsf(fy - 150.0f); /* cross bars */
            if (ex < FW || ey < FH || bv < 2.5f || bh < 3.0f) { /* painted frame */
                float g = 0.95f;
                if (ex >= FW && ey >= FH) g = 0.90f; /* cross bars sit a little deeper */
                if (ex < 1.0f || ey < 1.0f) g = 0.74f;
                set3(p, g, g * 0.99f, g * 0.95f);
                continue;
            }
            /* glass: dark, lighter towards the top, one soft diagonal reflection, shadow of the frame */
            float tv = (fy - Y0) / (Y1 - Y0), t2 = tv * tv;
            float k = 0.84f + 0.32f * lay(n0, x * 2, y * 2);
            k += 0.42f * sstep(13.0f, 3.0f, fabsf((fx - X0) + (fy - Y0) * 0.6f - 78.0f));
            k += 0.20f * sstep(7.0f, 2.0f, fabsf((fx - X0) + (fy - Y0) * 0.6f - 104.0f));
            float sh = 1.0f;
            sh *= 1.0f - 0.40f * sstep(7.0f, 0.0f, Y1 - FH - fy);
            sh *= 1.0f - 0.30f * sstep(5.0f, 0.0f, fx - X0 - FW);
            if (fy < 147.0f) sh *= 1.0f - 0.35f * sstep(5.0f, 0.0f, 147.0f - fy);
            if (fx > 130.5f) sh *= 1.0f - 0.30f * sstep(4.0f, 0.0f, fx - 130.5f);
            k *= sh;
            set3(p, mixf(0.13f, 0.27f, t2) * k, mixf(0.17f, 0.35f, t2) * k, mixf(0.23f, 0.46f, t2) * k);
        }
}

/* ------------------------------------------------------------------------------------------- TEX_METAL */
/* 2 x 2 plates of 128 texels, seams at 64 and 192. */
static void gen_metal(Work *w) {
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1], *n2 = w->n[2], *m = w->n[3];
    fbm_fill(n0, 3, 64, 2, 121u);
    fbm_fill(n1, 6, 6, 3, 122u);
    fbm_fill(n2, 28, 28, 2, 123u);
    /* scratches: thin light lines */
    m_clear(m);
    for (int k = 0; k < 18; k++) {
        float x = hf(k, 0, 124u) * S, y = hf(k, 1, 124u) * S, a = hf(k, 2, 124u) * TAU, l = 14.0f + 40.0f * hf(k, 3, 124u);
        m_line(m, x, y, x + cosf(a) * l, y + sinf(a) * l * 0.6f, 0.45f);
    }
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x;
            float lx = (float)((x + 64) & 127) + 0.5f, ly = (float)((y + 64) & 127) + 0.5f;
            float ex = fminf(lx, 128.0f - lx), ey = fminf(ly, 128.0f - ly), dj = fminf(ex, ey);
            float g = 0.875f + 0.06f * (hf(((x + 64) >> 7) & 1, ((y + 64) >> 7) & 1, 125u) - 0.5f) * 2.0f;
            g += (n0[i] - 0.5f) * 0.05f + (n1[i] - 0.5f) * 0.06f + 0.07f * m[i];
            /* rivets: 16 texel pitch, 8 texels in from the seam (same number as the pitch phase, so the two branches
               agree on the corner rivet), lit from the upper left */
            float rx, ry;
            if (ex < ey) { rx = lx < 64.0f ? lx - 8.0f : lx - 120.0f; ry = rep(ly - 8.0f, 16.0f) * (ly - 8.0f - 16.0f * floorf((ly - 8.0f) / 16.0f + 0.5f) < 0 ? -1.0f : 1.0f); }
            else         { ry = ly < 64.0f ? ly - 8.0f : ly - 120.0f; rx = rep(lx - 8.0f, 16.0f) * (lx - 8.0f - 16.0f * floorf((lx - 8.0f) / 16.0f + 0.5f) < 0 ? -1.0f : 1.0f); }
            float dr = sqrtf(rx * rx + ry * ry);
            if (dr < 6.0f) {
                float lit = (ry - rx) * 0.7071f; /* > 0 towards the upper left */
                g *= 1.0f - 0.22f * sstep(5.0f, 3.0f, dr) * sstep(1.0f, -2.5f, lit) * sstep(2.4f, 3.2f, dr); /* cast shadow */
                g = mixf(g, 0.86f + 0.045f * lit, sstep(3.4f, 2.6f, dr));
            }
            /* seam */
            g *= 1.0f - 0.10f * sstep(6.0f, 2.0f, dj);
            g *= 1.0f - 0.45f * sstep(2.4f, 0.8f, dj);
            /* rust blooming from the seams and rivet lines */
            float prox = expf(-dj / 13.0f);
            float ru = sstep(0.60f, 0.86f, n1[i] * 0.62f + prox * 0.52f) * (0.55f + 0.45f * n2[i]);
            float rt = g * (0.82f + 0.30f * n2[i]);
            float *p = c + 3 * i;
            set3(p, mixf(g, rt * 0.80f, ru), mixf(g, rt * 0.52f, ru), mixf(g, rt * 0.33f, ru));
        }
}

/* ------------------------------------------------------------------------------------------- TEX_TILE */
/* 8 x 8 ceramic tiles of 32 texels, grout centred on 16 + 32k. */
static void gen_tile(Work *w) {
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1], *m = w->n[3];
    fbm_fill(n0, 5, 5, 3, 131u);
    fbm_fill(n1, 20, 20, 2, 132u);
    /* cracked tiles: a kinked line from one edge to another, kept inside the tile */
    m_clear(m);
    for (int k = 0; k < 5; k++) {
        int tx = (int)(hashu(k, 0, 133u) % 8u), ty = (int)(hashu(k, 1, 133u) % 8u);
        float ox = tx * 32.0f - 16.0f, oy = ty * 32.0f - 16.0f;
        float a = 5.0f + 22.0f * hf(k, 2, 133u), b = 5.0f + 22.0f * hf(k, 3, 133u), u0 = 2.5f, v0 = a;
        for (int q = 1; q <= 4; q++) { /* 4 slightly kinked segments from one edge to the opposite one */
            float u1 = 2.5f + 27.0f * (float)q / 4.0f, v1 = a + (b - a) * (float)q / 4.0f + (q < 4 ? (hf(k, 10 + q, 133u) - 0.5f) * 6.0f : 0.0f);
            v1 = v1 < 4.0f ? 4.0f : (v1 > 28.0f ? 28.0f : v1);
            if (k & 1) m_line(m, ox + v0, oy + u0, ox + v1, oy + u1, 0.5f);
            else       m_line(m, ox + u0, oy + v0, ox + u1, oy + v1, 0.5f);
            u0 = u1; v0 = v1;
        }
    }
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x, tx = ((x + 16) >> 5) & 7, ty = ((y + 16) >> 5) & 7;
            float lx = (float)((x + 16) & 31) + 0.5f, ly = (float)((y + 16) & 31) + 0.5f, g;
            float dg = fminf(fminf(lx, 32.0f - lx), fminf(ly, 32.0f - ly)); /* distance to the grout centre line */
            float h = hf(tx, ty, 134u);
            g = 0.90f + 0.04f * (hf(tx, ty, 135u) - 0.5f) * 2.0f;
            if (h < 0.03f) g -= 0.09f;                                    /* replaced, darker tile */
            else if (h < 0.12f) g -= 0.08f * sstep(0.35f, 0.7f, n0[i]) + 0.02f; /* stained */
            g += 0.035f * (ly - lx) / 32.0f;                              /* glaze gradient, lit from the upper left */
            g += (n0[i] - 0.5f) * 0.05f;
            if (lx < 3.0f || ly > 29.0f) g += 0.035f;                     /* bevel */
            if (lx > 29.0f || ly < 3.0f) g -= 0.06f;
            g *= 1.0f - 0.45f * m[i];
            float grout = 0.66f + (n1[i] - 0.5f) * 0.08f + (n0[i] - 0.5f) * 0.08f;
            setg(c + 3 * i, mixf(g, grout, sstep(2.0f, 1.0f, dg)));
        }
}

/* ------------------------------------------------------------------------------------------- TEX_SHOJI */
/* 4 x 6 paper panes. Thick frame on the tile border (half on each side), thinner lattice inside. */
static void gen_shoji(Work *w) {
    float *c = w->c, *n0 = w->n[0], *n1 = w->n[1], *n2 = w->n[2];
    const float ph = (float)S / 6.0f;
    fbm_fill(n0, 64, 3, 2, 141u);
    fbm_fill(n1, 7, 7, 3, 142u);
    fbm_fill(n2, 40, 12, 2, 143u);
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x;
            float fx = x + 0.5f, fy = y + 0.5f;
            /* signed distance outside each family of bars (negative = on the bar) */
            float dv = fminf(rep(fx, (float)S) - 6.5f, rep(fx, 64.0f) - 2.5f);
            float dh = fminf(rep(fy, (float)S) - 6.5f, rep(fy, ph) - 2.5f);
            float *p = c + 3 * i;
            if (dv < 0 || dh < 0) { /* wood */
                int horiz = dh < 0 && (dv >= 0 || rep(fy, (float)S) < 6.5f);
                float gr = horiz ? lay(n0, y, x) : n0[i], d = horiz ? dh : dv;
                float g = 0.33f + (gr - 0.5f) * 0.10f;
                g *= 1.0f - 0.22f * sstep(-1.6f, 0.0f, d); /* darker towards the edge of the bar */
                set3(p, g * 1.0f, g * 0.70f, g * 0.46f);
            } else { /* paper: flat warm white, with a thin contact shadow next to the lattice */
                int px = x >> 6, py = (int)(fy / ph);
                float d = fminf(dv, dh);
                float g = 0.955f + 0.03f * (hf(px, py, 144u) - 0.5f) * 2.0f + (n1[i] - 0.5f) * 0.07f + (n2[i] - 0.5f) * 0.035f;
                g *= 0.93f + 0.07f * sstep(0.0f, 4.0f, d);
                if (hf(px, py, 145u) < 0.10f) g *= 0.955f; /* a pane with older paper */
                set3(p, g, g * 0.972f, g * 0.905f);
            }
        }
}

/* ------------------------------------------------------------------------------------------- TEX_FENCE */
/* Chain link: wires along x/32 + y/64 = k and x/32 - y/64 = k, i.e. 8 diamonds across and 4 up, taller than wide.
   Wires are 5 texels thick, which covers about a third of the mesh: well under the 0.5 alpha test, so distant
   mip levels open up cleanly instead of flickering. Rail on the tile border. */
static void gen_fence(Work *w) {
    const float hw = 2.5f, tex = 28.62f; /* tex: texels per unit of s1 / s2, measured across the wire */
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x;
            float fx = x + 0.5f, fy = y + 0.5f, *p = w->c + 3 * i;
            float s1 = fx / 32.0f + fy / 64.0f, s2 = fx / 32.0f - fy / 64.0f;
            float k1 = floorf(s1 + 0.5f), k2 = floorf(s2 + 0.5f);
            float d1 = fabsf(s1 - k1) * tex, d2 = fabsf(s2 - k2) * tex;
            float ry = rep(fy, (float)S);
            setg(p, 0.82f);
            w->a[i] = 0.0f;
            if (ry < 8.0f) { /* rail: a tube, lit from above */
                float t = (fy < 128.0f ? fy : fy - (float)S) / 8.0f; /* -1 bottom .. 1 top */
                setg(p, 0.86f + 0.10f * t - 0.20f * t * t);
                w->a[i] = 1.0f;
            } else if (d1 < hw || d2 < hw) {
                int top1 = (((int)k1 + (int)k2) & 1) != 0; /* which wire passes in front at this crossing */
                int use1 = d1 < hw && (d2 >= hw || top1);
                float d = use1 ? d1 : d2, other = use1 ? d2 : d1, t = d / hw;
                float g = (use1 ? 0.95f : 0.88f) - 0.26f * t * t;
                if ((use1 && !top1) || (!use1 && top1)) g *= 0.74f + 0.26f * sstep(hw, hw + 5.0f, other); /* dips under */
                setg(p, g);
                w->a[i] = 1.0f;
            }
        }
}

/* ------------------------------------------------------------------------------------------- TEX_FOLIAGE */
/* 2 m across, 1 m up: blades are drawn about twice as wide in texels as they look. Tiles in x only. */
static void gen_foliage(Work *w) {
    enum { NB = 46 };
    float bx[NB], bh[NB], bw[NB], bl[NB], bt[NB], by[NB];
    float *n0 = w->n[0];
    const float top = 0.8f * S - 1.0f; /* nothing above this: the top fifth stays transparent */
    fbm_fill(n0, 9, 4, 2, 151u);
    for (int k = 0; k < NB; k++) {
        float h = hf(k, 1, 152u);
        bx[k] = (k * 37 % NB + hf(k, 0, 152u)) * ((float)S / NB); /* shuffled, so depth order is unrelated to x */
        bh[k] = 70.0f + (top - 70.0f) * (1.0f - h * h);
        bw[k] = 7.0f + 5.5f * hf(k, 2, 152u);                      /* half width at the base */
        bl[k] = (hf(k, 3, 152u) - 0.5f) * 56.0f;                   /* sideways lean at the tip */
        bt[k] = 0.88f + 0.12f * hf(k, 4, 152u);                    /* brightness */
        by[k] = hf(k, 5, 152u);                                    /* how yellow */
    }
    for (int y = 0; y < S; y++) {
        float fy = y + 0.5f, rc[NB], rw[NB]; /* centre and half width of every blade on this row */
        int rk[NB], nr = 0;
        for (int k = 0; k < NB; k++) {
            if (fy >= bh[k]) continue;
            float t = fy / bh[k], hwk = bw[k] * (1.0f - 0.80f * t * sqrtf(t)), up = fy - (bh[k] - 2.6f);
            rw[nr] = hwk < 2.6f ? 2.6f : hwk; /* never thinner than 5 texels ... */
            if (up > 0) rw[nr] = fminf(rw[nr], sqrtf(fmaxf(0.0f, 2.6f * 2.6f - up * up))); /* ... but a rounded tip */
            rc[nr] = bx[k] + bl[k] * t * t;
            rk[nr++] = k;
        }
        for (int x = 0; x < S; x++) {
            int i = y * S + x, hit = -1;
            float fx = x + 0.5f, *p = w->c + 3 * i, hu = 0, hwid = 1;
            for (int q = 0; q < nr; q++) {
                float d = fabsf(wrapd(fx - rc[q]));
                if (d < rw[q]) { hit = rk[q]; hu = d; hwid = rw[q]; }
            }
            float base = 26.0f + 16.0f * lay(n0, x, 3); /* solid thatch at the bottom */
            set3(p, 0.85f, 0.90f, 0.80f); /* transparent texels carry the average colour (no dark fringe when filtered) */
            w->a[i] = 0.0f;
            if (hit < 0 && fy >= base) continue;
            float g, yel;
            if (hit >= 0) {
                float e = hu / hwid;
                g = bt[hit] * (1.0f - 0.16f * e * e) * (hu < 1.0f ? 1.04f : 1.0f);
                yel = by[hit];
            } else {
                g = 0.82f + 0.12f * n0[i];
                yel = 0.5f;
            }
            g *= 0.90f + 0.10f * sstep(0.0f, 110.0f, fy);              /* a little darker down in the tuft */
            g *= 0.95f + 0.10f * lay(n0, x, y);
            set3(p, g * (0.93f + 0.05f * yel), g, g * (0.91f - 0.06f * yel)); /* light green-neutral: the tint does the rest */
            w->a[i] = 1.0f;
        }
    }
}

/* ------------------------------------------------------------------------------------------- TEX_BARS */
/* 8 round bars, 8 texels thick, on texels 16..23 of every 32; rails on rows 16..31 and 224..239.
   Everything solid sits on the 8-texel grid, so it stays fully opaque in whole cells of mip levels 1-3 and the
   bars do not thin out, flicker or vanish before the rails do. */
static void gen_bars(Work *w) {
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            int i = y * S + x, bi = x >> 5;
            float fy = y + 0.5f, *p = w->c + 3 * i;
            float dx = (float)(x & 31) + 0.5f - 20.0f;
            float r0 = fy - 24.0f, r1 = fy - 232.0f, r = fabsf(r0) < fabsf(r1) ? r0 : r1;
            setg(p, 0.86f);
            w->a[i] = 0.0f;
            if (fabsf(r) < 8.0f) { /* rail, in front of the bars */
                float t = r / 8.0f;
                setg(p, 0.87f + 0.10f * t - 0.22f * t * t);
                w->a[i] = 1.0f;
            } else if (fabsf(dx) < 4.0f) {
                float t = dx / 4.0f + 0.25f, g = 0.95f - 0.24f * t * t;
                /* faint node rings (reads as bamboo when tinted, as welds otherwise) */
                float ny = rep(fy - 256.0f * hf(bi, 0, 161u), 128.0f);
                g *= 1.0f - 0.14f * sstep(2.5f, 0.5f, ny);
                if (r < 0 && r > -13.0f) g *= 0.84f + 0.16f * sstep(-8.0f, -13.0f, r); /* shadow under a rail */
                setg(p, g);
                w->a[i] = 1.0f;
            }
        }
}

/* ------------------------------------------------------------------------------------------- entry point */
void tex_generate(int id, unsigned char *rgba) {
    if (id <= TEX_WHITE || id >= TEX_COUNT) { memset(rgba, 255, NPIX * 4); return; }
    float *buf = malloc(sizeof(float) * NPIX * 8);
    if (!buf) { memset(rgba, 255, NPIX * 4); return; }
    Work w = {buf, buf + NPIX * 3, {buf + NPIX * 4, buf + NPIX * 5, buf + NPIX * 6, buf + NPIX * 7}};
    switch (id) {
        case TEX_GROUND: gen_ground(&w); break;
        case TEX_WALL: gen_wall(&w); break;
        case TEX_CONCRETE: gen_concrete(&w); break;
        case TEX_CORR: gen_corr(&w); break;
        case TEX_CHECK: gen_check(&w); break;
        case TEX_BRICK: gen_brick(&w); break;
        case TEX_WOOD: gen_wood(&w); break;
        case TEX_ROCK: gen_rock(&w); break;
        case TEX_ROOF: gen_roof(&w); break;
        case TEX_ASPHALT: gen_asphalt(&w); break;
        case TEX_PLASTER: gen_plaster(&w); break;
        case TEX_HOUSE: gen_house(&w); break;
        case TEX_METAL: gen_metal(&w); break;
        case TEX_TILE: gen_tile(&w); break;
        case TEX_SHOJI: gen_shoji(&w); break;
        case TEX_FENCE: gen_fence(&w); break;
        case TEX_FOLIAGE: gen_foliage(&w); break;
        case TEX_BARS: gen_bars(&w); break;
        default: for (int i = 0; i < NPIX * 3; i++) w.c[i] = 1.0f; break;
    }
    for (int i = 0; i < NPIX; i++) {
        const float *p = w.c + 3 * i;
        for (int k = 0; k < 3; k++) {
            float v = p[k] * 255.0f + 0.5f;
            rgba[4 * i + k] = (unsigned char)(v < 0 ? 0 : (v > 255.0f ? 255.0f : v));
        }
        rgba[4 * i + 3] = (id < TEX_FIRST_CUTOUT || w.a[i] > 0.5f) ? 255 : 0;
    }
    free(buf);
}
