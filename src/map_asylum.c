// map_asylum.c - "Asylum", at night: an abandoned Victorian asylum on a flat hilltop (y = PH over x -262..282,
// z -252..172). The main block (x -100..100, z -52..-36) has a carriage arch under the clock tower and a
// ground-floor corridor through doorways from end to end; behind it a courtyard with a dead fountain, closed by
// the east wing, a cloister range with an open arcade, and the collapsed west wing (a broken floor to dive through).
// Around it: a chapel with a bell tower and a graveyard, a water tower, a boiler-house chimney, an iron fence and
// gate, an avenue of dead trees. Below the hill a dirt road winds through a dead forest past a misty pond.
#include "world.h"

#define DEG 0.01745329252f
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define DET F_DETAIL
#define PH 24.0f                       // the hilltop

#define BRICK 0xa47462
#define BRICK2 0x8e6656
#define STONE 0xccc4b2
#define SLATE 0x555b68
#define PLAST 0xaaa498
#define SLABC 0x8e887e
#define IRON 0x767a82
#define BARK 0x958d82
#define LAMPC 0xffd890

// ----------------------------------------------------------------------------- gates, tracks, spawns
#define FR(x, z, yaw, w, h) {x, z, yaw, (h) * 0.5f + 0.45f, w, h, GATE_FRAME, 0, 0, 0}
#define HO(x, z, yaw, cy, w, h) {x, z, yaw, cy, w, h, GATE_HOOP, 0, 0, 0}
#define HOA(x, z, yaw, ay, w, h) {x, z, yaw, (ay) - PH, w, h, GATE_HOOP, 1, 0, 0}     // absolute height (refers to the hilltop)
#define WI(x, z, yaw, cy, w, h) {x, z, yaw, cy, w, h, GATE_WINDOW, 0, 0, 0}
#define DV(x, z, yaw, cy, w, h) {x, z, yaw, cy, w, h, GATE_DIVE, 0, 0, 0}
#define PD(x, z, yaw, cy, w, h) {x, z, yaw, cy, w, h, GATE_PAD, 0, 0, 0}
// the openings of the buildings
#define WG(x, z, yaw) WI(x, z, yaw, 3.6f, 4.6f, 4.0f)          // ground-floor window (5 x 4.4 m)
#define WU(x, z, yaw) WI(x, z, yaw, 10.4f, 4.6f, 3.3f)         // upper-floor window (5 x 3.6 m)
#define WD(x, z, yaw) WI(x, z, yaw, 2.5f, 4.4f, 4.4f)          // doorway (5 x 5 m)
#define WA(x, z, yaw) WI(x, z, yaw, 3.0f, 5.2f, 5.2f)          // cloister arcade (6 x 6 m)
#define WB(x, z, yaw) WI(x, z, yaw, 3.5f, 3.6f, 3.4f)          // cloister back window (4 x 4 m)
#define ARCH(yaw) WI(0, -44, yaw, 3.2f, 7.0f, 5.8f)            // the carriage arch under the clock tower
#define BELFRY(yaw) WI(0, -44, yaw, 39.5f, 6.6f, 5.6f)
#define CBELL(yaw) WI(136, 28, yaw, 28.8f, 4.4f, 4.0f)         // chapel belfry
#define CEAST(yaw) WI(180, 28, yaw, 6.0f, 4.6f, 5.6f)          // chapel: the broken east window
#define CDOOR(yaw) WI(132, 28, yaw, 3.1f, 3.6f, 5.4f)          // chapel: the tower door
#define GGATE WI(0, 150, 0, 3.2f, 9.0f, 6.0f)                  // the gate of the grounds
#define WTOWER WI(-110, -175, 90, 5.6f, 9.0f, 9.0f)            // between the legs of the water tower
#define SLABHOLE(yaw) DV(-72, -76, yaw, 7.2f, 6.0f, 6.0f)      // the hole in the west wing's floor

static const Track TRACKS[] = {
    { "Midnight Circuit", "Medium. Arch, arcade, water tower, palm house. 2 laps.", 2, 1, 0, 140, 0, 10, {
        FR(0, 92, 0, 4.8f, 3.6f), ARCH(0), FR(-25, -84, 0, 4.8f, 3.6f), WA(-44, -118, 0), WB(-44, -132, 0),
        HO(-110, -175, 90, 6.0f, 5.5f, 4.5f), FR(-163, -106, 180, 4.8f, 3.6f), FR(-163, -22, 180, 4.8f, 3.6f),
        FR(-115, 85, -130, 4.8f, 3.6f), FR(-45, 122, -90, 4.8f, 3.6f) } },
};
// Campaign gates are never smaller than 12 x 8 m (pads 12 x 12): the building openings are too small for that, so
// the levels fly round, over and beside the buildings instead. Frames stand 1.5 m clear of the ground.
#define FB(x, z, yaw) {x, z, yaw, 5.5f, 12, 8, GATE_FRAME, 0, 0, 0}
#define HB(x, z, yaw, cy) HO(x, z, yaw, cy, 12, 8)
#define HBA(x, z, yaw, ay) HOA(x, z, yaw, ay, 12, 8)
#define PB(x, z, yaw, cy) PD(x, z, yaw, cy, 12, 12)
static const Track LEVELS[] = {
    { "Midnight Bell", "Leap from the clock tower belfry, down the avenue, over the gates to the misty pond.", 1, 0, 0, -44, 180, 10, {
        HB(0, -8, -180, 36), HB(0, 34, -180, 16), HB(0, 82, -180, 9), HB(0, 150, 175, 13), HB(-10, 212, 170, 10),
        HB(-20, 266, -175, 10), HB(5, 335, -143, 9), HBA(72, 384, -127, 5), HBA(116, 418, -128, 4.5f), HB(160, 452, -128, 8) },
      38 },
    { "Chapel Bells", "Out of the chapel belfry, along the roof, a lap of the graveyard, up past the spire.", 1, 0, 136, 28, -90, 10, {
        HB(160, 28, -90, 26), HB(212, 28, -143, 14), HB(200, 70, 166, 7), HB(192, 110, -161, 7), HB(208, 124, -85, 7),
        HB(228, 100, -10, 8), HB(195, 8, 52, 15), HB(150, 4, 92, 28), HB(100, 12, 110, 18), FB(55, 40, 122) },
      28.5f },
    { "The Courtyard", "Off the east wing chimney, round the dead fountain, over the cloister roof.", 1, 0, 72, -120, 130, 9, {
        HB(38, -92, 101, 12), HB(0, -104, 102, 7), HB(-21, -85, -180, 7), HB(0, -66, -91, 7), HB(22, -85, -16, 8),
        HB(10, -125, 40, 20), HB(-40, -150, 114, 12), HB(-48, -120, -175, 17), FB(-30, -80, -156) },
      24.5f },
    { "Smoke and Iron", "Dive off the boiler chimney, spiral up the water tower, skim the palm house ridge.", 1, 0, 75, -195, 90, 10, {
        PB(50, -195, 90, 36), HB(20, -180, 111, 11), HB(-50, -160, 101, 12), HB(-110, -153, 71, 18), HB(-132, -175, 0, 25),
        HB(-110, -197, -90, 32), HB(-88, -175, 179, 36), HB(-140, -128, 145, 14), HB(-163, -70, 170, 20), FB(-160, 20, -178) },
      48 },
    { "Clockwork", "From the ruined ward, through the courtyard and spiral up round the clock faces.", 1, 0, -72, -62, -15, 12, {
        HB(-58, -106, -40, 9), HB(-20, -126, -89, 20), HB(25, -104, -157, 9), HB(15, -72, 136, 14), HB(-2, -66, 90, 22),
        HB(-20, -44, 180, 27), HB(0, -22, -90, 29), HB(22, -44, 0, 32), HB(0, -66, 90, 35), HB(-24, -44, 180, 38),
        HB(0, -10, 180, 24), FB(0, 40, -180) },
      9 },
    { "Lights Out", "The whole asylum in one flowing line, from the belfry to the gates. Finale.", 1, 0, 0, -44, 0, 20, {
        HB(0, -76, 22, 34), HB(-25, -102, 81, 12), PB(-72, -76, 119, 16), HB(-118, -84, 43, 9), HB(-128, -175, -16, 16),
        HB(-110, -198, -90, 28), HB(-88, -170, -124, 20), HB(-20, -150, -85, 10), HB(30, -175, -73, 14), HB(68, -180, -116, 32),
        HB(95, -135, -179, 25), HB(72, -92, -171, 27), HB(115, -50, -137, 12), HB(150, -8, -154, 22), HB(158, 28, -137, 26),
        HB(200, 40, -164, 10), HB(160, 85, 117, 8), HB(100, 90, 104, 10), HB(30, 120, 124, 9), HB(0, 150, 135, 13) },
      38 },
};
static const Pad PADS[] = { {-150, 510, 7, 7, 0, 12} };
static const Spawn SPAWNS[] = {
    { "Asylum gate", 0, 0, 140, 0 },
    { "Courtyard", -40, 0, -70, -90 },
    { "Chapel", 118, 0, 28, -90 },
    { "Clock tower", 0, 36.3f, -44, 180 },
    { "Dead wood road", -150, 0, 510, -100 },
    { "Water tower", -140, 0, -175, -90 },
};

// ----------------------------------------------------------------------------- terrain
static float sstep(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
static void mix(float *c, float r, float g, float b, float t) { c[0] += (r - c[0]) * t; c[1] += (g - c[1]) * t; c[2] += (b - c[2]) * t; }
static float seg_dist(float x, float z, float ax, float az, float qx, float qz) {
    float dx = qx - ax, dz = qz - az, t = ((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz + 1e-6f);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return hypotf(x - ax - dx * t, z - az - dz * t);
}
static float plat_d(float x, float z) {                // distance outside the flat hilltop
    float dx = fmaxf(fmaxf(-262 - x, x - 282), 0), dz = fmaxf(fmaxf(-252 - z, z - 172), 0);
    return sqrtf(dx * dx + dz * dz);
}
#define POND_X 108.0f
#define POND_Z 400.0f
static float pond_r(float x, float z) { return hypotf((x - POND_X) / 45.0f, (z - POND_Z) / 60.0f); }
static const float ROAD[][2] = { {0, 150}, {0, 195}, {-18, 240}, {-22, 290}, {4, 340}, {40, 380}, {48, 430}, {20, 475}, {-30, 505},
                                 {-90, 520}, {-150, 510}, {-230, 480}, {-330, 440}, {-440, 430} };
static float road_d(float x, float z) {
    float d = 1e9f;
    for (int i = 0; i + 1 < COUNT(ROAD); i++) d = fminf(d, seg_dist(x, z, ROAD[i][0], ROAD[i][1], ROAD[i + 1][0], ROAD[i + 1][1]));
    return d;
}
static float height(float x, float z) {
    float d = plat_d(x, z), h = PH;
    if (d > 0) {
        float s = sstep(d / 170.0f);
        h = PH - (PH - 5.0f) * s;
        h += (fbm(x / 190.0f + 3.1f, z / 190.0f + 7.7f, 3) - 0.5f) * 6.0f * s;
        h += 1.6f * (vnoise(x / 37.0f + 1.3f, z / 37.0f + 2.9f) - 0.5f) * s;
        float e = fmaxf(fabsf(x), fabsf(z));
        float pass = 0.12f + 0.88f * sstep((road_d(x, z) - 14.0f) / 80.0f);     // the road keeps to a gentle pass
        h += 90.0f * sstep((e - 440.0f) / 280.0f) * (0.45f + 0.8f * fbm(x / 260.0f + 9.0f, z / 260.0f + 1.0f, 3)) * pass;
    }
    float r = pond_r(x, z);
    if (r < 1.25f) h += (-2.4f - h) * sstep((1.25f - r) / 0.45f);
    return h;
}
static void ground_rgb(float x, float z, float h, float ny, float *c) {
    float a = vnoise(x * 0.011f, z * 0.011f), b = vnoise(x * 0.05f + 31, z * 0.05f + 17);
    float k = 0.85f + 0.25f * a + 0.12f * b;
    c[0] = 0.44f * k; c[1] = 0.44f * k; c[2] = 0.33f * k;                    // dead grass
    mix(c, 0.30f, 0.34f, 0.25f, 0.5f * sstep((vnoise(x * 0.02f + 7, z * 0.02f + 3) - 0.55f) / 0.2f));
    float d = plat_d(x, z);
    mix(c, 0.36f * k, 0.30f * k, 0.23f * k, sstep((d - 6.0f) / 50.0f));     // forest floor: dead leaves
    if (x > 112 && x < 238 && z > 43 && z < 131) mix(c, 0.27f, 0.31f, 0.24f, 0.7f);   // the graveyard
    mix(c, 0.46f, 0.44f, 0.40f, sstep((0.86f - ny) / 0.12f));                // steep: rock
    mix(c, 0.24f, 0.25f, 0.22f, sstep((1.4f - h) / 1.6f));                   // the pond's muddy banks
}

// ----------------------------------------------------------------------------- building blocks
typedef __typeof__(((World *)0)->org) Org;
static Org sub(World *w, float lx, float lz, float yaw) {
    Org o = w->org;
    world_at(w, o.x + lx * o.cs + lz * o.sn, o.z - lx * o.sn + lz * o.cs, o.yaw + yaw);
    return o;
}
static void bx(World *w, float x, float z, float hx, float hz, float y0, float y1, float yaw, unsigned rgb, int tex, int flags) {
    add_box(w, x, (y0 + y1) * 0.5f, z, hx, (y1 - y0) * 0.5f, hz, yaw, rgb, tex, 0, 0, flags);
}
// A wall with openings. Along x (alongz = 0) or z, from s0 to s1, centred on c, from y0 to y1. Openings sorted
// along the wall; lit ones get a glowing pane (1: a lit window, 2..5: stained glass).
typedef struct { float a, b, lo, hi; int lit; } Hole;
static void seg(World *w, int alongz, float s0, float s1, float c, float th, float y0, float y1, unsigned col, int tex) {
    float m = (s0 + s1) * 0.5f, hl = (s1 - s0) * 0.5f;
    if (alongz) bx(w, c, m, th * 0.5f, hl, y0, y1, 0, col, tex, F_COL);
    else bx(w, m, c, hl, th * 0.5f, y0, y1, 0, col, tex, F_COL);
}
static void pane(World *w, int alongz, float s0, float s1, float c, float y0, float y1, int kind) {
    static const unsigned K[6] = { 0, 0xe8c878, 0xb83838, 0x3c5cc0, 0xc89a38, 0x3c9a5c };
    V3 a, b, cc, d;
    if (alongz) { a = v3(c, y0, s0); b = v3(c, y0, s1); cc = v3(c, y1, s1); d = v3(c, y1, s0); }
    else { a = v3(s0, y0, c); b = v3(s1, y0, c); cc = v3(s1, y1, c); d = v3(s0, y1, c); }
    add_quad(w, a, b, cc, d, K[kind], TEX_SHOJI, (s1 - s0) * 0.5f, (y1 - y0) * 0.5f, 1, F_GLOW);
}
static void wall(World *w, int alongz, float s0, float s1, float c, float th, float y0, float y1, const Hole *h, int n, unsigned col, int tex) {
    float s = s0;
    for (int i = 0; i <= n; i++) {
        float a = i < n ? h[i].a : s1;
        if (a > s + 0.01f) seg(w, alongz, s, a, c, th, y0, y1, col, tex);
        if (i == n) break;
        if (h[i].lo > y0 + 0.01f) seg(w, alongz, h[i].a, h[i].b, c, th, y0, h[i].lo, col, tex);
        if (h[i].hi < y1 - 0.01f) seg(w, alongz, h[i].a, h[i].b, c, th, h[i].hi, y1, col, tex);
        if (h[i].lit) pane(w, alongz, h[i].a, h[i].b, c, h[i].lo, h[i].hi, h[i].lit);
        s = h[i].b;
    }
}
// a tapering three-sided spar from a (radius ra) to b (radius rb, 0 = a point): branches, leaning trunks
static void spar_t(World *w, V3 a, V3 b, float ra, float rb, unsigned rgb, int tex, int flags) {
    V3 d = v3norm(v3sub(b, a)), t = fabsf(d.y) < 0.9f ? v3(0, 1, 0) : v3(1, 0, 0);
    V3 p = v3norm(v3cross(d, t)), q = v3cross(d, p), va[3], vb[3];
    for (int k = 0; k < 3; k++) {
        float an = k * 2.0944f;
        V3 o = v3add(v3mul(p, cosf(an)), v3mul(q, sinf(an)));
        va[k] = v3add(a, v3mul(o, ra)); vb[k] = v3add(b, v3mul(o, rb));
    }
    float len = v3len(v3sub(b, a));
    for (int k = 0; k < 3; k++) {
        int k1 = (k + 1) % 3;
        V3 A = va[k], B = va[k1], C = vb[k1], D = vb[k];
        V3 n = v3cross(v3sub(B, A), v3sub(C, A));
        if (v3dot(n, v3sub(v3mul(v3add(A, B), 0.5f), a)) < 0) { V3 s = A; A = B; B = s; s = C; C = D; D = s; }
        add_quad(w, A, B, C, D, rgb, tex, 0.5f, len * 0.5f, 0, flags);
    }
}
static void spar(World *w, V3 a, V3 b, float ra, float rb, unsigned rgb, int flags) { spar_t(w, a, b, ra, rb, rgb, TEX_WOOD, flags); }
static void colline(World *w, V3 a, V3 b, float r) {         // a collision box along a -> b
    V3 m = v3mul(v3add(a, b), 0.5f), d = v3sub(b, a);
    float hl = hypotf(d.x, d.z);
    add_colp(w, m.x, m.y, m.z, r, r, v3len(d) * 0.5f, atan2f(d.x, d.z) / DEG, atan2f(d.y, hl) / DEG);
}
// A dead tree: a tapering trunk, bare limbs reaching up and out (kinked), twigs near the camera.
// bias_w > 0 turns the limbs towards azimuth bias_a (radians, 0 = +x, pi/2 = +z).
static void deadtree(World *w, float x, float z, float h, int twigs, float bias_a, float bias_w) {
    Org o = w->org;
    world_at(w, x, z, 0);
    float r = 0.22f + h * 0.022f, top = h * 0.82f;
    unsigned bark = shade(BARK, wrr(0.78f, 1.08f));
    int fl = h > 11 ? 0 : DET;
    add_cyl(w, 0, -0.6f, 0, r, top, 0, 5, bark, TEX_WOOD, fl);
    add_col(w, 0, h * 0.24f, 0, r * 0.75f, h * 0.24f, r * 0.75f, 0);
    int n = 3 + (int)(wrnd() * 1.99f) + (h > 18);
    float a0 = wrr(0, 6.28f);
    for (int i = 0; i < n; i++) {
        float a = a0 + i * 6.2832f / n + wrr(-0.4f, 0.4f);
        if (bias_w > 0) { float da = remainderf(bias_a - a, 6.2832f); a += da * bias_w; }
        float hs = h * wrr(0.36f, 0.6f), rs = r * (1 - hs / top) * 0.95f + 0.05f;
        float el = wrr(0.5f, 1.0f), L = h * wrr(0.30f, 0.46f);
        V3 s = v3(0, hs, 0), dir = v3(cosf(a) * cosf(el), sinf(el), sinf(a) * cosf(el));
        V3 m = v3add(s, v3mul(dir, L * 0.55f));
        float a2 = a + wrr(-0.5f, 0.5f), el2 = fminf(el + wrr(-0.1f, 0.4f), 1.3f);
        V3 dir2 = v3(cosf(a2) * cosf(el2), sinf(el2), sinf(a2) * cosf(el2));
        V3 e = v3add(m, v3mul(dir2, L * 0.5f));
        if (!twigs) { spar(w, s, e, rs, 0, bark, fl); continue; }     // far woods: one straight spar per limb
        spar(w, s, m, rs, rs * 0.55f, bark, fl);
        spar(w, m, e, rs * 0.55f, 0, bark, fl);
        if (twigs)
            for (int k = 0; k < 2; k++) {
                V3 ts = k ? m : v3add(s, v3mul(dir, L * 0.3f));
                float a3 = a + (k ? 0.9f : -0.9f) + wrr(-0.3f, 0.3f), el3 = el2 + wrr(-0.2f, 0.3f);
                V3 e3 = v3add(ts, v3mul(v3(cosf(a3) * cosf(el3), sinf(el3), sinf(a3) * cosf(el3)), L * wrr(0.25f, 0.4f)));
                spar(w, ts, e3, rs * 0.35f, 0, bark, DET);
            }
    }
    w->org = o;
}
static void snag(World *w, float x, float z, float h) {        // a dead conifer: a bare spike with two stubs
    Org o = w->org;
    world_at(w, x, z, 0);
    unsigned bark = shade(0x7e776e, wrr(0.8f, 1.1f));
    add_cyl(w, 0, -0.6f, 0, 0.3f + h * 0.012f, h, 0, 5, bark, TEX_WOOD, 0);
    add_col(w, 0, h * 0.3f, 0, 0.3f, h * 0.3f, 0.3f, 0);
    float a = wrr(0, 6.28f);
    spar(w, v3(0, h * 0.55f, 0), v3(cosf(a) * h * 0.18f, h * 0.68f, sinf(a) * h * 0.18f), 0.15f, 0, bark, DET);
    w->org = o;
}
static void lamp(World *w, float x, float z, float h) {        // a lamp post with a dim lantern
    bx(w, x, z, 0.08f, 0.08f, 0, h, 0, 0x3a3c40, TEX_METAL, DET | F_COL | F_NOAO);
    bx(w, x, z, 0.22f, 0.22f, h, h + 0.5f, 0, LAMPC, TEX_WHITE, DET | F_GLOW);
    add_cyl(w, x, h + 0.5f, z, 0.34f, h + 0.85f, 0, 4, 0x2a2c30, TEX_WHITE, DET);
}
static void lantern(World *w, float x, float y, float z) { bx(w, x, z, 0.18f, 0.18f, y, y + 0.42f, 0, LAMPC, TEX_WHITE, DET | F_GLOW); }

// Every level and track flies along these lines: procedural clutter keeps clear of them.
static int near_path(float x, float z, float r) {
    for (int t = 0; t < COUNT(TRACKS) + COUNT(LEVELS); t++) {
        const Track *T = t < COUNT(TRACKS) ? &TRACKS[t] : &LEVELS[t - COUNT(TRACKS)];
        float px = T->sx, pz = T->sz;
        for (int i = 0; i < T->n + (T->loop ? 1 : 0); i++) {
            const Gate *g = &T->g[i % T->n];
            if (seg_dist(x, z, px, pz, g->x, g->z) < r) return 1;
            px = g->x; pz = g->z;
        }
    }
    return 0;
}
static const float BUILT[][4] = {      // x0, x1, z0, z1: keep trees off these
    {-106, 106, -58, -30}, {-86, 86, -138, -50}, {124, 188, 14, 42}, {110, 240, 41, 133}, {-124, -96, -189, -161},
    {102, 140, -212, -186}, {68, 82, -202, -188}, {-14, 14, -40, 160}, {-20, 20, -32, 4}, {-8, 136, 4, 34}, {-176, -150, -110, -18},
};
static int built(float x, float z) {
    for (int i = 0; i < COUNT(BUILT); i++) if (x > BUILT[i][0] && x < BUILT[i][1] && z > BUILT[i][2] && z < BUILT[i][3]) return 1;
    return 0;
}

// ----------------------------------------------------------------------------- the main block and the clock tower
static void clockface(World *w, float x, float y, float z, float yaw) {     // faces local +z
    Org o = sub(w, x, z, yaw);
    const float r = 3.2f, k = r * 0.414f;
    add_quad(w, v3(-k, y - r, 0), v3(k, y - r, 0), v3(k, y + r, 0), v3(-k, y + r, 0), 0xe8dcb0, TEX_WHITE, 1, 1, 0, F_GLOW);
    add_quad(w, v3(-r, y - k, 0), v3(-k, y - r, 0), v3(-k, y + r, 0), v3(-r, y + k, 0), 0xe8dcb0, TEX_WHITE, 1, 1, 0, F_GLOW);
    add_quad(w, v3(k, y - r, 0), v3(r, y - k, 0), v3(r, y + k, 0), v3(k, y + r, 0), 0xe8dcb0, TEX_WHITE, 1, 1, 0, F_GLOW);
    static const float HAND[2][3] = { {-0.9f, 2.0f, 0.16f}, {2.4f, 2.8f, 0.10f} };    // angle, length, width: 10 to 3
    for (int i = 0; i < 2; i++) {
        float a = HAND[i][0], L = HAND[i][1], wd = HAND[i][2], dx = sinf(a), dy = cosf(a), px = cosf(a), py = -sinf(a);
        add_quad(w, v3(-px * wd, y - py * wd, 0.05f), v3(px * wd, y + py * wd, 0.05f), v3(dx * L + px * wd * 0.4f, y + dy * L + py * wd * 0.4f, 0.05f),
                 v3(dx * L - px * wd * 0.4f, y + dy * L - py * wd * 0.4f, 0.05f), 0x1a1a1c, TEX_WHITE, 1, 1, 0, DET);
    }
    w->org = o;
}
static void main_block(World *w) {
    Hole h[24];
    int n;
    wseed(4200);
    for (int face = 0; face < 2; face++) {                    // 0: south facade (z -36), 1: north (z -52)
        float z = face ? -52.0f : -36.0f;
        n = 0;
        for (int i = -9; i <= 9; i++) {
            if (face && (i == 8 || i == -8)) continue;          // the wing walls meet the facade here
            if (i == 0) h[n++] = (Hole){-4, 4, 0, 6.4f, 0};
            else h[n++] = (Hole){i * 10 - 2.5f, i * 10 + 2.5f, 1.4f, 5.8f, 0};
        }
        wall(w, 0, -100.3f, 100.3f, z, 0.6f, 0, 7.2f, h, n, BRICK, TEX_BRICK);
        n = 0;
        for (int i = -9; i <= 9; i++) {
            if (!i || (face && (i == 8 || i == -8))) continue;
            int lit = face ? (i == -3 || i == 6) : (i == -7 || i == 4);
            h[n++] = (Hole){i * 10 - 2.5f, i * 10 + 2.5f, 8.6f, 12.2f, lit};
        }
        wall(w, 0, -100.3f, 100.3f, z, 0.6f, 7.2f, 13.4f, h, n, BRICK, TEX_BRICK);
        float zo = face ? z - 0.15f : z + 0.15f;
        bx(w, 0, zo, 100.6f, 0.5f, 13.2f, 13.75f, 0, STONE, TEX_CONCRETE, F_NOAO);     // cornice
        bx(w, 0, zo, 100.5f, 0.42f, 6.95f, 7.35f, 0, STONE, TEX_CONCRETE, F_NOAO);     // string course
    }
    for (int s = -1; s <= 1; s += 2) {                        // end walls: a door and a window
        Hole d = {-46.5f, -41.5f, 0, 5.2f, 0}, u = {-46.5f, -41.5f, 8.6f, 12.2f, 0};
        wall(w, 1, -51.7f, -36.3f, s * 100.0f, 0.6f, 0, 7.2f, &d, 1, BRICK, TEX_BRICK);
        wall(w, 1, -51.7f, -36.3f, s * 100.0f, 0.6f, 7.2f, 13.4f, &u, 1, BRICK, TEX_BRICK);
        bx(w, s * 100.15f, -44, 0.5f, 8.6f, 13.2f, 13.75f, 0, STONE, TEX_CONCRETE, F_NOAO);
        bx(w, s * 100.0f, -44, 0.9f, 8.9f, 0, 0.7f, 0, STONE, TEX_CONCRETE, DET | F_NOAO);   // threshold
        add_roof(w, s * 53.0f, 13.4f, -44, 47.2f, 8.7f, 6.5f, 0, SLATE, TEX_ROOF, F_COL);
        for (int k = 0; k < 2; k++) bx(w, s * (k ? 80.0f : 30.0f), -44, 0.9f, 1.8f, 15.5f, 22.5f, 0, BRICK2, TEX_BRICK, F_COL);   // chimneys
    }
    // inside: the floor between the storeys, ward partitions with doorways down the middle (the corridor run)
    bx(w, 0, -44, 99.7f, 7.7f, 7.0f, 7.4f, 0, SLABC, TEX_CONCRETE, F_COL);
    bx(w, 0, -44, 99.7f, 7.7f, 13.25f, 13.45f, 0, PLAST, TEX_PLASTER, F_COL);     // the upper ceiling (roofs are seen from outside only)
    static const float CW[] = {-85, -55, -25, -4.3f, 4.3f, 25, 55, 85};
    for (int i = 0; i < COUNT(CW); i++) {
        Hole d = {-46.5f, -41.5f, 0, 5.0f, 0};
        wall(w, 1, -51.7f, -36.3f, CW[i], 0.4f, 0, 7.0f, &d, 1, PLAST, TEX_PLASTER);
    }
    for (int i = -9; i < 9; i++) {                            // iron beds along the walls of the wards
        float x = i * 10 + 5.0f;
        if (fabsf(x) < 7) continue;
        int skip = 0;
        for (int k = 0; k < COUNT(CW); k++) if (fabsf(x - CW[k]) < 2) skip = 1;
        if (skip) continue;
        for (int s = 0; s < 2; s++) {
            if (wrnd() < 0.25f) continue;
            float zw = s ? -51.7f : -36.3f, zc = zw + (s ? 1.05f : -1.05f), yaw = wrnd() < 0.2f ? wrr(-40, 40) : 0;
            bx(w, x, zc, 0.48f, 1.0f, 0.3f, 0.72f, yaw, 0xb4b0a6, TEX_WHITE, DET | F_COL);
            bx(w, x, zw + (s ? 0.08f : -0.08f), 0.5f, 0.04f, 0.1f, 1.25f, 0, IRON, TEX_METAL, DET | F_NOAO);
        }
    }
    // the carriage arch: stone surround, lanterns
    for (int face = 0; face < 2; face++) {
        float z = face ? -52.45f : -35.55f;
        for (int s = -1; s <= 1; s += 2) bx(w, s * 4.6f, z, 0.6f, 0.2f, 0, 7.0f, 0, STONE, TEX_CONCRETE, F_COL);
        bx(w, 0, z, 5.2f, 0.2f, 6.4f, 7.0f, 0, STONE, TEX_CONCRETE, F_NOAO);
        for (int s = -1; s <= 1; s += 2) lantern(w, s * 5.6f, 4.6f, face ? -52.8f : -35.2f);
    }
    // the clock tower: brick shaft, clock faces, an open belfry, a slate spire
    bx(w, 0, -44, 6, 6, 7.4f, 36, 0, BRICK, TEX_BRICK, F_COL);
    bx(w, 0, -44, 6.3f, 6.3f, 19.4f, 20.0f, 0, STONE, TEX_CONCRETE, F_NOAO);
    bx(w, 0, -44, 6.35f, 6.35f, 35.4f, 36.2f, 0, STONE, TEX_CONCRETE, F_NOAO);
    clockface(w, 0, 29, -37.95f, 0); clockface(w, 0, 29, -50.05f, 180); clockface(w, 6.05f, 29, -44, 90); clockface(w, -6.05f, 29, -44, -90);
    for (int i = 0; i < 4; i++) bx(w, (i & 1 ? 5.0f : -5.0f), -44 + (i & 2 ? 5.0f : -5.0f), 1, 1, 36.2f, 43, 0, BRICK, TEX_BRICK, F_COL);
    for (int s = -1; s <= 1; s += 2) { bx(w, 0, -44 + s * 5.0f, 4, 1, 42.4f, 43, 0, BRICK, TEX_BRICK, F_COL); bx(w, s * 5.0f, -44, 1, 4, 42.4f, 43, 0, BRICK, TEX_BRICK, F_COL); }
    bx(w, 0, -44, 6.4f, 6.4f, 43, 44.2f, 0, STONE, TEX_CONCRETE, F_COL);
    Org o = sub(w, 0, -44, 45);
    add_cyl(w, 0, 44.2f, 0, 8.3f, 64, 0, 4, SLATE, TEX_ROOF, F_COL);
    w->org = o;
    for (int i = 0; i < 4; i++) add_cyl(w, (i & 1 ? 5.7f : -5.7f), 44.2f, -44 + (i & 2 ? 5.7f : -5.7f), 0.7f, 49.5f, 0, 4, STONE, TEX_CONCRETE, 0);
    bx(w, 0, -44, 0.07f, 0.07f, 63, 67.5f, 0, 0x303236, TEX_WHITE, DET | F_NOAO);
    bx(w, 0.6f, -44, 0.6f, 0.04f, 66.2f, 66.6f, 0, 0x303236, TEX_WHITE, DET | F_NOAO);
}

// ----------------------------------------------------------------------------- the courtyard: east wing, cloister, fountain
static void east_wing(World *w) {
    Hole h[10];
    for (int side = 0; side < 2; side++) {
        float x = side ? 80.0f : 64.0f;
        for (int row = 0; row < 2; row++) {
            int n = 0;
            for (int i = 0; i < 8; i++) {
                float c = -126 + i * 10.0f;
                int lit = row && (side ? (c == -106 || c == -66) : c == -96);
                h[n++] = row ? (Hole){c - 2.5f, c + 2.5f, 8.6f, 12.2f, lit} : (Hole){c - 2.5f, c + 2.5f, 1.4f, 5.8f, 0};
            }
            wall(w, 1, -132.3f, -52.3f, x, 0.6f, row ? 7.2f : 0, row ? 13.4f : 7.2f, h, n, BRICK, TEX_BRICK);
        }
        bx(w, x + (side ? 0.15f : -0.15f), -92.3f, 0.5f, 40.3f, 13.2f, 13.75f, 0, STONE, TEX_CONCRETE, F_NOAO);
        bx(w, x + (side ? 0.15f : -0.15f), -92.3f, 0.42f, 40.2f, 6.95f, 7.35f, 0, STONE, TEX_CONCRETE, F_NOAO);
    }
    Hole d = {69.5f, 74.5f, 0, 5.2f, 0}, u = {69.5f, 74.5f, 8.6f, 12.2f, 0};
    wall(w, 0, 63.7f, 80.3f, -132, 0.6f, 0, 7.2f, &d, 1, BRICK, TEX_BRICK);
    wall(w, 0, 63.7f, 80.3f, -132, 0.6f, 7.2f, 13.4f, &u, 1, BRICK, TEX_BRICK);
    lantern(w, 76.2f, 4.4f, -132.5f);
    bx(w, 72, -92, 7.7f, 39.7f, 7.0f, 7.4f, 0, SLABC, TEX_CONCRETE, F_COL);
    bx(w, 72, -92, 7.7f, 39.7f, 13.25f, 13.45f, 0, PLAST, TEX_PLASTER, F_COL);
    add_roof(w, 72, 13.4f, -92.3f, 40.5f, 8.7f, 6.5f, 90, SLATE, TEX_ROOF, F_COL);
    bx(w, 72, -120, 1.8f, 0.9f, 16.5f, 22.5f, 0, BRICK2, TEX_BRICK, F_COL);
}
static void cloister(World *w) {          // one storey: an open arcade on the courtyard, windows at the back
    Hole h[16];
    int n = 0;
    for (int i = 0; i < 16; i++) { float c = -60 + i * 8.0f; h[n++] = (Hole){c - 3, c + 3, 0, 6.0f, 0}; }
    wall(w, 0, -64, 64, -118, 0.8f, 0, 8.5f, h, n, BRICK, TEX_BRICK);
    n = 0;
    for (int i = 0; i < 16; i++) {
        float c = -60 + i * 8.0f;
        h[n++] = (Hole){c - 2, c + 2, 1.5f, 5.5f, (c == -52 || c == -4 || c == 36 || c == 52)};
    }
    wall(w, 0, -64, 64, -132, 0.6f, 0, 8.5f, h, n, BRICK, TEX_BRICK);
    Hole e = {-128, -122, 0, 6.0f, 0};                       // the west end, broken open towards the ruin
    wall(w, 1, -131.7f, -118.4f, -64, 0.6f, 0, 8.5f, &e, 1, BRICK, TEX_BRICK);
    bx(w, 0, -117.45f, 64.2f, 0.4f, 8.2f, 8.7f, 0, STONE, TEX_CONCRETE, F_NOAO);
    add_roof(w, 0, 8.5f, -125, 64.4f, 7.5f, 4.5f, 0, SLATE, TEX_ROOF, F_COL);
    bx(w, 0, -125.05f, 63.6f, 6.65f, 8.3f, 8.45f, 0, PLAST, TEX_PLASTER, F_COL);
}
static void fountain(World *w) {
    const float x = 0, z = -85;
    add_cyl(w, x, 0, z, 7.0f, 0.9f, 7.0f, 8, STONE, TEX_CONCRETE, F_COL);
    add_cyl(w, x, 0.9f, z, 6.4f, 0.93f, 6.4f, 8, 0x1c2228, TEX_WHITE, 0);              // black water
    add_cyl(w, x, 0.9f, z, 1.0f, 4.2f, 0.7f, 8, STONE, TEX_CONCRETE, F_COL);
    add_cyl(w, x, 4.0f, z, 0.9f, 4.9f, 3.2f, 8, STONE, TEX_CONCRETE, F_COL);
    add_cyl(w, x, 4.9f, z, 0.5f, 6.6f, 0.4f, 6, STONE, TEX_CONCRETE, F_COL);
    // a mourning figure on top: robe, head, spread wings
    add_cyl(w, x, 6.6f, z, 0.6f, 8.6f, 0.25f, 6, 0x8e8c86, TEX_CONCRETE, 0);
    add_cyl(w, x, 8.5f, z, 0.25f, 9.1f, 0.18f, 5, 0x8e8c86, TEX_CONCRETE, 0);
    for (int s = -1; s <= 1; s += 2)
        add_quad(w, v3(x + s * 0.2f, 7.6f, z), v3(x + s * 2.4f, 9.6f, z + 0.5f), v3(x + s * 1.9f, 10.4f, z + 0.4f), v3(x + s * 0.2f, 8.6f, z),
                 0x8e8c86, TEX_CONCRETE, 1, 1, 1, 0);
    for (int i = 0; i < 4; i++) { float a = i * 1.5708f + 0.785f; add_bush(w, x + cosf(a) * 9.5f, z + sinf(a) * 9.5f, 1.0f, 0x3c4232); }
}

// ----------------------------------------------------------------------------- the collapsed west wing
static void west_wing(World *w) {
    wseed(4300);
    Hole g[3] = { {-93.5f, -88.5f, 1.4f, 5.8f, 0}, {-78.5f, -73.5f, 1.4f, 5.8f, 0}, {-63.5f, -58.5f, 1.4f, 5.8f, 0} };
    wall(w, 1, -96, -52.3f, -80, 0.6f, 0, 7.2f, g, 3, BRICK, TEX_BRICK);
    Hole c[3] = { {-93.5f, -88.5f, 1.4f, 5.8f, 0}, {-79, -73, 0, 6.6f, 0}, {-63.5f, -58.5f, 1.4f, 5.8f, 0} };   // a breach under the broken floor
    wall(w, 1, -96, -52.3f, -64, 0.6f, 0, 7.2f, c, 3, BRICK, TEX_BRICK);
    // the upper floor: a slab with a hole broken through it, open to the sky
    bx(w, -72, -62.15f, 7.7f, 9.85f, 7.0f, 7.4f, 0, SLABC, TEX_CONCRETE, F_COL);
    bx(w, -72, -88, 7.7f, 8, 7.0f, 7.4f, 0, SLABC, TEX_CONCRETE, F_COL);
    bx(w, -77.85f, -76, 1.85f, 4, 7.0f, 7.4f, 0, SLABC, TEX_CONCRETE, F_COL);
    bx(w, -66.15f, -76, 1.85f, 4, 7.0f, 7.4f, 0, SLABC, TEX_CONCRETE, F_COL);
    for (int k = 0; k < 6; k++) {                             // hanging chunks at the broken edges
        float zz = -96.3f, xx = -78 + k * 2.6f;
        bx(w, xx, zz, wrr(0.4f, 1.0f), 0.2f, wrr(5.6f, 6.6f), 7.0f, wrr(-20, 20), SLABC, TEX_CONCRETE, DET | F_NOAO);
    }
    // what is left of the upper storey near the main block: jagged piers, no roof
    for (int side = 0; side < 2; side++) {
        float x = side ? -64.0f : -80.0f, z0 = side ? -64.0f : -70.0f;
        bx(w, x, (z0 - 52.3f) * 0.5f, 0.3f, (-52.3f - z0) * 0.5f, 7.2f, 8.5f, 0, BRICK, TEX_BRICK, F_COL);
        for (float zz = z0 + 1.5f; zz < -53; zz += 5.0f) bx(w, x, zz, 0.3f, 1.25f, 8.5f, wrr(9.0f, 13.4f), 0, BRICK, TEX_BRICK, F_COL);
    }
    // the north half fell in: wall stubs, a chimney stack, rubble, a slab leaning up to the broken floor
    bx(w, -80, -101, 0.3f, 4.0f, 0, 3.4f, 0, BRICK, TEX_BRICK, F_COL);
    bx(w, -80, -114, 0.3f, 2.5f, 0, 1.7f, 0, BRICK, TEX_BRICK, F_COL);
    bx(w, -80, -126, 0.3f, 5.5f, 0, 4.6f, 0, BRICK, TEX_BRICK, F_COL);
    bx(w, -72, -132, 7.7f, 0.3f, 0, 2.2f, 0, BRICK, TEX_BRICK, F_COL);
    bx(w, -64, -104, 0.3f, 3.5f, 0, 2.6f, 0, BRICK, TEX_BRICK, F_COL);
    bx(w, -64, -114.5f, 0.3f, 2.0f, 0, 1.3f, 0, BRICK, TEX_BRICK, F_COL);
    bx(w, -77, -110, 0.9f, 0.9f, 0, 15.5f, 0, BRICK2, TEX_BRICK, F_COL);
    bx(w, -77, -110, 1.1f, 1.1f, 15.5f, 16.2f, 0, STONE, TEX_CONCRETE, F_NOAO);
    add_quad(w, v3(-76, 0.2f, -112), v3(-68, 0.2f, -112), v3(-68, 6.9f, -97), v3(-76, 6.9f, -97), SLABC, TEX_CONCRETE, 1.6f, 3.2f, 1, 0);
    add_colp(w, -72, 3.45f, -104.5f, 4, 0.2f, 8.2f, 0, 24.1f);
    for (int i = 0; i < 26; i++) {
        float x = wrr(-79, -65), z = wrr(-131, -97);
        if (x > -77 && x < -67 && z > -113 && z < -96) continue;      // the leaning slab
        if (near_path(x, z, 4.5f) || (fabsf(x + 77) < 2.5f && fabsf(z + 110) < 2.5f)) continue;
        float r = wrr(1.0f, 2.8f);
        add_rock(w, x, z, r, wrr(0.4f, 0.65f), wrnd() < 0.6f ? 0x8a6656 : 0x8a867c, r > 2.0f ? F_COL : DET | F_COL);
        if (wrnd() < 0.4f) bx(w, x + wrr(-2, 2), z + wrr(-2, 2), wrr(1.5f, 3.5f), 0.15f, 0, 0.3f, wrr(0, 180), 0x5a4a3a, TEX_WOOD, DET | F_COL);
    }
    decal_rect(w, -72, -114, 8, 18, 0, 0x4a4440, 255, 0);
}

// ----------------------------------------------------------------------------- the chapel and the graveyard
static void chapel(World *w) {
    wseed(4400);
    const unsigned C = 0xb4ac9c;
    // west tower: a door through it into the nave, an open belfry, a spire
    Hole door = {26, 30, 0, 6.2f, 0};
    wall(w, 1, 24, 32, 132.4f, 0.8f, 0, 26.6f, &door, 1, C, TEX_BRICK);
    wall(w, 1, 24, 32, 139.6f, 0.8f, 0, 26.6f, &door, 1, C, TEX_BRICK);
    bx(w, 136, 24.4f, 3.2f, 0.4f, 0, 26.6f, 0, C, TEX_BRICK, F_COL);
    bx(w, 136, 31.6f, 3.2f, 0.4f, 0, 26.6f, 0, C, TEX_BRICK, F_COL);
    bx(w, 136, 28, 3.2f, 3.2f, 26.2f, 26.6f, 0, SLABC, TEX_WOOD, F_COL);
    for (int i = 0; i < 4; i++) bx(w, i & 1 ? 139.2f : 132.8f, i & 2 ? 31.2f : 24.8f, 0.8f, 0.8f, 26.6f, 31.6f, 0, C, TEX_BRICK, F_COL);
    bx(w, 136, 28, 4.3f, 4.3f, 31.6f, 32.6f, 0, STONE, TEX_CONCRETE, F_COL);
    Org o = sub(w, 136, 28, 45);
    add_cyl(w, 0, 32.6f, 0, 5.9f, 47, 0, 4, SLATE, TEX_ROOF, F_COL);
    w->org = o;
    add_cyl(w, 136, 31.0f, 28, 0.8f, 31.6f, 0.4f, 8, 0x9a8450, TEX_METAL, DET);           // the bell
    bx(w, 136, 28, 0.06f, 0.06f, 46.5f, 49.5f, 0, 0x303236, TEX_WHITE, DET | F_NOAO);
    bx(w, 136, 28, 0.6f, 0.06f, 48.2f, 48.5f, 0, 0x303236, TEX_WHITE, DET | F_NOAO);
    lantern(w, 131.6f, 4.2f, 25.2f);
    // nave: tall stained-glass lancets, a broken east window to fly out of
    Hole h[6];
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < 6; i++) { float c = 145 + i * 6.0f; h[i] = (Hole){c - 1.1f, c + 1.1f, 2.8f, 8.4f, 2 + (i + side) % 4}; }
        float z = side ? 35.6f : 20.4f;
        wall(w, 0, 140, 180, z, 0.8f, 0, 10.5f, h, 6, C, TEX_BRICK);
        for (int i = 0; i < 7; i++) bx(w, 142 + i * 6.0f, z + (side ? 0.8f : -0.8f), 0.45f, 0.4f, 0, 7.5f, 0, C, TEX_BRICK, F_COL);   // buttresses
    }
    Hole e = {25.5f, 30.5f, 3.0f, 9.0f, 0};
    wall(w, 1, 20.8f, 35.2f, 179.6f, 0.8f, 0, 10.5f, &e, 1, C, TEX_BRICK);
    bx(w, 140.4f, 22.4f, 0.4f, 1.6f, 0, 10.5f, 0, C, TEX_BRICK, F_COL);
    bx(w, 140.4f, 33.6f, 0.4f, 1.6f, 0, 10.5f, 0, C, TEX_BRICK, F_COL);
    add_roof(w, 160, 10.5f, 28, 20.5f, 8.7f, 8.5f, 0, SLATE, TEX_ROOF, F_COL);
    bx(w, 160, 28, 19.6f, 7.2f, 10.3f, 10.5f, 0, 0x6a5a48, TEX_WOOD, F_COL);
    bx(w, 180.3f, 28, 0.15f, 0.15f, 18.5f, 22.0f, 0, STONE, TEX_CONCRETE, F_NOAO);
    bx(w, 180.3f, 28, 0.15f, 0.9f, 20.6f, 20.95f, 0, STONE, TEX_CONCRETE, F_NOAO);
    // inside: pews on both sides of the aisle, an altar with candles
    for (float x = 145; x < 173; x += 2.6f)
        for (int s = 0; s < 2; s++) bx(w, x, s ? 32.2f : 23.8f, 0.35f, 2.2f, 0, 0.9f, wrr(-4, 4), 0x6a5038, TEX_WOOD, DET | F_COL);
    bx(w, 176.6f, 28, 0.6f, 1.5f, 0, 1.1f, 0, STONE, TEX_CONCRETE, DET | F_COL);
    for (int k = 0; k < 3; k++) bx(w, 176.6f, 27.2f + k * 0.8f, 0.05f, 0.05f, 1.1f, 1.4f, 0, LAMPC, TEX_WHITE, DET | F_GLOW);
    decal_rect(w, 160, 28, 19.6f, 7.2f, 0, 0x6a645c, 255, 0);
}
static void obelisk(World *w, float x, float z, float h) {
    bx(w, x, z, 0.85f, 0.85f, 0, 1.2f, 0, STONE, TEX_CONCRETE, F_COL);
    Org o = sub(w, x, z, 45);
    add_cyl(w, 0, 1.2f, 0, 0.75f, h, 0.42f, 4, 0xbab4a6, TEX_CONCRETE, F_COL);
    add_cyl(w, 0, h, 0, 0.45f, h + 0.9f, 0, 4, 0xbab4a6, TEX_CONCRETE, 0);
    w->org = o;
}
static void graveyard(World *w) {
    wseed(4500);
    static const float F[][2] = { {170, 46}, {115, 46}, {115, 128}, {235, 128}, {235, 46}, {180, 46} };
    add_fence(w, F, COUNT(F), 1.5f, IRON, TEX_BARS);
    for (int s = 0; s < 2; s++) bx(w, s ? 180.4f : 169.6f, 46, 0.4f, 0.4f, 0, 2.2f, 0, STONE, TEX_CONCRETE, DET | F_COL);
    lantern(w, 180.4f, 2.2f, 46);
    // the mausoleum
    bx(w, 205, 108, 3.2f, 4.2f, 0, 4.6f, 0, STONE, TEX_CONCRETE, F_COL);
    add_roof(w, 205, 4.6f, 108, 4.7f, 3.7f, 1.8f, 90, 0x9a968c, TEX_CONCRETE, F_COL);
    for (int i = 0; i < 4; i++) add_cyl(w, 202.4f + i * 1.73f, 0, 103.4f, 0.28f, 4.6f, 0.28f, 6, STONE, TEX_CONCRETE, DET | F_COL);
    bx(w, 205, 103.75f, 1.0f, 0.06f, 0, 2.8f, 0, 0x1c1a18, TEX_WHITE, DET | F_NOAO);
    add_cyl(w, 205, 6.4f, 108, 0.35f, 8.2f, 0.15f, 5, 0x8e8c86, TEX_CONCRETE, 0);              // a figure on the roof
    obelisk(w, 140, 72, 7.5f); obelisk(w, 152, 108, 9.0f); obelisk(w, 190, 84, 8.0f); obelisk(w, 224, 64, 6.5f); obelisk(w, 172, 120, 7.0f);
    deadtree(w, 127, 94, 21, 1, 0, 0); deadtree(w, 216, 92, 23, 1, 0, 0); deadtree(w, 181, 104, 16, 1, 0, 0);
    // headstones in crooked rows
    for (float z = 54; z < 126; z += 4.0f)
        for (float x = 120; x < 232; x += 3.0f) {
            if (wrnd() < 0.42f + 0.3f * vnoise(x / 18.0f, z / 18.0f)) continue;
            float xx = x + wrr(-0.6f, 0.6f), zz = z + wrr(-0.5f, 0.5f);
            if (near_path(xx, zz, 3.0f) || (fabsf(xx - 205) < 6 && fabsf(zz - 108) < 7)) continue;
            int skip = 0;
            static const float OB[][2] = { {140, 72}, {152, 108}, {190, 84}, {224, 64}, {172, 120}, {127, 94}, {216, 92}, {181, 104} };
            for (int k = 0; k < COUNT(OB); k++) if (fabsf(xx - OB[k][0]) < 2 && fabsf(zz - OB[k][1]) < 2) skip = 1;
            if (skip) continue;
            float yaw = wrr(-14, 14), r = wrnd();
            unsigned c = shade(0xb2aea2, wrr(0.7f, 1.1f));
            if (r < 0.6f) bx(w, xx, zz, wrr(0.3f, 0.45f), 0.09f, 0, wrr(0.55f, 1.15f), yaw, c, TEX_CONCRETE, DET | F_COL);
            else if (r < 0.85f) {
                float hh = wrr(1.0f, 1.6f);
                bx(w, xx, zz, 0.07f, 0.07f, 0, hh, yaw, c, TEX_CONCRETE, DET | F_COL);
                bx(w, xx, zz, 0.36f, 0.07f, hh * 0.62f, hh * 0.62f + 0.14f, yaw, c, TEX_CONCRETE, DET | F_NOAO);
            } else bx(w, xx, zz, 0.45f, 0.95f, 0, 0.3f, yaw, c, TEX_CONCRETE, DET | F_COL);       // a ledger slab
        }
    decal_rect(w, 198, 70, 0.9f, 1.4f, 20, 0x2c241c, 255, 0);                                   // an open grave
    bx(w, 199.6f, 70.6f, 0.9f, 1.2f, 0, 0.5f, 20, 0x4a3c2c, TEX_GROUND, DET | F_COL);
}

// ----------------------------------------------------------------------------- water tower, boiler house, the gate
static void water_tower(World *w, float x, float z) {
    Org o = sub(w, x, z, 0);
    for (int i = 0; i < 4; i++) bx(w, i & 1 ? 6.0f : -6.0f, i & 2 ? 6.0f : -6.0f, 0.45f, 0.45f, 0, 24.6f, 0, IRON, TEX_METAL, F_COL);
    for (int s = -1; s <= 1; s += 2) {
        bx(w, 0, s * 6.0f, 5.6f, 0.25f, 11.75f, 12.25f, 0, IRON, TEX_METAL, F_COL);
        bx(w, s * 6.0f, 0, 0.25f, 5.6f, 11.75f, 12.25f, 0, IRON, TEX_METAL, F_COL);
        bx(w, 0, s * 6.0f, 6.4f, 0.3f, 23.9f, 24.5f, 0, IRON, TEX_METAL, F_COL);
        bx(w, s * 6.0f, 0, 0.3f, 5.6f, 23.9f, 24.5f, 0, IRON, TEX_METAL, F_COL);
        for (int b = 0; b < 2; b++) {                          // cross bracing on the north and south faces
            float y0 = b ? 12.3f : 0.3f, y1 = b ? 23.8f : 11.7f, zz = s * 6.0f;
            add_quad(w, v3(-5.6f, y0, zz), v3(-5.3f, y0, zz), v3(5.6f, y1 - 0.4f, zz), v3(5.3f, y1, zz), IRON, TEX_METAL, 1, 1, 1, DET);
            add_quad(w, v3(5.3f, y0, zz), v3(5.6f, y0, zz), v3(-5.3f, y1, zz), v3(-5.6f, y1 - 0.4f, zz), IRON, TEX_METAL, 1, 1, 1, DET);
        }
    }
    add_cyl(w, 0, 24.5f, 0, 7.6f, 33.5f, 7.6f, 12, 0x8a7a66, TEX_WOOD, F_COL);
    add_cyl(w, 0, 27.0f, 0, 7.7f, 27.4f, 7.7f, 12, 0x4a4c50, TEX_METAL, 0);
    add_cyl(w, 0, 31.0f, 0, 7.7f, 31.4f, 7.7f, 12, 0x4a4c50, TEX_METAL, 0);
    add_cyl(w, 0, 33.5f, 0, 8.1f, 38.0f, 0, 12, SLATE, TEX_ROOF, F_COL);
    bx(w, 0, 0, 0.22f, 0.22f, 38.0f, 38.5f, 0, 0xff3a30, TEX_WHITE, DET | F_GLOW);
    w->org = o;
}
static void boiler_house(World *w) {
    bx(w, 120, -200, 14, 8, 0, 9, 0, BRICK2, TEX_BRICK, F_COL);
    add_roof(w, 120, 9, -200, 14.4f, 8.4f, 4.0f, 0, SLATE, TEX_ROOF, F_COL);
    for (int i = 0; i < 4; i++) bx(w, 110 + i * 6.7f, -191.95f, 1.3f, 0.06f, 3, 6.5f, 0, 0x16181a, TEX_WHITE, DET | F_NOAO);
    add_cyl(w, 75, 0, -195, 2.8f, 46, 1.7f, 8, BRICK2, TEX_BRICK, F_COL);           // the chimney
    add_cyl(w, 75, 43.2f, -195, 1.95f, 44.6f, 1.95f, 8, STONE, TEX_CONCRETE, 0);
    bx(w, 90, -197, 12, 0.6f, 0, 1.6f, 0, BRICK2, TEX_BRICK, DET | F_COL);          // the flue
    for (int i = 0; i < 7; i++) add_rock(w, 132 + wrr(-4, 4), -184 + wrr(-3, 3), wrr(1.2f, 2.4f), 0.5f, 0x2c2a28, DET);
}
// The old palm house on the west lawn: a 70 m iron skeleton, open at both ends, a few roof panes left. Fly its
// length (the race does), or in and out through the empty roof bays.
#define GH_X -163.0f
#define GH_Z0 -100.0f
#define GH_Z1 -30.0f
static void palm(World *w, float x, float z, float h) {       // a dead palm: a leaning trunk, drooping brown fronds
    float lx = wrr(-1.2f, 1.2f), lz = wrr(-1.2f, 1.2f);
    V3 a = v3(x, -0.3f, z), t = v3(x + lx, h, z + lz);
    spar_t(w, a, t, 0.38f, 0.26f, 0x7a6a56, TEX_WOOD, 0);
    colline(w, v3(x, 0, z), t, 0.3f);
    float a0 = wrr(0, 6.28f);
    for (int i = 0; i < 7; i++) {
        float an = a0 + i * 0.8976f, L = wrr(3.0f, 4.2f);
        V3 m = v3add(t, v3(cosf(an) * L * 0.55f, 0.5f, sinf(an) * L * 0.55f));
        V3 e = v3add(t, v3(cosf(an) * L, -wrr(1.6f, 2.8f), sinf(an) * L));
        spar_t(w, t, m, 0.12f, 0.08f, 0x8a7448, TEX_WOOD, DET);
        spar_t(w, m, e, 0.08f, 0, 0x8a7448, TEX_WOOD, DET);
    }
}
static void glasshouse(World *w) {
    wseed(4800);
    const float X = GH_X, hw = 9.0f, eave = 7.0f, ridge = 13.0f, zm = (GH_Z0 + GH_Z1) * 0.5f, hl = (GH_Z1 - GH_Z0) * 0.5f;
    const unsigned IR = 0x9aa0a6, GL = 0x86a4a4;
    for (float z = GH_Z0; z <= GH_Z1 + 0.1f; z += 7.0f)
        for (int s = -1; s <= 1; s += 2) {
            bx(w, X + s * hw, z, 0.22f, 0.22f, 0, eave, 0, IR, TEX_METAL, F_COL);
            V3 a = v3(X + s * hw, eave - 0.15f, z), b = v3(X, ridge, z);
            spar_t(w, a, b, 0.2f, 0.2f, IR, TEX_METAL, 0);
            colline(w, a, b, 0.16f);
            bx(w, X + s * (hw - 0.6f), z, 0.6f, 0.06f, eave - 1.0f, eave - 0.2f, 0, IR, TEX_METAL, DET | F_NOAO);   // knee brace
        }
    for (int s = -1; s <= 1; s += 2) {
        bx(w, X + s * hw, zm, 0.25f, hl + 0.25f, eave - 0.3f, eave + 0.1f, 0, IR, TEX_METAL, F_COL);           // eave beams
        bx(w, X + s * hw, zm, 0.4f, hl + 0.4f, 0, 1.1f, 0, BRICK2, TEX_BRICK, F_COL);                         // brick plinth
        bx(w, X + s * hw * 0.5f, zm, 0.12f, hl, (eave + ridge) * 0.5f - 0.1f, (eave + ridge) * 0.5f + 0.15f, 0, IR, TEX_METAL, F_COL);   // purlins
        decal_rect(w, X + s * 6.0f, zm, 2.0f, hl - 1.0f, 0, 0x3a3028, 255, 0);                               // planting beds
    }
    bx(w, X, zm, 0.22f, hl + 0.3f, ridge - 0.2f, ridge + 0.3f, 0, IR, TEX_METAL, F_COL);                      // ridge
    for (int e = 0; e < 2; e++) {                                // brick portals at both ends
        float z = e ? GH_Z1 + 1.2f : GH_Z0 - 1.2f;
        for (int s = -1; s <= 1; s += 2) {
            bx(w, X + s * 4.6f, z, 0.7f, 0.7f, 0, 8.4f, 0, BRICK, TEX_BRICK, F_COL);
            bx(w, X + s * 4.6f, z, 0.85f, 0.85f, 8.4f, 8.9f, 0, STONE, TEX_CONCRETE, F_NOAO);
            lantern(w, X + s * 4.6f, 8.9f, z);
        }
        bx(w, X, z, 3.9f, 0.6f, 6.8f, 8.0f, 0, BRICK, TEX_BRICK, F_COL);
        bx(w, X, z, 4.2f, 0.7f, 8.0f, 8.4f, 0, STONE, TEX_CONCRETE, F_NOAO);
    }
    // the panes left in the roof (solid), and a few hanging broken in the side bays
    float sl = hypotf(hw, ridge - eave);
    for (float z = GH_Z0; z < GH_Z1 - 0.1f; z += 7.0f)
        for (int s = -1; s <= 1; s += 2) {
            if (wrnd() > 0.38f) continue;
            float za = z + 0.3f, zb = z + 6.7f;
            V3 a = v3(X + s * hw, eave, za), b = v3(X + s * hw, eave, zb), c = v3(X, ridge, zb), d = v3(X, ridge, za);
            add_quad(w, a, b, c, d, GL, TEX_WHITE, 1, 1, 1, 0);
            add_colp(w, X + s * hw * 0.5f, (eave + ridge) * 0.5f, z + 3.5f, 3.2f, 0.06f, sl * 0.5f, s < 0 ? 90.0f : -90.0f,
                     atan2f(ridge - eave, hw) / DEG);
            (void)c;
        }
    for (int i = 0; i < 6; i++) {
        float z = GH_Z0 + 3.5f + 7.0f * (int)wrr(0, 9.99f), s = wrnd() < 0.5f ? -1.0f : 1.0f, y = wrr(2.0f, 4.0f);
        add_quad(w, v3(X + s * hw, y, z - 3.0f), v3(X + s * hw, y, z + 3.0f), v3(X + s * hw, eave - 0.4f, z + 3.0f), v3(X + s * hw, eave - 0.4f, z - 3.0f),
                 GL, TEX_WHITE, 1, 1, 1, 0);
    }
    for (int k = 0; k < 3; k++) {                                // lanterns hanging from the ridge
        float z = GH_Z0 + 17.5f + k * 17.5f;
        bx(w, X, z, 0.03f, 0.03f, 11.2f, ridge - 0.2f, 0, 0x303236, TEX_WHITE, DET | F_NOAO);
        bx(w, X, z, 0.22f, 0.22f, 10.7f, 11.2f, 0, LAMPC, TEX_WHITE, DET | F_GLOW);
    }
    // dead palms and ferns in the beds, the path down the middle left clear
    static const float PL[][3] = { {-5.8f, -90, 10.5f}, {6.2f, -79, 9.0f}, {-6.0f, -62, 11.0f}, {5.8f, -48, 10.0f}, {-5.6f, -38, 8.5f} };
    for (int i = 0; i < COUNT(PL); i++) palm(w, X + PL[i][0], PL[i][1], PL[i][2]);
    for (int i = 0; i < 36; i++) {
        float s = wrnd() < 0.5f ? -1.0f : 1.0f, x = X + s * wrr(4.5f, 7.5f), z = wrr(GH_Z0 + 2, GH_Z1 - 2), b = wrr(0, 3.14f), l = wrr(0.6f, 1.2f);
        add_card(w, x - cosf(b) * l, z - sinf(b) * l, x + cosf(b) * l, z + sinf(b) * l, 0, wrr(0.7f, 1.4f), 0x7a7044, TEX_FOLIAGE, 0);
    }
}
static void grounds(World *w) {
    wseed(4600);
    // the gate: brick pillars with lanterns, an iron arch, one leaf hanging open, one fallen
    for (int s = -1; s <= 1; s += 2) {
        bx(w, s * 6.5f, 150, 0.9f, 0.9f, 0, 5.5f, 0, BRICK, TEX_BRICK, F_COL);
        bx(w, s * 6.5f, 150, 1.1f, 1.1f, 5.5f, 5.95f, 0, STONE, TEX_CONCRETE, F_COL);
        lantern(w, s * 6.5f, 5.95f, 150);
    }
    bx(w, 0, 150, 5.6f, 0.1f, 6.8f, 7.15f, 0, 0x4a4c52, TEX_METAL, F_COL);
    bx(w, 0, 150, 3.2f, 0.06f, 7.15f, 8.2f, 0, 0x3a3c40, TEX_METAL, F_NOAO);
    for (int s = -1; s <= 1; s += 2) bx(w, s * 4.0f, 150, 1.6f, 0.06f, 7.15f, 7.65f, 0, 0x3a3c40, TEX_METAL, F_NOAO);
    add_card(w, -5.6f, 150, -6.5f, 146.9f, 0, 3.0f, IRON, TEX_BARS, 0);
    add_quad(w, v3(3.2f, 0.08f, 153.2f), v3(6.0f, 0.08f, 152.0f), v3(5.2f, 0.08f, 155.0f), v3(2.4f, 0.08f, 156.2f), IRON, TEX_BARS, 1.5f, 1.5f, 1, 0);
    // the iron fence round the grounds
    static const float F[][2] = { {-7.4f, 150}, {-240, 150}, {-240, -235}, {260, -235}, {260, 150}, {7.4f, 150} };
    add_fence(w, F, COUNT(F), 2.8f, IRON, TEX_BARS);
    for (int i = 1; i < 5; i++) bx(w, F[i][0], F[i][1], 0.7f, 0.7f, 0, 3.4f, 0, BRICK, TEX_BRICK, F_COL);
    // the avenue: big dead trees leaning over the drive
    wseed(4610);
    for (int i = 0; i < 8; i++)
        for (int s = -1; s <= 1; s += 2) {
            float z = 132 - i * 18.0f + wrr(-2, 2);
            deadtree(w, s * (11.0f + wrr(-0.8f, 0.8f)), z, wrr(17, 23), 1, s > 0 ? 3.1416f : 0, 0.45f);
        }
    deadtree(w, 52, 78, 27, 1, 0, 0);                         // the hanging tree on the front lawn
    deadtree(w, -54, -106, 19, 1, 0, 0);                      // the courtyard tree
    deadtree(w, 46, -108, 15, 1, 0, 0);
    // lamps: few and dim
    lamp(w, 6, 100, 4.6f); lamp(w, -6, 52, 4.6f); lamp(w, 7, 6, 4.6f); lamp(w, -15, -14, 4.6f);
    lamp(w, -52, -60, 4.0f); lamp(w, 52, -112, 4.0f); lamp(w, -150, -150, 4.6f); lamp(w, 120, 10, 4.6f);
    // trees on the lawns
    wseed(4620);
    for (int i = 0; i < 70; i++) {
        float x = wrr(-232, 252), z = wrr(-228, 144);
        if (built(x, z) || near_path(x, z, 9)) continue;
        deadtree(w, x, z, wrr(13, 22), 1, 0, 0);
    }
    // benches, a wheelchair, an overturned gurney
    bx(w, -20, 70, 0.9f, 0.25f, 0, 0.45f, 90, 0x6a5038, TEX_WOOD, DET | F_COL); bx(w, -14, 92, 0.9f, 0.25f, 0, 0.45f, 90, 0x6a5038, TEX_WOOD, DET | F_COL);
    Org o = sub(w, 30, -66, 30);
    for (int s = -1; s <= 1; s += 2) add_cyl(w, s * 0.33f, 0, 0, 0.3f, 0.05f, 0.3f, 8, 0x303236, TEX_WHITE, DET);
    bx(w, 0, 0, 0.3f, 0.3f, 0.45f, 0.55f, 0, 0x5a5e66, TEX_METAL, DET | F_COL); bx(w, 0, -0.28f, 0.3f, 0.04f, 0.55f, 1.1f, 0, 0x5a5e66, TEX_METAL, DET);
    w->org = o;
    bx(w, -30, -98, 1.0f, 0.4f, 0.1f, 0.8f, 70, 0xa8a49a, TEX_WHITE, DET | F_COL);
}

// ----------------------------------------------------------------------------- the dead forest and the pond
static void forest(World *w) {
    // along the road: two ragged rows of tall trees each side, a fallen log to fly under, two leaning giants
    wseed(4700);
    for (int i = 0; i + 1 < COUNT(ROAD); i++) {
        float ax = ROAD[i][0], az = ROAD[i][1], dx = ROAD[i + 1][0] - ax, dz = ROAD[i + 1][1] - az, l = hypotf(dx, dz);
        for (float d = 0; d < l; d += 7.0f)
            for (int s = -1; s <= 1; s += 2)
                for (int row = 0; row < 2; row++) {
                    float off = s * (row ? wrr(17, 30) : wrr(7, 12)), x = ax + dx * d / l - dz / l * off, z = az + dz * d / l + dx / l * off;
                    if (wrnd() > (row ? 0.3f : 0.55f) || plat_d(x, z) < 4 || road_d(x, z) < 6 || pond_r(x, z) < 1.15f || near_path(x, z, 7)) continue;
                    deadtree(w, x, z, wrr(16, 26), 1, atan2f(-s * dx / l, s * dz / l), 0.25f);
                }
    }
    {   // the fallen log across the road
        Org o = sub(w, -5, 490, -59);
        for (int s = -1; s <= 1; s += 2) deadtree(w, w->org.x + s * 4.9f * 0.515f, w->org.z + s * 4.9f * 0.857f, 18, 1, 0, 0);
        bx(w, 0, 0, 7.5f, 0.45f, 3.65f, 4.55f, 0, 0x6e665c, TEX_WOOD, F_COL);
        add_cyl(w, 7.3f, 3.4f, 0, 0.55f, 5.2f, 0.4f, 5, 0x6e665c, TEX_WOOD, 0);
        w->org = o;
    }
    static const float LEAN[][6] = { {-34, 282, 0, -6, 274, 9}, {-30, 222, 0, 10, 232, 8.5f}, {80, 470, 0, 60, 448, 10} };   // root -> resting point
    for (int i = 0; i < COUNT(LEAN); i++) {
        world_at_reset(w);
        V3 a = v3(LEAN[i][0], gy(w, LEAN[i][0], LEAN[i][1]) - 0.5f, LEAN[i][1]), b = v3(LEAN[i][3], gy(w, LEAN[i][3], LEAN[i][4]) + LEAN[i][5], LEAN[i][4]);
        spar(w, a, b, 0.75f, 0.3f, 0x7e766c, 0);
        V3 m = v3mul(v3add(a, b), 0.5f), d = v3sub(b, a);
        float hl = hypotf(d.x, d.z);
        add_colp(w, m.x, m.y, m.z, 0.5f, 0.5f, v3len(d) * 0.5f, atan2f(d.x, d.z) / DEG, atan2f(d.y, hl) / DEG);
        deadtree(w, LEAN[i][3] + d.x / hl * 1.2f, LEAN[i][4] + d.z / hl * 1.2f, 22, 1, 0, 0);
    }
    // the rest of the valley and the hills: patchy dead wood, bare spikes on the far hills
    wseed(4710);
    for (float gz = -740; gz < 740; gz += 21)
        for (float gx = -740; gx < 740; gx += 21) {
            float x = gx + wrr(0, 19), z = gz + wrr(0, 19), d = plat_d(x, z);
            if (d < 5) continue;
            float e = fmaxf(fabsf(x), fabsf(z)), n = vnoise(x / 120.0f + 4.2f, z / 120.0f + 1.3f);
            float dens = 0.045f + 0.27f * sstep((n - 0.35f) / 0.3f), r = wrnd();
            if (e > 520) dens *= 0.7f;
            if (pond_r(x, z) < 1.1f) dens = 0;
            if (r > dens || road_d(x, z) < 6 || near_path(x, z, 7)) continue;
            if (e > 500 || r < dens * 0.25f) snag(w, x, z, wrr(15, 26));
            else deadtree(w, x, z, wrr(14, 24), 0, 0, 0);
        }
    // the pond: drowned trees, reeds, a rotten jetty
    static const float DR[][3] = { {124, 420, 22}, {96, 395, 17}, {132, 372, 24}, {84, 430, 15}, {121, 450, 19}, {138, 402, 16}, {103, 345, 18} };
    for (int i = 0; i < COUNT(DR); i++) if (!near_path(DR[i][0], DR[i][1], 6)) deadtree(w, DR[i][0], DR[i][1], DR[i][2], 1, 0, 0);
    wseed(4720);
    for (int i = 0; i < 90; i++) {
        float a = wrr(0, 6.2832f), rr = wrr(0.95f, 1.2f), x = POND_X + cosf(a) * 45 * rr, z = POND_Z + sinf(a) * 60 * rr;
        if (road_d(x, z) < 4) continue;
        float b = wrr(0, 3.14f), l = wrr(0.8f, 1.5f);
        world_at_y(w, 0, gy(w, x, z) - 0.1f, 0, 0);
        add_card(w, x - cosf(b) * l, z - sinf(b) * l, x + cosf(b) * l, z + sinf(b) * l, 0, wrr(0.9f, 1.6f), 0x8a8a5a, TEX_FOLIAGE, 0);
    }
    world_at_reset(w);
    for (int i = 0; i < 6; i++) bx(w, 62 + i * 2.0f, 402, 1.0f, 1.0f, 0.3f, 0.45f, 0, 0x5a4a38, TEX_WOOD, DET | F_COL);
    for (int i = 0; i < 4; i++) bx(w, 62 + i * 3.6f, 401.2f + (i & 1) * 1.6f, 0.1f, 0.1f, -2.5f, 1.0f, 0, 0x4a3c2c, TEX_WOOD, DET | F_COL);
    for (int i = 0; i < 18; i++) {                            // boulders along the valley
        float x = wrr(-420, 420), z = wrr(200, 640);
        if (road_d(x, z) < 6 || pond_r(x, z) < 1.3f || near_path(x, z, 6)) continue;
        add_rock(w, x, z, wrr(1.5f, 4.0f), wrr(0.5f, 0.9f), 0x7a766e, F_COL);
    }
}

// ----------------------------------------------------------------------------- everything
static void build(World *w) {
    world_at_reset(w);
    // ground paint: the dirt road, the gravel drive, paths, the courtyard, floors
    decal_road(w, ROAD, COUNT(ROAD), 5.0f, 0x6a5a46, 1);
    { static const float D[][2] = { {0, 150}, {0, -34} }; decal_road(w, D, 2, 7.0f, 0x948e82, 1); }
    decal_disc(w, 0, -14, 15, 15, 0x948e82, 255, 1);
    { static const float P[][2] = { {8, 12}, {60, 22}, {131, 28} }; decal_road(w, P, 3, 3.0f, 0x8a8478, 1); }
    { static const float P[][2] = { {175, 37}, {175, 120} }; decal_road(w, P, 2, 2.4f, 0x7a7468, 0); }
    decal_rect(w, 0, -85, 63.6f, 32.6f, 0, 0x76736c, 255, 1);
    decal_rect(w, 0, -85, 2.6f, 32.6f, 0, 0x8a867e, 255, 1);
    decal_rect(w, 0, -85, 63.6f, 2.6f, 0, 0x8a867e, 255, 1);
    decal_disc(w, 0, -85, 10.5f, 10.5f, 0x8a867e, 255, 1);
    decal_rect(w, 0, -44, 99.7f, 7.7f, 0, 0x5e5852, 255, 0);
    decal_rect(w, 72, -92, 7.7f, 39.7f, 0, 0x5e5852, 255, 0);
    decal_rect(w, 0, -125, 63.6f, 6.6f, 0, 0x6a665e, 255, 0);
    decal_rect(w, -72, -74, 7.7f, 21.7f, 0, 0x4e4842, 255, 0);
    decal_rect(w, -110, -175, 9, 9, 0, 0x5a554c, 255, 0);
    world_at(w, 0, 0, 0);                    // the hilltop: from here on y is the height above it
    main_block(w); east_wing(w); cloister(w); fountain(w); west_wing(w);
    chapel(w); graveyard(w); water_tower(w, -110, -175); boiler_house(w); glasshouse(w); grounds(w);
    world_at_reset(w);
    forest(w);
    world_at_reset(w);
}

const MapDef MAP_ASYLUM = {
    .name = "Asylum",
    .env = {
        .fog = {0.060f, 0.070f, 0.100f}, .fog_density = 0.0062f,
        .sky_mid = {0.075f, 0.085f, 0.130f}, .sky_zenith = {0.020f, 0.028f, 0.060f},
        .sun = {0.379f, 0.319f, -0.868f}, .sun_rgb = {0.86f, 0.90f, 1.0f},
        .ambient = 0.68f, .diffuse = 0.45f, .shadow = 0,
        .clouds = 0, .stars = 400, .night = 1, .detail_range = 150.0f,
        .headlight = {0.35f, 2.6f, 0.002f, 1.4f},
        .mountain = {0x1a2030, 0x131824},
    },
    .cell = 6.0f, .height = height, .ground_rgb = ground_rgb, .build = build,
    .tracks = TRACKS, .ntracks = COUNT(TRACKS), .spawns = SPAWNS, .nspawns = COUNT(SPAWNS),
    .levels = LEVELS, .nlevels = COUNT(LEVELS), .pads = PADS, .npads = COUNT(PADS),
    .water_alpha = 215, .water_y = 0.0f, .water_rgb = 0x3c4a58,
};
