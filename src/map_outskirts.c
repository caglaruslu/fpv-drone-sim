// map_outskirts.c - "Outskirts": an airfield meadow ringed by a small town: an abandoned factory (the "bando"),
// a container yard with a crane, city blocks, a suburb, a farm, a forest, a river with a bridge and a radio tower,
// all in a bowl of hills. The middle (x -380..340, z -360..290) is flat at y = 0 (except the bridge approaches
// and two ponds); the three race tracks rely on that.
#include "world.h"

#define DEG 0.01745329252f
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define DET F_DETAIL

// ----------------------------------------------------------------------------- tracks and spawns
#define GG(x, z, yaw) {x, z, yaw, 2.2f, 4.4f, 3.4f, GATE_FRAME}
static const Track TRACKS[] = {
    { "Meadow Loop", "Easy. Wide open oval, 10 gates, 2 laps.", 2, 1, 0, 0, 0, 10, {
        GG(0, -30, 0), GG(0, -70, 0), GG(22, -104, -45), GG(60, -116, -90), GG(96, -102, -135),
        GG(108, -66, 180), GG(108, -26, 180), GG(94, 8, 135), GG(58, 22, 90), GG(18, 8, 45) } },
    { "Yard Sprint", "Medium. Tight oval between the containers, 3 laps.", 3, 1, 166, -30, -90, 6, {
        GG(190, -30, -90), GG(240, -30, -90), GG(284, -42, 0), GG(255, -54, 90), GG(205, -54, 90),
        {172, -42, 180, 7.0f, 5.0f, 3.6f, GATE_FRAME} } },
    { "Bando Run", "Hard. Through the building, out the windows, dive the roof.", 1, 0, -20, -190, 0, 9, {
        GG(-24.5f, -214, 0),
        {-24.5f, -248, 0, 2.15f, 5.0f, 2.3f, GATE_WINDOW},
        GG(-46, -263, 90),
        GG(-58, -240, 180),
        {-32, -216, -90, 8.0f, 5.0f, 3.6f, GATE_FRAME},
        {-6.5f, -248, 0, 6.65f, 5.0f, 2.3f, GATE_WINDOW},
        {-14, -268, 180, 21.0f, 6.0f, 4.5f, GATE_FRAME},
        {-14, -239.25f, 180, 13.6f, 6.0f, 5.5f, GATE_DIVE},
        GG(-13, -206, 180) } },
};
// ----------------------------------------------------------------------------- campaign levels 1-10
// A gentle ramp for beginners: every level is a little tour of a landmark. No gate on this map is smaller than
// 24 x 16 m (pads 24 x 24); level 1 is one 60 x 40 m gate, levels 2-4 use 40 x 26 down to 30 x 20.
#define LF(x, z, yaw, cy, w, h) {x, z, yaw, cy, w, h, GATE_FRAME}
#define LH(x, z, yaw, cy, w, h) {x, z, yaw, cy, w, h, GATE_HOOP}
#define LP(x, z, yaw, cy, w, h) {x, z, yaw, cy, w, h, GATE_PAD}
#define LW(x, z, yaw, cy, w, h) {x, z, yaw, cy, w, h, GATE_WINDOW}
#define LD(x, z, yaw, cy, w, h) {x, z, yaw, cy, w, h, GATE_DIVE}
static const Track LEVELS[] = {
    { "Skyline Gate", "Climb, then lean forward through the giant gate framing the town.", 1, 0, 0, 0, -35, 1, {
        LF(52, -74, -35, 30, 60, 40) }, 0 },
    { "Hangar Hop", "Take off from the hangar roof and cruise past the giant oak.", 1, 0, -30, 22, 0, 3, {
        LF(-10, -30, 0, 13, 40, 26), LH(2, -75, -15, 18, 40, 26), LF(55, -118, -70, 13, 40, 26) }, 8 },
    { "Maple Street", "From the petrol station roof, over Maple Street and round the water tower.", 1, 0, 148, 24, -138, 5, {
        LH(190, 70, -135, 22, 34, 22), LH(250, 92, -90, 21, 34, 22), LH(364, 112, 180, 18, 32, 22),
        LH(334, 152, 90, 16, 32, 22), LH(195, 92, 90, 21, 32, 22) }, 7 },
    { "River Run", "Leap off the bridge's red portal, skim the river past the oak, hop the aqueduct.", 1, 0, -60, 157, -105, 5, {
        LH(-10, 170, -90, 13, 30, 20), LH(60, 172, -90, 13, 30, 20), LH(150, 182, -90, 13, 30, 20),
        LH(240, 205, -120, 16, 30, 20), LH(282, 262, 180, 33, 30, 20) }, 24 },
    { "Pylon Weave", "Off the workshop roof, weave the race pylons and circle the big oak.", 1, 0, 55, -170, -119, 8, {
        LF(150, -118, -90, 9, 28, 18), LF(185, -104, -90, 9, 28, 18), LF(215, -132, -90, 9, 28, 18),
        LF(245, -104, -90, 9, 28, 18), LF(275, -132, -90, 9, 28, 18), LH(330, -100, -90, 12, 28, 18),
        LH(365, -130, 0, 14, 28, 18), LH(330, -165, 90, 12, 28, 18) }, 7.5f },
    { "Glass Tower Drop", "Dive off the glass tower, under the twin towers' sky bridge, into the square.", 1, 0, 191, -314, -26, 6, {
        LH(222, -380, -60, 56, 26, 18), LH(245, -357, -160, 30, 26, 18), LF(235, -327, 180, 9, 24, 16),
        LH(200, -281, 90, 14, 26, 18), LH(124, -232, 180, 22, 26, 18), LP(150, -198, 0, 16, 24, 24) }, 81 },
    { "Radio Tower Climb", "Spiral up the 100 m radio tower, skim its tip, dive for the river and the bridge.", 1, 0, -145, 262, 0, 8, {
        LH(-145, 230, 0, 15, 26, 18), LH(-170, 204, 90, 38, 26, 18), LH(-196, 230, 180, 62, 26, 18),
        LH(-170, 256, -90, 86, 26, 18), LH(-150, 236, -45, 106, 26, 18), LH(-100, 172, -65, 13, 24, 16),
        LH(-60, 172, -90, 18, 24, 16), LH(20, 172, -90, 13, 24, 16) }, 0 },
    { "Aqueduct Run", "Run the aqueduct's deck, drop through its broken span, race the river home.", 1, 0, 201, 262, -90, 7, {
        LH(222, 262, -90, 31, 24, 16), LP(245.5f, 262, 0, 13, 24, 24), LH(265, 288, -90, 11, 24, 16),
        LH(310, 262, 0, 31, 24, 16), LH(275, 170, 90, 13, 24, 16), LH(150, 180, 90, 13, 24, 16),
        LP(84, 104, 0, 18, 24, 24) }, 24 },
    { "Steel Giants", "From the crane jib: between the pylons, over the gantry, down the container canyon.", 1, 0, 255.3f, -179.3f, 180, 6, {
        LF(245, -118, 180, 10, 24, 16), LH(231, -42, 180, 33, 24, 16), LH(150, -8, 90, 12, 24, 16),
        LF(188, -42, -90, 10, 24, 16), LF(280, -42, -90, 10, 24, 16), LH(262, -165, 0, 20, 24, 16) }, 41 },
    { "Outskirts Grand Tour", "Stepped tower to the airfield: cranes, river, aqueduct, chapel, radio tower.", 1, 0, 234, -250, 180, 14, {
        LH(234, -205, 180, 30, 24, 16), LF(215, -118, 180, 9, 24, 16), LH(231, -42, 180, 33, 24, 16),
        LF(210, 45, 180, 9, 24, 16), LH(210, 92, 180, 13, 24, 16), LH(215, 170, 180, 14, 24, 16),
        LH(215, 262, 180, 31, 24, 16), LH(100, 282, 90, 14, 24, 16), LH(44, 285, 90, 16, 24, 16),
        LH(-100, 262, 90, 30, 24, 16), LH(-190, 230, 0, 50, 24, 16), LH(-110, 172, -90, 14, 24, 16),
        LH(-60, 172, -90, 18, 24, 16), LP(0, 0, 0, 10, 24, 24) }, 60 },
};
static const Spawn SPAWNS[] = {
    { "Field", 0, 0, 0, 0 },
    { "Container yard", 166, 0, -30, -90 },
    { "Bando", -20, 0, -190, 0 },
    { "City rooftop", 150, 60.4f, -260, 180 },
    { "Bridge", -60, 8.2f, 198, 0 },
    { "Forest", -100, 0, -20, 90 },
    { "Tower top", -170, 100.0f, 230, 0 },
};

// ----------------------------------------------------------------------------- terrain
static float sstep(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
static float sq(float v) { return v * v; }
static void mix(float *c, float r, float g, float b, float t) { c[0] += (r - c[0]) * t; c[1] += (g - c[1]) * t; c[2] += (b - c[2]) * t; }
static float seg_dist(float x, float z, float ax, float az, float qx, float qz) {
    float dx = qx - ax, dz = qz - az, t = ((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz + 1e-6f);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return hypotf(x - ax - dx * t, z - az - dz * t);
}
static float hill_mask(float x, float z) {             // 0 in the flat middle, 1 far outside it
    float dx = fmaxf(fmaxf(-380 - x, x - 340), 0), dz = fmaxf(fmaxf(-360 - z, z - 290), 0);
    return sstep(sqrtf(dx * dx + dz * dz) / 260.0f);
}
// The forest west of the airfield: ragged edges, glades, a trail from the Forest spawn. 0..1.
static const float TRAIL[][2] = { {-84, -20}, {-140, -24}, {-188, -46}, {-240, -38}, {-286, -72}, {-352, -86} };
static const float GLADE[][3] = { {-100, -20, 13}, {-214, -44, 24}, {-168, -112, 16}, {-292, -4, 18} };
static float forest(float x, float z) {
    if (x > -78 || x < -362 || z < -186 || z > 128) return 0;
    float n = fbm(x / 70.0f + 9.3f, z / 70.0f + 2.1f, 2);
    float e1 = fminf(fminf(x + 356, -82 - x), fminf(z + 180, 37 - z));          // the wood north of the main road
    float e2 = fminf(fminf(x + 346, -96 - x), fminf(z - 55, 124 - z));          // the copse south of it
    float f = fmaxf(sstep(e1 / 34.0f + (n - 0.55f) * 2.2f), sstep(e2 / 26.0f + (n - 0.60f) * 2.2f));
    if (f <= 0) return 0;
    f *= sstep((vnoise(x / 36.0f + 5.5f, z / 36.0f + 1.5f) - 0.16f) / 0.12f);
    for (int i = 0; i < COUNT(GLADE); i++) f *= sstep((hypotf(x - GLADE[i][0], z - GLADE[i][1]) - GLADE[i][2]) / 8.0f);
    float d = 1e9f;
    for (int i = 0; i + 1 < COUNT(TRAIL); i++) d = fminf(d, seg_dist(x, z, TRAIL[i][0], TRAIL[i][1], TRAIL[i + 1][0], TRAIL[i + 1][1]));
    return f * sstep((d - 3.0f) / 6.0f);
}
static float wood(float x, float z) {                  // patches of forest on the hills, 0..1
    float m = hill_mask(x, z);
    if (m < 0.03f) return 0;
    return sstep((vnoise(x / 170.0f + 40.5f, z / 170.0f + 7.5f) - 0.52f) / 0.12f) * sstep(m * 6.0f);
}
// The road x = -60 climbs two earth ramps to the bridge deck (the terrain grid has points at x = -64 and -56). 0..1.
static float ramp(float x, float z) {
    float px = 1.5f - fabsf(x + 60.0f) / 8.0f;
    if (px <= 0 || z < 80 || z > 264) return 0;
    float q = z < 136.5f ? (z - 80.0f) / 56.0f : z > 207.5f ? (264.0f - z) / 56.0f : 0;
    return fminf(px, 1) * q;
}
static const float POND[][3] = { {84, 104, 19}, {-292, -296, 18} };      // x, z, radius: park pond, farm pond
static float height(float x, float z) {
    float m = hill_mask(x, z), h = 0;
    if (m > 0) {
        float f = fbm(x / 430.0f + 3.1f, z / 430.0f + 7.7f, 3);
        float rn = 1.0f - fabsf(2.0f * vnoise(x / 330.0f + 11.3f, z / 330.0f + 4.9f) - 1.0f);      // ridged noise: crest lines
        h = 120.0f * f * f + 55.0f * rn * rn * rn + 5.0f * fbm(x / 85.0f, z / 85.0f, 2) - 4.0f;
        h += 60.0f * expf(-sq((z + 700.0f) / 130.0f)) * (0.55f + 0.45f * vnoise(x / 300.0f + 2.5f, 3.3f));   // the north ridge
        float dc = hypotf(x - 590, z - 540) / 200.0f;                    // the crag: a steep rocky hill in the south-east
        if (dc < 1) h += 95.0f * sq(1 - dc) * (0.7f + 0.6f * vnoise(x / 50.0f, z / 50.0f));
        float dt = hypotf(x + 620, z - 600) / 210.0f;                    // the table hill in the south-west
        if (dt < 1) h += (70.0f - h) * sstep((1 - dt) * 3.5f);
        h *= m * (0.07f + 0.93f * sstep((fabsf(z - 45.0f) - 12.0f) / 140.0f));    // the main road leaves through two passes
        if (h < 0) h = 0;
    }
    float d = fabsf(z - 170.0f), ch = sstep(1.0f - (d - 12.0f) / (26.0f + 90.0f * m));   // river channel, a valley in the hills
    h += (-3.2f - h) * ch;
    h += (6.97f - h) * ramp(x, z);
    for (int i = 0; i < COUNT(POND); i++) {
        float r = hypotf(x - POND[i][0], z - POND[i][1]) / POND[i][2];
        if (r < 1) h -= 2.3f * sstep(1 - r);
    }
    return h;
}
// Crop fields on the open land: 64 or 128 m wide, 96 m deep, their edges on the terrain grid. Returns the weight.
static float field(float x, float z, float *c) {
    static const float CROP[7][3] = { {0.82f, 0.71f, 0.34f}, {0.86f, 0.82f, 0.24f}, {0.38f, 0.62f, 0.20f}, {0.23f, 0.45f, 0.19f},
                                      {0.50f, 0.38f, 0.27f}, {0.76f, 0.70f, 0.48f}, {0.45f, 0.58f, 0.30f} };
    if (x > -72 && x < 346 && z > -352 && z < 134) return 0;            // the middle belongs to the airfield and the town
    float m = hill_mask(x, z);
    if (m > 0.62f || fabsf(z - 170.0f) < 44.0f + 110.0f * m) return 0;  // not on the high hills, not in the river meadows
    int gi = (int)floorf((x + 1024.0f) / 64.0f);
    if (vnoise((float)(gi >> 1), 77.0f) > 0.45f) gi &= ~1;              // some are double width
    int gj = (int)floorf((z + 1024.0f + ((gi >> 1) & 1) * 32.0f) / 96.0f);
    float k = vnoise((float)gi, (float)gj + 200.0f);
    int t = (int)(k * 9.99f) - 3;
    if (t < 0) return 0;                                                // pasture
    c[0] = CROP[t][0]; c[1] = CROP[t][1]; c[2] = CROP[t][2];
    int row = (int)lroundf(((((int)(k * 977.0f)) & 1) ? z : x) / 8.0f) & 3;   // tractor lines (they average out far away)
    float s = row == 1 ? 1.07f : row == 3 ? 0.93f : 1.0f;
    c[0] *= s; c[1] *= s; c[2] *= s;
    return (1 - sstep((m - 0.40f) / 0.22f)) * 0.9f;
}
static const struct { float x0, x1, z0, z1, r, g, b; } PATCH[] = {     // trodden or bare ground
    {-268, -184, -310, -248, 0.52f, 0.43f, 0.30f},      // farmyard
    {-304, -254, -264, -224, 0.42f, 0.47f, 0.25f},      // paddock
    {-172, -82, -254, -194, 0.36f, 0.58f, 0.24f},       // orchard grass
    {186, 296, -218, -156, 0.58f, 0.48f, 0.34f},        // construction site
    {-74, 46, -294, -180, 0.52f, 0.51f, 0.33f},         // waste ground around the bando
    {36, 120, -218, -156, 0.50f, 0.49f, 0.42f},         // industrial yard
    {-190, -150, 210, 250, 0.50f, 0.48f, 0.36f},        // radio tower compound
};
static void ground_rgb(float x, float z, float h, float ny, float *c) {
    float a = vnoise(x * 0.0052f, z * 0.0052f), b = vnoise(x * 0.018f + 31, z * 0.018f + 17);
    float gr = (0.50f + 0.30f * a + 0.14f * b) * 1.25f, dry = 0.25f + 0.5f * vnoise(x * 0.0032f + 90, z * 0.0032f);
    c[0] = (0.30f + 0.36f * dry) * gr; c[1] = 0.62f * gr; c[2] = 0.24f * gr;                       // meadow
    mix(c, 0.68f, 0.63f, 0.34f, 0.55f * sstep((vnoise(x * 0.021f + 5, z * 0.021f + 60) - 0.60f) / 0.2f));   // sun-bleached patches
    mix(c, 0.22f, 0.44f, 0.20f, 0.45f * sstep((vnoise(x * 0.013f + 70, z * 0.013f + 9) - 0.62f) / 0.2f));   // lush, damp ones
    float fc[3] = {0, 0, 0}, fw = field(x, z, fc);
    mix(c, fc[0], fc[1], fc[2], fw * (0.85f + 0.15f * b));
    for (int i = 0; i < COUNT(PATCH); i++) {
        float e = fminf(fminf(x - PATCH[i].x0, PATCH[i].x1 - x), fminf(z - PATCH[i].z0, PATCH[i].z1 - z));
        if (e > -8) mix(c, PATCH[i].r, PATCH[i].g, PATCH[i].b, sstep(e / 12.0f + 0.5f) * (0.5f + 0.5f * vnoise(x / 13.0f, z / 13.0f)));
    }
    float fo = fmaxf(forest(x, z), 0.75f * wood(x, z));                 // forest floor: dark, needles and moss
    mix(c, 0.17f, 0.27f, 0.14f, 0.85f * fo);
    float hi = sstep((h - 45.0f) / 60.0f);                              // higher up: drier, paler
    mix(c, 0.62f, 0.60f, 0.42f, hi * 0.6f);
    float rk = 0.50f + 0.12f * b;
    if (ramp(x, z) > 0 || ramp(x - 8, z) > 0 || ramp(x + 8, z) > 0) mix(c, 0.40f, 0.52f, 0.26f, 0.7f);   // the embankments are grassed
    else mix(c, rk, rk * 0.96f, rk * 0.90f, sstep((0.90f - ny) / 0.10f));                           // steep: bare rock
    mix(c, 0.66f, 0.60f, 0.42f, sstep((-0.10f - h) / 0.8f));            // river bank and bed: sand, then dark mud
    mix(c, 0.25f, 0.30f, 0.27f, sstep((-1.2f - h) / 1.2f));
}

// ----------------------------------------------------------------------------- building blocks
// Every piece takes its position in the current group (world_at) and may be turned; sub() nests a group.
typedef __typeof__(((World *)0)->org) Org;
static Org sub(World *w, float lx, float lz, float yaw) {              // returns the group to go back to: w->org = o
    Org o = w->org;
    world_at(w, o.x + lx * o.cs + lz * o.sn, o.z - lx * o.sn + lz * o.cs, o.yaw + yaw);
    return o;
}
static unsigned pick(const unsigned *pal, int n) { return pal[(int)(wrnd() * n * 0.999f)]; }
// a box from height y0 to y1
static void bx(World *w, float x, float z, float hx, float hz, float y0, float y1, float yaw, unsigned rgb, int tex, int flags) {
    add_box(w, x, (y0 + y1) * 0.5f, z, hx, (y1 - y0) * 0.5f, hz, yaw, rgb, tex, 0, 0, flags);
}
static void paint(World *w, float lx, float lz, float hx, float hz, unsigned rgb, int far) {     // ground paint in the group's frame
    decal_rect(w, w->org.x + lx * w->org.cs + lz * w->org.sn, w->org.z - lx * w->org.sn + lz * w->org.cs, hx, hz, w->org.yaw, rgb, 255, far);
}
static const unsigned CARS[] = { 0xc0392b, 0x2e5fa3, 0xe8e8e4, 0x30343a, 0x9aa0a8, 0xd9a520, 0x2f7d4f, 0x7a1f2b, 0xf0f0f0, 0x4a6fa5, 0xe07b28 };
static void car(World *w, float x, float z, float yaw, unsigned rgb, int kind) {     // 0 car, 1 van, 2 pickup; nose towards local +x
    Org o = sub(w, x, z, yaw);
    bx(w, 0, 0, 1.55f, 0.90f, 0, 0.55f, 0, 0x191b1f, TEX_WHITE, DET | F_NOAO);                   // wheels and underside
    if (kind == 1) {
        bx(w, 0, 0, 2.45f, 0.95f, 0.32f, 2.05f, 0, rgb, TEX_WHITE, DET | SOLID);
        bx(w, 2.0f, 0, 0.48f, 0.97f, 1.15f, 1.80f, 0, 0x27303c, TEX_WHITE, DET | F_NOAO);
    } else {
        float cx = kind == 2 ? 0.55f : -0.25f, cl = kind == 2 ? 0.8f : 1.2f;
        bx(w, 0, 0, 2.2f, 0.88f, 0.30f, 0.92f, 0, rgb, TEX_WHITE, DET | SOLID);
        bx(w, cx, 0, cl, 0.80f, 0.92f, 1.40f, 0, 0x27303c, TEX_WHITE, DET | F_NOAO);             // windows
        bx(w, cx, 0, cl - 0.08f, 0.82f, 1.40f, 1.46f, 0, rgb, TEX_WHITE, DET | F_NOAO);
    }
    w->org = o;
}
static void truck(World *w, float x, float z, float yaw, unsigned cab, unsigned load, int tex) {   // 11 m lorry, nose towards local +x
    Org o = sub(w, x, z, yaw);
    bx(w, -0.3f, 0, 5.0f, 1.15f, 0, 1.0f, 0, 0x1b1d21, TEX_WHITE, DET | F_NOAO);
    bx(w, 4.3f, 0, 1.1f, 1.22f, 0.6f, 3.1f, 0, cab, TEX_WHITE, DET | SOLID);
    bx(w, 4.9f, 0, 0.52f, 1.24f, 1.9f, 2.8f, 0, 0x27303c, TEX_WHITE, DET | F_NOAO);
    if (tex >= 0) bx(w, -1.3f, 0, 4.3f, 1.25f, 1.05f, 3.75f, 0, load, tex, DET | SOLID | F_NOAO);
    w->org = o;
}
static void lamp(World *w, float x, float z, float yaw, float h) {     // street lamp, arm towards local +x
    Org o = sub(w, x, z, yaw);
    bx(w, 0, 0, 0.07f, 0.07f, 0, h, 0, 0x5f666e, TEX_WHITE, DET | F_COL | F_NOAO);
    bx(w, 0.95f, 0, 1.0f, 0.13f, h - 0.12f, h, 0, 0xd4d8d2, TEX_WHITE, DET | F_NOAO);
    w->org = o;
}
static void lamps(World *w, float x0, float z0, float x1, float z1, float step, float off) {    // along a road, alternating sides
    float dx = x1 - x0, dz = z1 - z0, l = hypotf(dx, dz), yaw = atan2f(-dz, dx) / DEG;
    int k = 0;
    for (float d = step * 0.5f; d < l; d += step, k++) {
        float s = (k & 1) ? 1.0f : -1.0f;
        lamp(w, x0 + dx * d / l - dz / l * off * s, z0 + dz * d / l + dx / l * off * s, yaw + 90 * s, 7.0f);
    }
}
static void powerline(World *w, const float (*p)[2], int n) {          // wooden poles carrying two sagging wires
    world_at_reset(w);
    for (int i = 0; i < n; i++) {
        int a = i ? i - 1 : i, b = i + 1 < n ? i + 1 : i;
        float dx = p[b][0] - p[a][0], dz = p[b][1] - p[a][1], l = hypotf(dx, dz), nx = -dz / l * 0.9f, nz = dx / l * 0.9f;
        float y = gy(w, p[i][0], p[i][1]);
        add_box(w, p[i][0], y + 4.2f, p[i][1], 0.11f, 4.2f, 0.11f, 0, 0x6b5138, TEX_WOOD, 0, 0, DET | F_COL | F_NOAO);
        add_box(w, p[i][0], y + 8.0f, p[i][1], 1.1f, 0.07f, 0.07f, atan2f(-nz, nx) / DEG, 0x5a4530, TEX_WOOD, 0, 0, DET | F_NOAO);
        if (i + 1 == n) break;
        float y1 = gy(w, p[i + 1][0], p[i + 1][1]), mx = (p[i][0] + p[i + 1][0]) * 0.5f, mz = (p[i][1] + p[i + 1][1]) * 0.5f, my = (y + y1) * 0.5f + 7.3f;
        for (int s = -1; s <= 1; s += 2)
            for (int h = 0; h < 2; h++) {
                V3 e = h ? v3(p[i + 1][0] + nx * s, y1 + 8.05f, p[i + 1][1] + nz * s) : v3(p[i][0] + nx * s, y + 8.05f, p[i][1] + nz * s);
                V3 c = v3(mx + nx * s, my, mz + nz * s);
                add_quad(w, e, c, v3(c.x, c.y + 0.07f, c.z), v3(e.x, e.y + 0.07f, e.z), 0x24262a, TEX_WHITE, 1, 1, 1, DET);
            }
    }
}
static void billboard(World *w, float x, float z, float yaw, unsigned back, unsigned art, unsigned logo) {    // fly under it
    Org o = sub(w, x, z, yaw);
    for (int s = -1; s <= 1; s += 2) bx(w, s * 2.6f, 0, 0.14f, 0.14f, 0, 4.2f, 0, 0x5d6168, TEX_METAL, DET | F_COL | F_NOAO);
    bx(w, 0, 0, 4.0f, 0.12f, 4.2f, 7.6f, 0, back, TEX_WHITE, DET | SOLID | F_NOAO);
    bx(w, 0.7f, 0, 2.6f, 0.15f, 4.7f, 6.5f, 0, art, TEX_WHITE, DET | F_NOAO);
    bx(w, -2.9f, 0, 0.7f, 0.15f, 6.3f, 7.2f, 0, logo, TEX_WHITE, DET | F_NOAO);
    w->org = o;
}
static void barrel(World *w, float x, float z, unsigned rgb) { add_cyl(w, x, 0, z, 0.3f, 0.9f, 0.3f, 6, rgb, TEX_METAL, DET | F_COL); }
static void crate(World *w, float x, float z, float s, float yaw) { bx(w, x, z, s, s, 0, 2 * s, yaw, 0xb9945e, TEX_WOOD, DET | F_COL); }
static void bench(World *w, float x, float z, float yaw) {             // the back is on local -z
    Org o = sub(w, x, z, yaw);
    bx(w, 0, 0, 0.9f, 0.22f, 0, 0.46f, 0, 0x8a6a48, TEX_WOOD, DET | F_COL);
    bx(w, 0, -0.26f, 0.9f, 0.04f, 0.46f, 0.95f, 0, 0x8a6a48, TEX_WOOD, DET | F_NOAO);
    w->org = o;
}
static void cone(World *w, float x, float z) { add_cyl(w, x, 0, z, 0.22f, 0.6f, 0.04f, 4, 0xf0641e, TEX_WHITE, DET); }
static void hedge(World *w, float x0, float z0, float x1, float z1, float h, unsigned rgb) {     // clipped hedge between two points
    float dx = x1 - x0, dz = z1 - z0;
    add_box(w, (x0 + x1) * 0.5f, h * 0.5f, (z0 + z1) * 0.5f, hypotf(dx, dz) * 0.5f, h * 0.5f, 0.45f, atan2f(-dz, dx) / DEG, rgb, TEX_GROUND, 2.5f, 2.5f, DET | F_COL);
}
static void tuft(World *w, float x, float z, float h, unsigned rgb) {  // a card of tall grass or reeds (world x, z)
    float a = wrr(0, 3.1416f), l = wrr(0.8f, 1.4f), c = cosf(a) * l, s = sinf(a) * l;
    Org o = w->org;
    world_at_y(w, 0, gy(w, x, z) - 0.06f, 0, 0);
    add_card(w, x - c, z - s, x + c, z + s, 0, h, shade(rgb, wrr(0.85f, 1.1f)), TEX_FOLIAGE, 0);
    w->org = o;
}
// Conifers cheaper than add_pine. 0: one cone, for far hills. 1: forest filler, a cone to the ground with a second
// tier near the camera. 2: two tiers on a trunk, with a shadow.
static void fir(World *w, float x, float z, float h, int kind) {
    float r = h * wrr(0.19f, 0.25f);
    unsigned g = shade(0x2c7038, wrr(0.72f, 1.12f));
    Org o = sub(w, x, z, wrr(0, 72));
    if (kind == 2) {
        add_cyl(w, 0, h * 0.20f, 0, r, h * 0.72f, 0, 5, shade(g, 0.84f), TEX_WHITE, 0);
        add_cyl(w, 0, h * 0.50f, 0, r * 0.68f, h, 0, 5, shade(g, 1.08f), TEX_WHITE, 0);
        bx(w, 0, 0, 0.10f + h * 0.01f, 0.10f + h * 0.01f, 0, h * 0.26f, 0, 0x6b4a2e, TEX_WOOD, DET | F_COL | F_NOAO);
        add_col(w, 0, h * 0.45f, 0, r * 0.5f, h * 0.2f, r * 0.5f, 0);
        shadow_box(w, w->org.x, w->org.z, r * 0.62f, r * 0.62f, 0, h * 0.25f, h * 0.62f);
    } else {
        add_cyl(w, 0, -0.4f, 0, r * 1.15f, h, 0, kind ? 5 : 4, g, TEX_WHITE, 0);
        if (kind == 1) add_cyl(w, 0, h * 0.42f, 0, r * 0.85f, h * 1.12f, 0, 5, shade(g, 1.15f), TEX_WHITE, DET);
        add_col(w, 0, h * 0.3f, 0, r * 0.4f, h * 0.3f, r * 0.4f, 0);
    }
    w->org = o;
}
// a house with a gabled roof; its front door is on local +z
static void house(World *w, float x, float z, float yaw, float wx, float wz, int floors, unsigned wall, unsigned roofc, int rtex) {
    Org o = sub(w, x, z, yaw);
    float H = floors * 3.0f, rh = wz * 0.36f;
    int n = (int)(wx / 4.6f + 0.5f);
    add_box(w, 0, H * 0.5f, 0, wx * 0.5f, H * 0.5f, wz * 0.5f, 0, wall, TEX_HOUSE, wx / (n < 1 ? 1 : n), 6.0f, SOLID);
    add_roof(w, 0, H, 0, wx * 0.5f + 0.45f, wz * 0.5f + 0.45f, rh, 0, roofc, rtex, F_COL);
    bx(w, wx * 0.27f, -wz * 0.14f, 0.32f, 0.32f, H + rh * 0.4f, H + rh + 0.7f, 0, 0x9a5a48, TEX_BRICK, 0);
    bx(w, 0, wz * 0.5f + 0.03f, 0.5f, 0.05f, 0, 2.05f, 0, shade(roofc, 0.75f), TEX_WOOD, DET | F_NOAO);
    bx(w, 0, wz * 0.5f + 0.55f, 1.0f, 0.55f, 2.25f, 2.37f, 0, shade(roofc, 0.9f), TEX_WHITE, DET | F_NOAO);
    w->org = o;
}
// office block piece from y0 to y1, facade scaled so that windows are `win` m apart and floors `fl` m
static void block(World *w, float x, float z, float wx, float wz, float y0, float y1, unsigned rgb, int tex, float us, float vs) {
    add_box(w, x, (y0 + y1) * 0.5f, z, wx * 0.5f, (y1 - y0) * 0.5f, wz * 0.5f, 0, rgb, tex, us, vs, SOLID | F_NOAO);
}
static void roofkit(World *w, float x, float z, float y, int kind) {   // plant room, tank, mast: small things on a flat roof
    bx(w, x, z, 2.4f, 1.7f, y, y + 2.3f, 0, 0x8a8f96, TEX_CORR, DET | F_COL | F_NOAO);
    if (kind & 1) { add_cyl(w, x - 4.6f, y, z + 0.6f, 1.3f, y + 2.4f, 1.3f, 8, 0xa98a62, TEX_WOOD, DET | F_COL); add_cyl(w, x - 4.6f, y + 2.4f, z + 0.6f, 1.45f, y + 3.2f, 0, 8, 0x6a6058, TEX_WHITE, DET); }
    if (kind & 2) bx(w, x + 3.4f, z - 2.2f, 0.09f, 0.09f, y, y + 9.0f, 0, 0xd8d8d8, TEX_WHITE, DET | F_COL | F_NOAO);
    if (kind & 4) for (int i = 0; i < 3; i++) bx(w, x - 1.5f + i * 2.2f, z + 4.2f, 0.7f, 0.5f, y, y + 0.9f, 0, 0xc4c8c4, TEX_METAL, DET | F_NOAO);
}
static void rim(World *w, float x, float z, float wx, float wz, float y, unsigned rgb) {          // parapet around a flat roof
    for (int s = -1; s <= 1; s += 2) {
        bx(w, x, z + s * (wz * 0.5f - 0.15f), wx * 0.5f, 0.15f, y, y + 0.7f, 0, rgb, TEX_CONCRETE, DET | F_NOAO);
        bx(w, x + s * (wx * 0.5f - 0.15f), z, 0.15f, wz * 0.5f - 0.3f, y, y + 0.7f, 0, rgb, TEX_CONCRETE, DET | F_NOAO);
    }
}

// ----------------------------------------------------------------------------- roads
typedef struct { float x0, z0, x1, z1, w; int kind; } Road;     // kind 0: country road, 1: street, 2: dirt track, 3: footpath
static const Road ROADS[] = {
    {-1012, 45, 1012, 45, 9, 0},                                // the main road, east - west
    {-60, -344, -60, 136, 8, 0}, {-60, 208, -60, 300, 8, 0},    // north - south, over the bridge
    {124, 96, 124, -344, 8, 1},                                 // the avenue: suburb - petrol station - town
    {-60, -150, 296, -150, 8, 0},                               // north link
    {128, -30, 181, -30, 7, 1},                                 // container yard entrance
    {100, -225, 334, -225, 10, 1}, {124, -281, 268, -281, 8, 1}, {120, -340, 268, -340, 8, 1},
    {205, -225, 205, -340, 8, 1}, {264, -225, 264, -340, 8, 1},
    {128, 92, 330, 92, 7, 1},                                   // Maple street
    {-64, -272, -198, -272, 5, 2},                              // farm track
    {-64, 236, -158, 236, 4, 2},                                // to the radio tower
    {-56, 276, 44, 276, 4.5f, 2}, {44, 276, 44, 262, 4.5f, 2},  // to the chapel
    {-84, -20, -140, -24, 3, 3}, {-140, -24, -188, -46, 3, 3}, {-188, -46, -240, -38, 3, 3}, {-240, -38, -286, -72, 3, 3}, {-286, -72, -352, -86, 3, 3},
    {-46, 124, 122, 124, 2.4f, 3}, {58, 50, 58, 124, 2.4f, 3}, {-56, 61, 58, 61, 2.4f, 3}, {8, 124, 8, 128, 2.4f, 3},
    {58, 86, 66, 86, 2.4f, 3}, {66, 86, 66, 122, 2.4f, 3}, {66, 86, 102, 86, 2.4f, 3}, {102, 86, 102, 124, 2.4f, 3}, {102, 106, 124, 106, 2.4f, 3},
};
static int on_road(float x, float z, float margin) {
    for (int i = 0; i < COUNT(ROADS); i++)
        if (seg_dist(x, z, ROADS[i].x0, ROADS[i].z0, ROADS[i].x1, ROADS[i].z1) < ROADS[i].w * 0.5f + margin) return 1;
    return 0;
}
// a band along (part of) a road, `off` metres to its right; markings stay within the middle of the map
static void band(World *w, const Road *r, float off, float wd, unsigned rgb, int alpha, int far, int clip) {
    float x0 = r->x0, z0 = r->z0, x1 = r->x1, z1 = r->z1;
    if (clip) { x0 = clampf(x0, -400, 400); x1 = clampf(x1, -400, 400); }
    float dx = x1 - x0, dz = z1 - z0, l = hypotf(dx, dz);
    decal_rect(w, (x0 + x1) * 0.5f - dz / l * off, (z0 + z1) * 0.5f + dx / l * off, l * 0.5f, wd * 0.5f, atan2f(-dz, dx) / DEG, rgb, alpha, far);
}
static void roads(World *w) {
    static const unsigned SURF[4] = { 0x484a50, 0x4d4f56, 0x8f7a58, 0xb9ae90 };
    for (int i = 0; i < COUNT(ROADS); i++) {
        const Road *r = &ROADS[i];
        if (r->kind == 1 && r->z0 > -200) for (int s = -1; s <= 1; s += 2) band(w, r, s * (r->w * 0.5f + 0.9f), 1.8f, 0xa9aaa4, 255, 0, 0);   // pavements
        band(w, r, 0, r->w, SURF[r->kind], r->kind >= 2 ? 235 : 255, r->kind < 3, 0);
    }
    for (int i = 0; i < COUNT(ROADS); i++) {
        const Road *r = &ROADS[i];
        if (r->kind > 1) continue;
        float x0 = clampf(r->x0, -400, 400), x1 = clampf(r->x1, -400, 400), dx = x1 - x0, dz = r->z1 - r->z0, l = hypotf(dx, dz);
        for (float d = 5; d < l; d += 10) decal_rect(w, x0 + dx * d / l, r->z0 + dz * d / l, 1.6f, 0.11f, atan2f(-dz, dx) / DEG, 0xe8e8e0, 255, 0);
        if (r->kind == 0) for (int s = -1; s <= 1; s += 2) band(w, r, s * (r->w * 0.5f - 0.35f), 0.14f, 0xe8e8e0, 255, 0, 1);
    }
    static const float JUNC[][3] = { {-60, 45, 5}, {124, 45, 5}, {-60, -150, 5}, {124, -150, 5}, {124, -30, 4.5f}, {124, 92, 4.5f}, {124, -225, 5.5f}, {205, -225, 5.5f},
        {264, -225, 5.5f}, {124, -281, 4.5f}, {205, -281, 4.5f}, {264, -281, 4.5f}, {124, -340, 4.5f}, {205, -340, 4.5f}, {264, -340, 4.5f} };
    for (int i = 0; i < COUNT(JUNC); i++) decal_rect(w, JUNC[i][0], JUNC[i][1], JUNC[i][2], JUNC[i][2], 0, SURF[1], 255, 0);
    for (int k = 0; k < 5; k++) {                        // zebra crossings in town and at the petrol station
        decal_rect(w, 134, -227.4f + k * 1.2f, 1.6f, 0.3f, 0, 0xe8e8e0, 255, 0); decal_rect(w, 195, -227.4f + k * 1.2f, 1.6f, 0.3f, 0, 0xe8e8e0, 255, 0);
        decal_rect(w, 121.6f + k * 1.2f, -235, 0.3f, 1.6f, 0, 0xe8e8e0, 255, 0); decal_rect(w, 121.6f + k * 1.2f, 84, 0.3f, 1.6f, 0, 0xe8e8e0, 255, 0);
    }
    decal_disc(w, 334, 92, 9, 9, SURF[1], 255, 1);       // the end of Maple street
    decal_disc(w, 300, -150, 8, 8, SURF[0], 255, 1);     // turning circle at the building site
}

// ----------------------------------------------------------------------------- the airfield meadow
static void airfield(World *w) {
    wseed(7300);
    for (int t = 0; t < 4; t++) {                        // launch pads
        float px = t ? TRACKS[t - 1].sx : 0, pz = t ? TRACKS[t - 1].sz : 0;
        if (t == 1) continue;
        decal_rect(w, px, pz, 2.6f, 2.6f, 0, 0x9a9da3, 255, 0);
        decal_rect(w, px, pz, 2.3f, 2.3f, 0, 0x5d6068, 255, 0);
        decal_rect(w, px, pz, 1.6f, 0.22f, 0, 0xf2c230, 255, 0);
        decal_rect(w, px, pz, 0.22f, 1.6f, 0, 0xf2c230, 255, 0);
    }
    // practice wall with a window
    world_at(w, -40, -40, 30);
#define WB(lx, y, hx, hy) add_box(w, lx, y, 0, hx, hy, 0.25f, 0, 0xc9b79a, TEX_BRICK, 0, 0, F_COL)
    WB(-4.3f, 4.5f, 2.7f, 4.5f); WB(4.3f, 4.5f, 2.7f, 4.5f); WB(0, 1.4f, 1.6f, 1.4f); WB(0, 7.5f, 1.6f, 1.5f);
#undef WB
    for (int s = -1; s <= 1; s += 2) { cone(w, s * 8.5f, 4); cone(w, s * 8.5f, -4); }
    world_at_reset(w);
    shadow_box(w, -40, -40, 7, 0.25f, 30, 0, 9);
    decal_disc(w, -44.5f, -32.2f, 3.0f, 3.0f, 0xe8e8e0, 255, 0); decal_disc(w, -44.5f, -32.2f, 2.3f, 2.3f, 0xd0342c, 255, 0); decal_disc(w, -44.5f, -32.2f, 1.0f, 1.0f, 0xe8e8e0, 255, 0);
    // open hangar: fly through it north - south
    add_box(w, -37, 3, 20, 0.2f, 3, 10, 0, 0x9aa7b4, TEX_CORR, 0, 0, SOLID);
    add_box(w, -23, 3, 20, 0.2f, 3, 10, 0, 0x9aa7b4, TEX_CORR, 0, 0, SOLID);
    add_box(w, -30, 6.15f, 20, 7.4f, 0.15f, 10.2f, 0, 0x7f8c99, TEX_CORR, 0, 0, SOLID);
    bx(w, -30, 9.75f, 7.4f, 0.12f, 6.3f, 7.5f, 0, 0xf2c230, TEX_WHITE, F_COL | F_NOAO);                 // sign over the door
    bx(w, -30, 9.75f, 5.6f, 0.15f, 6.55f, 7.25f, 0, 0x30343a, TEX_WHITE, DET | F_NOAO);
    bx(w, -40.85f, 26, 3.75f, 4, 0, 3.2f, 0, 0x8796a4, TEX_CORR, SOLID);                                // lean-to workshop
    bx(w, -40.85f, 21.96f, 1.2f, 0.05f, 0, 2.3f, 0, 0xd9d4c4, TEX_CORR, DET | F_NOAO);
    decal_rect(w, -30, 20, 6.8f, 10, 0, 0x8b8d90, 255, 0);
    barrel(w, -21.9f, 12.6f, 0x2f6fb5); barrel(w, -21.7f, 13.5f, 0xb5462f); barrel(w, -22.1f, 14.4f, 0x2f6fb5); crate(w, -21.8f, 17.0f, 0.55f, 8); crate(w, -21.9f, 18.4f, 0.4f, -15);
    // pilots' corner behind the pad: a gazebo, a table, cars on the gravel next to the road
    Org o = sub(w, -12, 12, 45);
    for (int i = 0; i < 4; i++) bx(w, (i & 1 ? 2.5f : -2.5f) * (i < 2), (i & 1 ? 2.5f : -2.5f) * (i >= 2), 0.05f, 0.05f, 0, 2.3f, 0, 0xd8d8d8, TEX_WHITE, DET | F_NOAO);
    add_cyl(w, 0, 2.3f, 0, 3.1f, 3.6f, 0, 4, 0x2f7fc4, TEX_WHITE, DET | F_COL);
    w->org = o;
    bx(w, -12, 12, 0.9f, 0.45f, 0, 0.75f, 20, 0xb89a6a, TEX_WOOD, DET | F_COL);
    bx(w, -10.2f, 13.6f, 0.3f, 0.22f, 0, 0.42f, 0, 0x2a9d8f, TEX_WHITE, DET); bx(w, -14.0f, 10.6f, 0.35f, 0.25f, 0, 0.3f, 30, 0xe63946, TEX_WHITE, DET);
    bench(w, -8, 16, 200); bench(w, -16.5f, 15, 160);
    decal_rect(w, -47.5f, 4, 3.4f, 12, 0, 0x9a9684, 255, 0);
    car(w, -47.5f, -4.5f, 0, CARS[1], 0); car(w, -47.3f, -1.6f, 180, CARS[2], 0); car(w, -47.6f, 4.2f, 0, CARS[5], 2); car(w, -47.4f, 7.3f, 0, CARS[8], 1); car(w, -47.5f, 13, 180, CARS[0], 0);
    car(w, -15, 25, 100, 0xf0f0f0, 1);
    // tunnel
    add_box(w, 40, 1.75f, 58.6f, 10, 1.75f, 0.2f, 0, 0xb5aa98, TEX_CONCRETE, 0, 0, SOLID);
    add_box(w, 40, 1.75f, 63.4f, 10, 1.75f, 0.2f, 0, 0xb5aa98, TEX_CONCRETE, 0, 0, SOLID);
    add_box(w, 40, 3.65f, 61, 10.2f, 0.15f, 2.6f, 0, 0xa39a8a, TEX_CONCRETE, 0, 0, SOLID);
    for (int s = -1; s <= 1; s += 2) { bx(w, 40 + s * 10.1f, 61, 0.12f, 2.7f, 3.8f, 4.3f, 0, 0xf2c230, TEX_WHITE, DET | F_NOAO); bx(w, 40 + s * 4, 61, 2.2f, 2.3f, 3.8f, 4.25f, 0, 0x5c9a44, TEX_GROUND, F_NOAO); }
    // start flags, wind sock, runway markers
    for (int s = -1; s <= 1; s += 2) {
        add_box(w, s * 5.0f, 2.5f, -8, 0.05f, 2.5f, 0.05f, 0, 0xdddddd, TEX_WHITE, 1, 1, DET | F_NOAO);
        add_box(w, s * 5.0f + 0.5f, 4.4f, -8, 0.5f, 0.55f, 0.02f, 0, s < 0 ? 0xe63946 : 0x2a9d8f, TEX_WHITE, 1, 1, DET | F_NOAO);
    }
    bx(w, 30, -52, 0.06f, 0.06f, 0, 7.0f, 0, 0xdddddd, TEX_WHITE, DET | F_NOAO);
    bx(w, 30.75f, -52, 0.7f, 0.24f, 6.25f, 6.9f, 0, 0xf0641e, TEX_WHITE, DET | F_NOAO); bx(w, 32.0f, -52, 0.55f, 0.17f, 6.35f, 6.85f, 0, 0xf2f2f2, TEX_WHITE, DET | F_NOAO);
    for (int i = -2; i <= 2; i++) { decal_rect(w, 54 + i * 2.4f, -104, 0.6f, 2.5f, 0, 0xf0f0e8, 255, 0); decal_rect(w, 54 + i * 2.4f, 10, 0.6f, 2.5f, 0, 0xf0f0e8, 255, 0); }
    for (float z = -98; z <= 6; z += 13) for (int s = -1; s <= 1; s += 2) cone(w, 54 + s * 7.3f, z);
    // trees and hedges at the edges of the meadow
    static const float T[][2] = { {-38, 35}, {-14, 34}, {36, 35}, {74, 34}, {112, 35}, {116, 12}, {116, -92}, {115, -116}, {116, -140}, {86, -142}, {40, -143}, {10, -142},
                                  {-28, -143}, {-51, -120}, {-52, -96}, {-51, -70}, {-52, -14} };
    for (int i = 0; i < COUNT(T); i++) add_tree(w, T[i][0] + wrr(-1.5f, 1.5f), T[i][1] + wrr(-1, 1), wrr(7, 11), i % 3 ? 0x4f9a3a : 0x6aa53a);
    hedge(w, -6, 37, 28, 37, 1.3f, 0x3c7a34); hedge(w, 44, 37, 66, 37, 1.3f, 0x3c7a34); hedge(w, 82, 37, 104, 37, 1.3f, 0x3c7a34);
    billboard(w, -73, 58, 90, 0xf2f2f2, 0x2a9d8f, 0xe63946);
}

// ----------------------------------------------------------------------------- petrol station
static void petrol(World *w) {
    wseed(7350);
    Org o = sub(w, 148, 24, 0);
    for (int i = 0; i < 4; i++) bx(w, i & 1 ? 6.5f : -6.5f, i & 2 ? 3 : -3, 0.25f, 0.25f, 0, 5.0f, 0, 0xe8e8e8, TEX_WHITE, F_COL | F_NOAO);
    bx(w, 0, 0, 9, 5.2f, 5.0f, 5.8f, 0, 0xf2f2f2, TEX_CORR, SOLID | F_NOAO);                            // canopy to fly under
    bx(w, 0, 0, 9.06f, 5.26f, 5.15f, 5.65f, 0, 0xd0342c, TEX_WHITE, F_NOAO);
    for (int s = -1; s <= 1; s += 2) {
        bx(w, s * 6.5f, 0, 0.6f, 2.2f, 0, 0.16f, 0, 0xb9b9b4, TEX_CONCRETE, DET);
        for (int k = -1; k <= 1; k += 2) { bx(w, s * 6.5f, k * 1.1f, 0.32f, 0.22f, 0.16f, 1.75f, 0, 0xf2f2f2, TEX_WHITE, DET | F_COL); bx(w, s * 6.5f, k * 1.1f, 0.34f, 0.24f, 1.1f, 1.5f, 0, 0xd0342c, TEX_WHITE, DET | F_NOAO); }
    }
    add_box(w, 0, 1.9f, -11.5f, 8, 1.9f, 3.2f, 0, 0xe9e2d0, TEX_WALL, 16, 15.2f, SOLID);               // shop
    bx(w, 0, -11.5f, 8.3f, 3.5f, 3.8f, 4.1f, 0, 0x5a5f66, TEX_CONCRETE, F_COL | F_NOAO);
    bx(w, 0, -8.25f, 8.3f, 0.12f, 3.2f, 3.8f, 0, 0xd0342c, TEX_WHITE, DET | F_NOAO);
    bx(w, 16.5f, 11, 0.9f, 0.18f, 0, 6.5f, 0, 0xf2f2f2, TEX_WHITE, F_COL);                              // price totem
    bx(w, 16.5f, 11, 0.95f, 0.22f, 5.0f, 6.3f, 0, 0xd0342c, TEX_WHITE, DET | F_NOAO); bx(w, 16.5f, 11, 0.75f, 0.21f, 2.0f, 4.6f, 0, 0x30343a, TEX_WHITE, DET | F_NOAO);
    car(w, -4.0f, 0.2f, 0, CARS[3], 0); car(w, 9.2f, -0.3f, 180, CARS[9], 2); car(w, -11, -6.6f, 90, CARS[6], 0); car(w, -14, -6.4f, 90, CARS[2], 0);
    bx(w, 11.5f, -7.2f, 0.8f, 0.5f, 0, 1.3f, 0, 0x2f6fb5, TEX_METAL, DET | F_COL); bx(w, 13.3f, -7.2f, 0.8f, 0.5f, 0, 1.3f, 0, 0x3f8f5a, TEX_METAL, DET | F_COL);   // skips
    for (int k = 0; k < 4; k++) paint(w, -15.5f + k * 3, -6.5f, 0.07f, 2.6f, 0xe8e8e0, 0);
    paint(w, 0, 0, 9, 5.2f, 0x77797d, 0);
    lamp(w, -17, 12, 0, 7); lamp(w, 17, -12, 180, 7);
    w->org = o;
    hedge(w, 131, 9, 131, 30, 1.1f, 0x3c7a34); hedge(w, 131, 8.5f, 139, 8.5f, 1.1f, 0x3c7a34);
    billboard(w, 232, 33, 0, 0x2e5fa3, 0xf2c230, 0xf2f2f2);
}

// ----------------------------------------------------------------------------- container yard (Yard Sprint)
static void yard(World *w) {
    wseed(7200);
    static const unsigned cc[8] = { 0xb5462f, 0x2f6fb5, 0x3f8f5a, 0xd9a520, 0xd8d8d0, 0x7a4fa3, 0xc76a1e, 0x2a8c8c };
    const unsigned Y = 0xe8b21c;
#define BOX40(x, z, k, yaw) add_box(w, x, (k) * 2.62f + 1.3f, z, 6.1f, 1.3f, 1.22f, yaw, pick(cc, 8), TEX_CORR, 0, 0, F_COL | F_NOAO)
    // the racing block: 4 rows of 5 stacks, lanes at z = -54, -42, -30
    for (int row = 0; row < 4; row++)
        for (int s = 0; s < 5; s++) {
            int hgt = 1 + (int)(wrnd() * 2.99f);
            if ((row == 1 || row == 2) && s == 2) hgt = 1;
            float x = 204 + s * 13.0f, z = -60 + row * 12.0f;
            for (int k = 0; k < hgt; k++) BOX40(x, z, k, 0);
            shadow_box(w, x, z, 6.1f, 1.22f, 0, 0, hgt * 2.62f);
        }
    for (int s = 0; s < 5; s++) {                        // a row along the north fence and one along the south: mixed sizes
        float x = 204 + s * 13.0f;
        int hn = 1 + (int)(wrnd() * 2.99f), hs = (int)(wrnd() * 3.99f);
        if (s == 1) {                                    // two short ones instead
            for (int e = -1; e <= 1; e += 2) { add_box(w, x + e * 3.15f, 1.3f, -72, 2.95f, 1.3f, 1.22f, 0, pick(cc, 8), TEX_CORR, 0, 0, F_COL | F_NOAO); }
            add_box(w, x - 3.15f, 3.92f, -72, 2.95f, 1.3f, 1.22f, 0, 0xe4e4dc, TEX_CORR, 0, 0, F_COL | F_NOAO);
            shadow_box(w, x, -72, 6.1f, 1.22f, 0, 0, 3.9f);
        } else { for (int k = 0; k < hn; k++) BOX40(x, -72, k, 0); shadow_box(w, x, -72, 6.1f, 1.22f, 0, 0, hn * 2.62f); }
        if (s == 3 || s == 0) continue;
        for (int k = 0; k < hs; k++) BOX40(x, -12, k, 0);
        if (hs) shadow_box(w, x, -12, 6.1f, 1.22f, 0, 0, hs * 2.62f);
    }
    for (int i = 0; i < 5; i++) {                        // the east wall of stacks
        int hgt = 2 + (int)(wrnd() * 1.99f);
        for (int k = 0; k < hgt; k++) BOX40(296, -70 + i * 13.5f, k, 90);
        shadow_box(w, 296, -70 + i * 13.5f, 6.1f, 1.22f, 90, 0, hgt * 2.62f);
    }
#undef BOX40
    // an empty container without doors: fly through it
    bx(w, 243, -12, 6.1f, 1.22f, 0, 0.12f, 0, 0x8c5a3a, TEX_WOOD, F_COL | F_NOAO); bx(w, 243, -12, 6.1f, 1.22f, 2.47f, 2.6f, 0, 0xc76a1e, TEX_CORR, SOLID | F_NOAO);
    for (int s = -1; s <= 1; s += 2) bx(w, 243, -12 + s * 1.16f, 6.1f, 0.06f, 0.12f, 2.47f, 0, 0xc76a1e, TEX_CORR, F_COL | F_NOAO);
    // gantry crane with a container on the hook
    float lx[2] = {196, 266}, lz[2] = {-68, -16};
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) add_box(w, lx[i], 11, lz[j], 0.5f, 11, 0.5f, 0, Y, TEX_METAL, 0, 0, SOLID | F_NOAO);
        add_box(w, lx[i], 22.6f, -42, 0.6f, 0.6f, 27, 0, Y, TEX_METAL, 0, 0, SOLID);
    }
    add_box(w, 231, 24.0f, -42, 37, 0.8f, 1.0f, 0, Y, TEX_METAL, 0, 0, SOLID);
    add_box(w, 230, 22.0f, -42, 1.5f, 1.2f, 1.5f, 0, 0x444950, TEX_METAL, 0, 0, F_COL);
    bx(w, 226.5f, -45, 1.0f, 1.0f, 20.4f, 22.6f, 0, 0xe8e8e8, TEX_WALL, F_COL | F_NOAO);                // driver's cab
    bx(w, 230, -42, 6.1f, 1.22f, 12.0f, 14.6f, 0, 0x2f6fb5, TEX_CORR, SOLID | F_NOAO);
    for (int i = 0; i < 4; i++) bx(w, 230 + (i & 1 ? 5.5f : -5.5f), -42 + (i & 2 ? 1 : -1), 0.04f, 0.04f, 14.6f, 20.8f, 0, 0x24262a, TEX_WHITE, DET | F_NOAO);
    // office cabins, light masts, a reach stacker, lorries
    add_box(w, 187, 2.6f, -7, 4.2f, 2.6f, 1.6f, 0, 0xe4e6e2, TEX_HOUSE, 2.8f, 5.2f, SOLID);
    bx(w, 187, -7, 4.4f, 1.8f, 5.2f, 5.4f, 0, 0x3f78b5, TEX_WHITE, F_NOAO);
    bx(w, 176, -22, 1.6f, 1.4f, 0, 2.7f, 0, 0xe9e2d0, TEX_HOUSE, SOLID); bx(w, 176, -22, 1.9f, 1.7f, 2.7f, 2.9f, 0, 0xb5462f, TEX_WHITE, F_NOAO);       // gatehouse
    bx(w, 178.2f, -25.6f, 0.07f, 0.07f, 0, 3.4f, 0, 0xd0342c, TEX_WHITE, DET | F_NOAO);
    static const float M[4][2] = { {183, -82}, {299, -82}, {183, -1}, {299, -1} };
    for (int i = 0; i < 4; i++) {
        bx(w, M[i][0], M[i][1], 0.14f, 0.14f, 0, 17, 0, 0x8a9098, TEX_METAL, DET | F_COL | F_NOAO);
        bx(w, M[i][0], M[i][1], 1.3f, 0.3f, 17, 17.5f, 0, 0xe8ecd8, TEX_WHITE, DET | F_NOAO);
    }
    Org o = sub(w, 277, -75, 10);
    bx(w, 0, 0, 2.9f, 1.5f, 0, 1.3f, 0, 0x1b1d21, TEX_WHITE, DET | F_NOAO); bx(w, -0.4f, 0, 2.4f, 1.35f, 1.3f, 2.5f, 0, Y, TEX_METAL, DET | SOLID);
    bx(w, -1.2f, 0, 0.8f, 0.8f, 2.5f, 3.9f, 0, 0x27303c, TEX_WHITE, DET | F_NOAO);
    for (int s = -1; s <= 1; s += 2) bx(w, 2.7f, s * 0.9f, 0.15f, 0.15f, 0, 7.5f, 0, Y, TEX_METAL, DET | F_NOAO);
    bx(w, 3.0f, 0, 0.2f, 3.0f, 5.6f, 6.0f, 0, 0x30343a, TEX_METAL, DET | F_NOAO);
    w->org = o;
    truck(w, 146, -23.8f, 0, 0x2e5fa3, 0xb5462f, TEX_CORR); truck(w, 192, -77.5f, 180, 0xd0342c, 0x3f8f5a, TEX_CORR); truck(w, 268, -6, 0, 0xe8e8e4, 0, -1);
    car(w, 182.4f, -13.5f, 90, CARS[4], 0); car(w, 185.2f, -13.3f, 90, CARS[7], 2);
    for (int i = 0; i < 6; i++) barrel(w, 262.5f + (i % 3) * 0.75f, -80.5f + (i / 3) * 0.8f, i & 1 ? 0x2f6fb5 : 0xd9a520);
    for (int i = 0; i < 3; i++) crate(w, 252 + i * 1.5f, -80.6f, 0.6f, i * 12.0f);
    // apron paint: lane lines, hatched keep-clear box under the crane
    for (int k = 0; k < 3; k++) decal_rect(w, 230, -54 + k * 12.0f, 33, 0.09f, 0, 0xf2c230, 255, 0);
    for (int s = -1; s <= 1; s += 2) { decal_rect(w, 196.5f, -42 + s * 22.0f, 0.09f, 4, 0, 0xf2c230, 255, 0); decal_rect(w, 265.5f, -42 + s * 22.0f, 0.09f, 4, 0, 0xf2c230, 255, 0); }
    for (int k = 0; k < 6; k++) decal_rect(w, 276 + k * 2.4f, -42, 0.14f, 5.5f, 35, 0xf2c230, 255, 0);
    // fence: north and east sides, the west side next to the gate
    { static const float p[][2] = { {180, -58}, {180, -85}, {301, -85}, {301, 1}, {272, 1} }; add_fence(w, p, COUNT(p), 2.4f, 0xc9ced2, TEX_FENCE); }
    { static const float p[][2] = { {180, -18}, {180, 1}, {200, 1} }; add_fence(w, p, COUNT(p), 2.4f, 0xc9ced2, TEX_FENCE); }
    for (int i = 0; i < 6; i++) bx(w, 206 + i * 11.0f, 1, 4.5f, 0.3f, 0, 0.8f, 0, 0xb9b9b4, TEX_CONCRETE, DET | F_COL);    // concrete barriers
}

// ----------------------------------------------------------------------------- the bando (Bando Run)
static void bando(World *w, float ox, float oz) {
    const unsigned C = 0xa9a59c, C2 = 0x8f8b84, P = 0xc7bca8, K = 0xa8644c;
    const float FH = 4.5f;
    wseed(7400);
    world_at(w, ox, oz, 0);
#define BB(x, y, z, hx, hy, hz, col, tex) add_box(w, x, y, z, hx, hy, hz, 0, col, tex, 0, 0, F_COL | F_NOAO)
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 3; j++) BB(-18 + i * 9, 6.6f, -8 + j * 8, 0.25f, 6.6f, 0.25f, C2, TEX_CONCRETE);
    for (int f = 1; f <= 3; f++) {                       // slabs with a 6 x 5.5 m shaft at x 3..9, z -2..3.5
        float y = f * FH - 0.15f;
        BB(-7.5f, y, 0, 10.5f, 0.15f, 8.3f, C, TEX_CONCRETE);
        BB(13.5f, y, 0, 4.5f, 0.15f, 8.3f, C, TEX_CONCRETE);
        BB(6, y, -5.15f, 3, 0.15f, 3.15f, C, TEX_CONCRETE);
        BB(6, y, 5.9f, 3, 0.15f, 2.4f, C, TEX_CONCRETE);
    }
    for (int f = 0; f < 3; f++) {                        // back (north) wall with a 5 x 2.3 m window per bay
        float y = f * FH;
        for (int b = 0; b < 4; b++) {
            float cx = -13.5f + b * 9;
            unsigned col = (b + f) % 3 == 0 ? shade(P, 0.86f) : P;
            BB(cx, y + 0.5f, -8, 4.5f, 0.5f, 0.15f, col, TEX_PLASTER);
            BB(cx, y + 3.825f, -8, 4.5f, 0.525f, 0.15f, col, TEX_PLASTER);
            BB(cx - 3.5f, y + 2.15f, -8, 1.0f, 1.15f, 0.15f, col, TEX_PLASTER);
            BB(cx + 3.5f, y + 2.15f, -8, 1.0f, 1.15f, 0.15f, col, TEX_PLASTER);
        }
        float hh = f == 0 ? 2.1f : 0.55f;                // side walls: closed on the ground floor, parapets above
        BB(-18, y + hh, 0, 0.15f, hh, 8, K, TEX_BRICK);
        BB(18, y + hh, 0, 0.15f, hh, 8, K, TEX_BRICK);
    }
    BB(-12, 13.5f + 1.0f, 4, 2.0f, 1.0f, 1.5f, K, TEX_BRICK);          // roof hut
    BB(14, 13.5f + 0.9f, -5, 1.6f, 0.9f, 1.2f, 0x7d8288, TEX_CORR);    // old ventilation plant
#undef BB
    // stair tower on the west end, a low annex with half a roof on the east end, the factory chimney
    bx(w, -21.2f, -4.5f, 3.05f, 3.5f, 0, 16.2f, 0, K, TEX_BRICK, SOLID);
    bx(w, -21.2f, -4.5f, 3.3f, 3.75f, 16.2f, 16.5f, 0, C2, TEX_CONCRETE, F_NOAO);
    bx(w, 23, -7.8f, 4.85f, 0.2f, 0, 4.2f, 0, K, TEX_BRICK, SOLID); bx(w, 27.8f, -2.5f, 0.2f, 5.5f, 0, 4.2f, 0, K, TEX_BRICK, SOLID);
    bx(w, 23, 3, 4.85f, 0.2f, 0, 2.4f, 0, K, TEX_BRICK, F_COL); bx(w, 22, -5.2f, 4.0f, 2.6f, 4.2f, 4.4f, 0, C, TEX_CONCRETE, SOLID | F_NOAO);
    bx(w, 34, -3, 2.3f, 2.3f, 0, 3.0f, 0, K, TEX_BRICK, SOLID);
    add_cyl(w, 34, 3.0f, -3, 1.75f, 30, 1.1f, 8, 0xb26a50, TEX_BRICK, SOLID);
    add_cyl(w, 34, 30, -3, 1.3f, 30.7f, 1.3f, 8, 0x5a5650, TEX_CONCRETE, 0);
    // what was left behind: pallets and drums inside (clear of the racing line), rubble, a wreck, paint on the walls
    crate(w, -15.2f, -5.6f, 0.6f, 10); crate(w, -13.6f, -6.2f, 0.45f, -20); crate(w, -15.4f, -3.9f, 0.4f, 35);
    barrel(w, 15.8f, 5.6f, 0x7a4a32); barrel(w, 16.6f, 4.9f, 0x2f6fb5); barrel(w, 15.5f, 4.6f, 0x7a4a32);
    bx(w, 12.5f, 6.5f, 1.2f, 0.6f, 0, 0.55f, 15, 0xb9945e, TEX_WOOD, DET | F_COL);
    static const float RB[][3] = { {2, -12.5f, 1.5f}, {17, -13, 1.9f}, {30, 7, 1.6f}, {-25, 9, 1.4f}, {21, 12, 1.2f}, {38, -10, 2.2f}, {-9, 13.5f, 1.0f} };
    for (int i = 0; i < COUNT(RB); i++) add_rock(w, RB[i][0], RB[i][1], RB[i][2], 0.5f, i & 1 ? 0xa39f96 : 0xb08a78, DET);
    static const unsigned G[] = { 0xe63946, 0x2a9d8f, 0xf2c230, 0x7a4fa3, 0x2e5fa3 };
    for (int i = 0; i < 4; i++) bx(w, -13.5f + i * 9.0f + wrr(-1, 1), -8.19f, wrr(1.5f, 3.0f), 0.03f, 0.1f, 0.95f, 0, G[i], TEX_PLASTER, DET | F_NOAO);
    for (int i = 0; i < 3; i++) bx(w, -9 + i * 9.0f, -8.19f, 0.85f, 0.03f, 0.3f, wrr(2.6f, 4.0f), 0, G[(i + 3) % 5], TEX_PLASTER, DET | F_NOAO);
    for (int i = 0; i < 3; i++) bx(w, 28.03f, -6 + i * 3.6f, 0.03f, 1.5f, 0.3f, wrr(1.8f, 3.0f), 0, G[(i + 2) % 5], TEX_PLASTER, DET | F_NOAO);
    car(w, 26, 15, 25, 0x8a4a2c, 0);
    bx(w, -26, -13, 1.6f, 0.9f, 0, 1.4f, 80, 0x3f8f5a, TEX_METAL, DET | F_COL);                 // skip
    add_tree(w, 31, -24, 9, 0x6f9a3a); add_tree(w, -35, -31, 8, 0x5f9a3a); add_tree(w, 40, 26, 7, 0x6f9a3a);
    for (int i = 0; i < 9; i++) add_bush(w, i < 5 ? -18 + i * 9.0f + wrr(-0.8f, 0.8f) : 20 + (i - 5) * 6.0f, i < 5 ? -9.6f : 4.5f + (i - 5) * 3.0f, wrr(0.8f, 1.5f), 0x4c8a36);
    world_at_reset(w);
    shadow_box(w, ox, oz, 18, 8, 0, 0, 13.5f);
    for (int i = 0; i < 70; i++) {                       // weeds all around
        float x = ox + wrr(-46, 46), z = oz + wrr(-34, 34);
        if (fabsf(x - ox) < 19 && fabsf(z - oz) < 9) continue;
        tuft(w, x, z, wrr(0.5f, 1.0f), 0xa9b060);
    }
    { static const float p[][2] = { {-66, -277}, {24, -277}, {24, -214} }; add_fence(w, p, COUNT(p), 2.2f, 0xb4b9b4, TEX_FENCE); }
    billboard(w, 12, -159.5f, 0, 0xf2f2f2, 0xd0342c, 0x30343a);
}

// ----------------------------------------------------------------------------- industrial estate north of the airfield
static void industry(World *w) {
    wseed(7450);
    // big warehouse with loading doors and a dock canopy
    add_box(w, 84, 3.5f, -192, 20, 3.5f, 11, 0, 0xa7b7c6, TEX_CORR, 0, 0, SOLID);
    add_roof(w, 84, 7, -192, 20.4f, 11.4f, 2.6f, 0, 0x717c88, TEX_CORR, SOLID);
    bx(w, 84, -192, 20.06f, 11.06f, 5.9f, 6.6f, 0, 0x2e5fa3, TEX_WHITE, F_NOAO);
    for (int k = 0; k < 3; k++) bx(w, 72 + k * 10.0f, -180.96f, 2.0f, 0.06f, 0, 4.4f, 0, k == 1 ? 0xb5462f : 0xd9d4c4, TEX_CORR, DET | F_NOAO);
    bx(w, 82, -179.4f, 14, 1.6f, 4.8f, 5.0f, 0, 0x4d525a, TEX_METAL, SOLID | F_NOAO);
    truck(w, 82, -172.6f, -90, 0xe8e8e4, 0xd8d8d0, TEX_CORR);
    // brick workshop with a flue
    add_box(w, 55, 2.6f, -170, 7, 2.6f, 5, 0, 0xb5705a, TEX_BRICK, 0, 0, SOLID);
    bx(w, 55, -170, 7.3f, 5.3f, 5.2f, 5.5f, 0, 0x5a5f66, TEX_CONCRETE, F_COL | F_NOAO);
    add_cyl(w, 59, 5.5f, -172, 0.35f, 11, 0.35f, 6, 0x8a8f96, TEX_METAL, DET | F_COL);
    bx(w, 55, -164.94f, 1.6f, 0.06f, 0, 3.0f, 0, 0x3f78b5, TEX_CORR, DET | F_NOAO);
    // two storage tanks behind a low wall, a pipe bridge to the warehouse (fly under it)
    add_cyl(w, 50, 0, -202, 3.6f, 8.5f, 3.6f, 10, 0xe6e6e0, TEX_METAL, SOLID); add_cyl(w, 50, 0, -191.5f, 3.6f, 7.0f, 3.6f, 10, 0xb9d0b0, TEX_METAL, SOLID);
    bx(w, 50, -207, 5.2f, 0.2f, 0, 1.0f, 0, 0xa9a59c, TEX_CONCRETE, DET | F_COL); bx(w, 44.6f, -197, 0.2f, 10, 0, 1.0f, 0, 0xa9a59c, TEX_CONCRETE, DET | F_COL);
    for (int i = 0; i < 2; i++) bx(w, 56.5f + i * 6.0f, -197, 0.15f, 0.15f, 0, 5.0f, 0, 0x6d7278, TEX_METAL, DET | F_COL | F_NOAO);
    bx(w, 58.8f, -196.6f, 5.2f, 0.22f, 5.0f, 5.44f, 0, 0xc9ced2, TEX_METAL, F_COL | F_NOAO); bx(w, 58.8f, -197.5f, 5.2f, 0.16f, 5.0f, 5.32f, 0, 0xd9a520, TEX_METAL, F_NOAO);
    // yard clutter
    for (int i = 0; i < 8; i++) bx(w, 96 + (i % 4) * 2.9f, -168 - (i / 4) * 2.6f, 0.6f, 0.5f, 0, 0.5f + 0.45f * ((i * 5) % 3), 0, i % 3 ? 0xb9945e : 0x9a7a4a, TEX_WOOD, DET | F_COL);
    bx(w, 108, -196, 1.6f, 0.9f, 0, 1.4f, 0, 0x2e5fa3, TEX_METAL, DET | F_COL); bx(w, 108, -200, 1.6f, 0.9f, 0, 1.4f, 0, 0xb5462f, TEX_METAL, DET | F_COL);
    for (int i = 0; i < 5; i++) barrel(w, 64.5f + i * 0.8f, -179.8f, i & 1 ? 0xd9a520 : 0x2f6fb5);
    car(w, 46, -166, 90, CARS[3], 0); car(w, 49, -166.2f, 90, CARS[10], 0); car(w, 66, -163.5f, 0, CARS[8], 1);
    Org o = sub(w, 92, -175, -30);                       // forklift
    bx(w, 0, 0, 1.2f, 0.6f, 0, 1.1f, 0, 0xe8b21c, TEX_METAL, DET | F_COL); bx(w, -0.3f, 0, 0.6f, 0.55f, 1.1f, 2.1f, 0, 0x30343a, TEX_BARS, DET);
    bx(w, 1.3f, 0, 0.06f, 0.5f, 0, 2.6f, 0, 0x30343a, TEX_WHITE, DET | F_NOAO); bx(w, 1.9f, 0, 0.6f, 0.5f, 0.25f, 0.33f, 0, 0x30343a, TEX_WHITE, DET | F_NOAO);
    w->org = o;
    lamp(w, 70, -155.2f, -90, 7); lamp(w, 100, -155.2f, -90, 7);
    for (int i = 0; i < 4; i++) add_tree(w, 44 + i * 23.0f, -213.5f, wrr(7, 10), 0x4f9a3a);
}

// ----------------------------------------------------------------------------- the town
static void city(World *w) {
    wseed(7600);
    // A: the tower of the "City rooftop" spawn (its roof centre stays clear)
    world_at(w, 150, -260, 0);
    block(w, 0, 0, 24, 24, 0, 60, 0xd9c7a8, TEX_WALL, 16, 12.632f);
    add_box(w, 0, 60.2f, 0, 12.3f, 0.2f, 12.3f, 0, 0x55585e, TEX_CONCRETE, 0, 0, F_COL);
    bx(w, 7.5f, -7.5f, 2.6f, 2.0f, 60.4f, 62.8f, 0, 0x8a8f96, TEX_CORR, F_COL | F_NOAO);
    add_cyl(w, -7.5f, 60.4f, 7.5f, 1.5f, 63.0f, 1.5f, 8, 0xa98a62, TEX_WOOD, DET | F_COL);
    bx(w, 9.5f, 9.5f, 0.1f, 0.1f, 60.4f, 70, 0, 0xd8d8d8, TEX_WHITE, DET | F_COL | F_NOAO);
    bx(w, 0, 13.6f, 5, 1.6f, 3.6f, 3.9f, 0, 0x30343a, TEX_METAL, F_COL | F_NOAO);                       // entrance canopy
    for (int s = -1; s <= 1; s += 2) bx(w, s * 4.6f, 14.8f, 0.12f, 0.12f, 0, 3.6f, 0, 0x8a9098, TEX_METAL, DET | F_NOAO);
    // B: slab hotel with a shop wing on the street, 8 m east of A (a canyon to fly through)
    world_at(w, 183, -253, 0);
    block(w, 0, 0, 26, 18, 0, 35.2f, 0xe6dcc4, TEX_SHOJI, 6.5f, 6.4f);
    bx(w, 0, 0, 13.3f, 9.3f, 35.2f, 35.6f, 0, 0x5a4a3a, TEX_CONCRETE, F_COL | F_NOAO);
    add_box(w, 0, 2.4f, 13.5f, 13, 2.4f, 4.5f, 0, 0xd9a15a, TEX_WALL, 16, 19.2f, SOLID);
    bx(w, 0, 13.5f, 13.3f, 4.8f, 4.8f, 5.1f, 0, 0x5a5f66, TEX_CONCRETE, F_COL | F_NOAO);
    bx(w, 0, 18.6f, 13, 0.7f, 3.3f, 3.5f, 0, 0x2a9d8f, TEX_WHITE, DET | F_NOAO);
    bx(w, 0, -8.8f, 6, 0.15f, 35.6f, 38.6f, 0, 0xd0342c, TEX_WHITE, F_NOAO); bx(w, 0, -8.8f, 5, 0.18f, 36.2f, 38.0f, 0, 0xf2f2f2, TEX_WHITE, DET | F_NOAO);
    roofkit(w, 4, 2, 35.6f, 5);
    // C: courtyard block with an archway on the south side: in through the arch, out over the roof
    world_at(w, 151, -311, 0);
    const unsigned cw = 0xd6a084, cr = 0x9a4a3a;
    add_box(w, 0, 9, -16.5f, 20, 9, 4.5f, 0, cw, TEX_HOUSE, 8, 6, SOLID); add_roof(w, 0, 18, -16.5f, 20, 4.9f, 3.2f, 0, cr, TEX_TILE, F_COL);
    for (int s = -1; s <= 1; s += 2) {
        add_box(w, s * 11.5f, 9, 16.5f, 8.5f, 9, 4.5f, 0, cw, TEX_HOUSE, 8.5f, 6, SOLID);
        add_box(w, s * 15.5f, 9, 0, 4.5f, 9, 12, 0, cw, TEX_HOUSE, 8, 6, SOLID);
        add_roof(w, s * 15.5f, 18, 0, 16.5f, 4.9f, 3.2f, 90, cr, TEX_TILE, F_COL);
    }
    add_box(w, 0, 12.5f, 16.5f, 3, 5.5f, 4.5f, 0, shade(cw, 0.9f), TEX_HOUSE, 6, 6, F_COL);
    add_roof(w, 0, 18, 16.5f, 20, 4.9f, 3.2f, 0, cr, TEX_TILE, F_COL);
    add_tree(w, 0, -2, 8, 0x5fa040); bench(w, -5, 4, 0); bench(w, 5, 4, 0);
    paint(w, 0, 0, 11, 12, 0xb9ae98, 0);
    // D: the tall glass tower on a brick podium
    world_at(w, 187, -311, 0);
    add_box(w, 0, 2.4f, 0, 12, 2.4f, 12, 0, 0xa8644c, TEX_BRICK, 0, 0, SOLID);
    block(w, 0, 0, 20, 20, 4.8f, 68.8f, 0xa9c9d6, TEX_WALL, 16, 12.8f);
    block(w, 0, 0, 14, 14, 68.8f, 78.4f, 0x8fb4c6, TEX_WALL, 16, 12.8f);
    bx(w, 0, 0, 7.3f, 7.3f, 78.4f, 78.8f, 0, 0x55585e, TEX_CONCRETE, F_COL | F_NOAO);
    bx(w, 0, 0, 0.18f, 0.18f, 78.8f, 94, 0, 0xd8d8d8, TEX_METAL, F_COL | F_NOAO);
    bx(w, 0, 12.6f, 6, 0.6f, 3.6f, 3.8f, 0, 0xd0342c, TEX_WHITE, DET | F_NOAO);
    rim(w, 0, 0, 20, 20, 68.8f, 0x8a8f96);
    // E: stepped tower
    world_at(w, 234, -254, 0);
    block(w, 0, 0, 28, 28, 0, 19.2f, 0xcbbfa8, TEX_WALL, 16, 12.8f);
    block(w, 0, 0, 20, 20, 19.2f, 41.6f, 0xd8ccb4, TEX_WALL, 16, 12.8f);
    block(w, 0, 0, 12, 12, 41.6f, 57.6f, 0xe4d8c0, TEX_WALL, 16, 12.8f);
    bx(w, 0, 0, 6.3f, 6.3f, 57.6f, 58.0f, 0, 0x55585e, TEX_CONCRETE, F_COL | F_NOAO);
    add_cyl(w, 0, 58, 0, 2.2f, 66, 0, 4, 0x4f7a6a, TEX_ROOF, F_COL);
    rim(w, 0, 0, 28, 28, 19.2f, 0x8a8f96); rim(w, 0, 0, 20, 20, 41.6f, 0x8a8f96);
    bx(w, -12, 1, 1.3f, 3.2f, 19.2f, 20.7f, 0, 0x8a8f96, TEX_CORR, DET | F_COL | F_NOAO); bx(w, 8, -2, 1.2f, 2.4f, 41.6f, 42.9f, 0, 0x8a8f96, TEX_CORR, DET | F_COL | F_NOAO);
    // F: twin towers joined by a sky bridge (fly under or over it)
    world_at(w, 235, -312, 0);
    block(w, -14, 0, 16, 20, 0, 41.6f, 0x9fb6c9, TEX_WALL, 16, 12.8f); block(w, 14, 0, 16, 20, 0, 35.2f, 0xc9b49f, TEX_WALL, 16, 12.8f);
    bx(w, -14, 0, 8.3f, 10.3f, 41.6f, 42.0f, 0, 0x55585e, TEX_CONCRETE, F_COL | F_NOAO); bx(w, 14, 0, 8.3f, 10.3f, 35.2f, 35.6f, 0, 0x55585e, TEX_CONCRETE, F_COL | F_NOAO);
    add_box(w, 0, 20.8f, 0, 6, 1.6f, 2, 0, 0x7fa0b8, TEX_WALL, 16, 12.8f, SOLID | F_NOAO);
    roofkit(w, -14, 2, 42.0f, 3); roofkit(w, 15, -3, 35.6f, 6);
    // town houses on the west side of the avenue
    world_at_reset(w);
    static const unsigned TW[] = { 0xe9d8b0, 0xd9a58a, 0xc9d4c2, 0xe6e0d4, 0xd4b48a, 0xc2cdd9 }, TR[] = { 0x9a4a3a, 0x5a5f6c, 0x8a5a3c };
    for (int i = 0; i < 6; i++) house(w, 110, -241 - i * 18.6f, 90, 13, 9, 2 + (i % 3 == 1), TW[i], TR[i % 3], i & 1 ? TEX_ROOF : TEX_TILE);
    // supermarket with a car park on the east side
    add_box(w, 302, 3.5f, -316, 24, 3.5f, 14, 0, 0xe9e2d0, TEX_PLASTER, 0, 0, SOLID);
    bx(w, 302, -316, 24.06f, 14.06f, 5.4f, 6.6f, 0, 0xd0342c, TEX_WHITE, F_NOAO);
    bx(w, 302, -301.7f, 9, 0.3f, 7.0f, 9.4f, 0, 0xf2f2f2, TEX_WHITE, F_COL | F_NOAO); bx(w, 302, -301.7f, 7.6f, 0.34f, 7.5f, 8.9f, 0, 0x2f7d4f, TEX_WHITE, DET | F_NOAO);
    add_box(w, 302, 1.6f, -301.9f, 16, 1.6f, 0.12f, 0, 0x9fb6c9, TEX_WALL, 16, 12.8f, 0);
    bx(w, 302, -299.5f, 10, 2.4f, 3.4f, 3.6f, 0, 0x4d525a, TEX_METAL, F_COL | F_NOAO);
    for (int r = 0; r < 3; r++)
        for (int k = 0; k < 15; k++) {
            float x = 281 + k * 3.0f, z = -283 + r * 17.0f;
            decal_rect(w, x - 1.5f, z, 0.07f, 5.2f, 0, 0xe8e8e0, 255, 0);
            if (wrnd() < 0.45f) car(w, x, z + (wrnd() < 0.5f ? 2.6f : -2.6f), wrnd() < 0.5f ? 90 : -90, pick(CARS, COUNT(CARS)), wrnd() < 0.2f);
        }
    lamp(w, 302, -274.5f, 0, 9); lamp(w, 302, -257.5f, 180, 9); lamp(w, 302, -240, 0, 9);
    // streets: lamps, parked cars, trees in the pavement, a bus shelter
    lamps(w, 124, -225, 268, -225, 36, 6.5f); lamps(w, 124, -240, 124, -340, 34, 5.5f); lamps(w, 205, -236, 205, -336, 40, 5.5f); lamps(w, 130, -281, 262, -281, 44, 5.5f);
    for (int i = 0; i < 9; i++) {
        float x = 136 + i * 14.0f;
        if (i == 4 || i == 5) continue;
        if (i & 1) add_tree(w, x, -217.5f, wrr(6, 8), 0x5fa040);
        car(w, x + 5, -228.9f, 0, pick(CARS, COUNT(CARS)), wrnd() < 0.2f);
    }
    for (int i = 0; i < 5; i++) { car(w, 207.9f, -246 - i * 17.0f, 90, pick(CARS, COUNT(CARS)), 0); if (i < 4) car(w, 126.9f, -292 - i * 11.0f, -90, pick(CARS, COUNT(CARS)), i == 2); }
    for (int i = 0; i < 4; i++) add_tree(w, 215 + i * 13.0f, -292, wrr(6, 8), 0x6aa53a);
    for (int i = 0; i < 5; i++) add_tree(w, 268.5f, -240 - i * 22.0f, wrr(6, 9), 0x4f9a3a);
    Org o = sub(w, 172, -217.4f, 0);                     // bus shelter
    bx(w, 0, 0.9f, 2.4f, 0.05f, 0, 2.4f, 0, 0x7fa0b8, TEX_WALL, DET | F_COL); bx(w, 0, 0, 2.6f, 1.0f, 2.4f, 2.5f, 0, 0x30343a, TEX_WHITE, DET | F_NOAO);
    w->org = o;
    bench(w, 172, -217.2f, 180); bench(w, 160, -233.5f, 0); bench(w, 222, -233.5f, 0);
    truck(w, 240, -221.4f, 180, 0xd9a520, 0xe8e8e4, TEX_CORR);
    // a small square south of the main street: fountain, trees
    decal_rect(w, 150, -198, 18, 14, 0, 0xb9ae98, 255, 1);
    add_cyl(w, 150, 0, -198, 3.2f, 0.6f, 3.2f, 10, 0xb9b9b4, TEX_CONCRETE, DET | F_COL); add_cyl(w, 150, 0.45f, -198, 2.8f, 0.55f, 2.8f, 10, 0x4aa3d8, TEX_WHITE, DET);
    add_cyl(w, 150, 0, -198, 0.4f, 2.2f, 0.25f, 6, 0xb9b9b4, TEX_CONCRETE, DET | F_COL);
    for (int i = 0; i < 6; i++) add_tree(w, 135 + (i % 3) * 15.0f, i < 3 ? -209 : -187, wrr(7, 9), i & 1 ? 0x5fa040 : 0x4f9a3a);
    bench(w, 144, -191, 180); bench(w, 156, -191, 180); bench(w, 144, -205, 0); bench(w, 156, -205, 0);
    lamp(w, 133, -198, 0, 5); lamp(w, 167, -198, 180, 5);
}

// ----------------------------------------------------------------------------- building site east of the square
static void site(World *w) {
    wseed(7500);
    const unsigned Y = 0xf0b414, H = 0x2e6fb5;
    bx(w, 212, -157.5f, 22, 0.06f, 0, 2.2f, 0, H, TEX_WOOD, DET | SOLID); bx(w, 271, -157.5f, 23, 0.06f, 0, 2.2f, 0, H, TEX_WOOD, DET | SOLID);   // hoarding
    bx(w, 190, -187, 0.06f, 29.5f, 0, 2.2f, 0, H, TEX_WOOD, DET | SOLID);
    // the concrete frame: three slabs on columns, no walls yet - fly through any floor
    Org o = sub(w, 226, -192, 0);
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 3; j++) {
            bx(w, -10.5f + i * 7, -7 + j * 7, 0.3f, 0.3f, 0, i < 2 ? 16.4f : 12.3f, 0, 0xb9b6ae, TEX_CONCRETE, F_COL | F_NOAO);
            if (i >= 2) bx(w, -10.5f + i * 7, -7 + j * 7, 0.05f, 0.05f, 12.3f, 13.9f, 0, 0x7a4a32, TEX_WHITE, DET | F_NOAO);
        }
    for (int f = 1; f <= 3; f++) bx(w, 0, 0, 11.3f, 7.8f, f * 4.1f - 0.26f, f * 4.1f, 0, 0xc4c1b8, TEX_CONCRETE, SOLID | F_NOAO);
    bx(w, -7, 0, 4.3f, 7.8f, 16.14f, 16.4f, 0, 0xc4c1b8, TEX_CONCRETE, SOLID | F_NOAO);
    bx(w, 9.2f, -5.6f, 1.7f, 1.9f, 0, 14.5f, 0, 0xaeaba2, TEX_CONCRETE, F_COL);                   // stair core
    for (int f = 1; f <= 3; f++) add_card(w, -11.3f, 7.8f, 11.3f, 7.8f, f * 4.1f, 1.1f, 0xf07a1a, TEX_FENCE, 0);
    add_card(w, 11.7f, -7.8f, 11.7f, 7.8f, 0, 12.3f, 0xc9ced2, TEX_BARS, 0);                      // scaffolding
    for (int f = 1; f <= 2; f++) bx(w, 12.1f, 0, 0.45f, 7.8f, f * 4.1f - 0.06f, f * 4.1f, 0, 0xb9945e, TEX_WOOD, DET | F_NOAO);
    w->org = o;
    // tower crane: the jib reaches over the frame
    o = sub(w, 258, -178, 155);
    bx(w, 0, 0, 2.3f, 2.3f, 0, 1.0f, 0, 0x9a9c9e, TEX_CONCRETE, SOLID);
    bx(w, 0, 0, 0.75f, 0.75f, 1.0f, 38.2f, 0, Y, TEX_METAL, SOLID | F_NOAO);
    bx(w, 13, 0, 21, 0.5f, 38.2f, 39.4f, 0, Y, TEX_METAL, SOLID | F_NOAO);
    bx(w, 0, 0, 0.5f, 0.5f, 39.4f, 45, 0, Y, TEX_METAL, F_COL | F_NOAO);
    bx(w, -6.3f, 0, 1.6f, 1.0f, 36.4f, 38.2f, 0, 0x7a7c80, TEX_CONCRETE, F_COL | F_NOAO);
    bx(w, 1.5f, 1.3f, 0.8f, 0.7f, 36.2f, 38.2f, 0, 0xf2f2f2, TEX_WALL, F_NOAO);
    add_quad(w, v3(0, 44.6f, 0), v3(27, 39.4f, 0), v3(27, 39.65f, 0), v3(0, 44.9f, 0), 0x30343a, TEX_WHITE, 1, 1, 1, 0);
    add_quad(w, v3(0, 44.6f, 0), v3(-7.5f, 39.4f, 0), v3(-7.5f, 39.65f, 0), v3(0, 44.9f, 0), 0x30343a, TEX_WHITE, 1, 1, 1, 0);
    bx(w, 22, 0, 0.04f, 0.04f, 21.6f, 38.2f, 0, 0x24262a, TEX_WHITE, DET | F_NOAO);
    bx(w, 22, 0, 0.35f, 0.35f, 20.9f, 21.6f, 0, Y, TEX_WHITE, DET | F_NOAO); bx(w, 22, 0, 1.6f, 0.1f, 18.4f, 20.9f, 0, 0xc4c1b8, TEX_CONCRETE, F_COL | F_NOAO);
    w->org = o;
    // cabins, machines, materials
    add_box(w, 203, 1.3f, -164.5f, 3, 1.3f, 1.25f, 0, 0xe4e6e2, TEX_HOUSE, 3, 5.2f, DET | SOLID); add_box(w, 203, 3.9f, -164.5f, 3, 1.3f, 1.25f, 0, 0x6f9fd0, TEX_HOUSE, 3, 5.2f, DET | SOLID);
    add_box(w, 211, 1.3f, -164.5f, 3, 1.3f, 1.25f, 0, 0xd9a520, TEX_HOUSE, 3, 5.2f, DET | SOLID);
    bx(w, 196, -163.5f, 0.6f, 0.6f, 0, 2.3f, 0, 0x2f7fc4, TEX_WHITE, DET | F_COL);
    truck(w, 252, -164.5f, 180, Y, 0x8a8f96, TEX_METAL);
    o = sub(w, 212, -180, 20);                           // excavator
    bx(w, 0, 0, 2.0f, 1.3f, 0, 0.8f, 0, 0x1b1d21, TEX_WHITE, DET | F_NOAO); bx(w, 0.1f, 0, 1.5f, 1.2f, 0.8f, 2.2f, 0, Y, TEX_METAL, DET | SOLID);
    bx(w, 0.7f, -0.55f, 0.6f, 0.55f, 2.2f, 3.2f, 0, 0x27303c, TEX_WHITE, DET | F_NOAO);
    add_quad(w, v3(1.2f, 2.0f, 0.55f), v3(4.6f, 5.0f, 0.55f), v3(4.6f, 5.6f, 0.55f), v3(1.2f, 2.6f, 0.55f), Y, TEX_WHITE, 1, 1, 1, DET);
    add_quad(w, v3(4.4f, 5.5f, 0.55f), v3(6.2f, 1.9f, 0.55f), v3(6.6f, 2.1f, 0.55f), v3(4.8f, 5.6f, 0.55f), Y, TEX_WHITE, 1, 1, 1, DET);
    bx(w, 6.4f, 0.55f, 0.45f, 0.5f, 1.1f, 2.0f, 0, 0x30343a, TEX_METAL, DET | F_NOAO);
    w->org = o;
    add_rock(w, 218, -206, 5.0f, 0.42f, 0xd8c08a, DET); add_rock(w, 206, -208, 3.8f, 0.5f, 0x9a9a96, DET); add_rock(w, 248, -208, 4.4f, 0.4f, 0x8a6a4a, DET);
    for (int i = 0; i < 9; i++) bx(w, 242 + (i % 3) * 1.5f, -200 - (i / 3) * 1.4f, 0.6f, 0.5f, 0, 0.6f + 0.5f * (i % 2), 0, i % 2 ? 0xb5553a : 0xc4c1b8, i % 2 ? TEX_BRICK : TEX_CONCRETE, DET | F_COL);
    for (int i = 0; i < 4; i++) add_cyl(w, 270 + i * 2.6f, 0, -202, 1.1f, 1.6f, 1.1f, 8, 0xb9b6ae, TEX_CONCRETE, DET | F_COL);
    bx(w, 276, -190, 4.5f, 0.6f, 0, 0.5f, 12, 0x6b4a2e, TEX_WOOD, DET | F_COL); bx(w, 277, -187.6f, 4.5f, 0.5f, 0, 0.4f, 8, 0x7a4a32, TEX_METAL, DET | F_COL);
    for (int i = 0; i < 5; i++) cone(w, 243 + i * 1.6f, -159.5f);
    lamp(w, 244, -155, -90, 7); lamp(w, 280, -155, -90, 7); lamp(w, 200, -155, -90, 7);
}

// ----------------------------------------------------------------------------- the suburb: Maple street
static void suburb(World *w) {
    wseed(7700);
    static const unsigned WALL[] = { 0xf2ead8, 0xe8d9b0, 0xd9e2e8, 0xf0c9a8, 0xcfd8c0, 0xe6e6e6, 0xe9b98a, 0xc9d4e2 };
    static const unsigned ROOF[] = { 0xb5563c, 0x5a5f6c, 0x8a5a3c, 0xa8443a, 0x6d7466, 0x944a36 };
    const unsigned HG = 0x356f30;
    for (int n = 0; n < 15; n++) {                       // 8 lots north of the street, 7 south; the street is on local +z
        int south = n >= 8, i = south ? n - 8 : n;
        Org o = sub(w, south ? 164 + i * 24.0f : 150 + i * 24.0f, south ? 110 : 74, south ? 180 : 0);
        float wx = 9 + (n * 5) % 3, wz = 7.5f, gx = (n & 1) ? 7.6f : -7.6f;
        unsigned wall = WALL[(n * 3) % 8], roof = ROOF[(n * 5) % 6];
        house(w, -gx * 0.2f, 0, 0, wx, wz, 1 + ((n * 7 + 3) % 3 != 0), wall, roof, n % 3 ? TEX_ROOF : TEX_TILE);
        if (n % 4 != 3) {                                // garage with a drive, often a car on it
            bx(w, gx, -0.5f, 1.7f, 3.0f, 0, 2.5f, 0, shade(wall, 0.94f), TEX_PLASTER, SOLID);
            bx(w, gx, 2.53f, 1.3f, 0.04f, 0, 2.1f, 0, 0xd8d8d2, TEX_CORR, DET | F_NOAO);
            paint(w, gx, 8.5f, 1.5f, 6.0f, 0x9c9d98, 0);
            if (n % 3 != 1) car(w, gx, 6.5f + (n % 2), 90, CARS[(n * 4) % COUNT(CARS)], n % 5 == 0);
        }
        hedge(w, -11.6f, -19.5f, 11.6f, -19.5f, 1.6f, HG); hedge(w, -11.9f, -19.5f, -11.9f, 12.5f, 1.3f, HG);
        hedge(w, -11.6f, 12.2f, gx < 0 ? gx - 2.2f : -2.5f, 12.2f, 0.9f, HG); if (gx < 0) hedge(w, -2.5f, 12.2f, 11.6f, 12.2f, 0.9f, HG); else hedge(w, 2.5f, 12.2f, gx - 2.2f, 12.2f, 0.9f, HG);
        if (i == (south ? 0 : 7)) hedge(w, 11.9f, -19.5f, 11.9f, 12.5f, 1.3f, HG);
        add_tree(w, (n & 2) ? 6.5f : -6.5f, -12.5f + (n % 3), 5.5f + (n % 4), (n % 3) ? 0x5aa040 : 0x7aa838);
        if (n % 3 == 0) bx(w, -gx * 0.9f, -15, 1.3f, 1.1f, 0, 2.1f, 0, 0x8a6a48, TEX_WOOD, DET | SOLID);                          // shed
        if (n % 4 == 1) { paint(w, 2, -10, 3.4f, 2.2f, 0xe8e8e0, 0); paint(w, 2, -10, 3.0f, 1.8f, 0x4aa3d8, 0); }             // pool
        if (n % 4 == 2) add_bush(w, 4, 9, 1.0f, 0x3f8a3a);
        if (n % 5 == 2) bx(w, -3, -9, 0.9f, 0.9f, 0.5f, 0.6f, 0, 0x30343a, TEX_WHITE, DET | F_NOAO);                              // trampoline
        add_bush(w, -5.5f, 5.2f, 0.8f, n & 1 ? 0xc85a7a : 0x3f8a3a);
        w->org = o;
    }
    lamps(w, 130, 92, 330, 92, 32, 5.2f);
    car(w, 176, 89.6f, 0, CARS[4], 0); car(w, 221, 94.5f, 180, CARS[0], 0); car(w, 262, 89.5f, 0, CARS[9], 1); car(w, 301, 94.4f, 180, CARS[6], 0);
    for (float z = -132; z < 40; z += 41) lamp(w, 129.6f, z, 180, 7);
    // water tower at the end of the street: fly between its legs
    Org o = sub(w, 334, 122, 0);
    for (int i = 0; i < 4; i++) bx(w, i & 1 ? 4.2f : -4.2f, i & 2 ? 4.2f : -4.2f, 0.3f, 0.3f, 0, 21, 0, 0x8a9098, TEX_METAL, F_COL | F_NOAO);
    bx(w, 0, 0, 4.5f, 0.15f, 11, 11.4f, 0, 0x8a9098, TEX_METAL, F_COL | F_NOAO); bx(w, 0, 0, 0.15f, 4.5f, 11, 11.4f, 0, 0x8a9098, TEX_METAL, F_COL | F_NOAO);
    bx(w, 0, 0, 0.3f, 0.3f, 0, 21, 0, 0x7d8288, TEX_METAL, F_COL | F_NOAO);
    add_cyl(w, 0, 21, 0, 5.2f, 28, 5.6f, 10, 0xd9e2e8, TEX_METAL, SOLID);
    add_cyl(w, 0, 28, 0, 5.8f, 31, 0, 10, 0x4f7a9a, TEX_WHITE, F_COL);
    add_cyl(w, 0, 20.2f, 0, 4.4f, 21, 5.2f, 10, 0xb9c4cc, TEX_METAL, 0);
    w->org = o;
}

// ----------------------------------------------------------------------------- park and football pitch south of the main road
static void park(World *w) {
    wseed(7800);
    // bandstand: fly through under its roof
    Org o = sub(w, 46, 100, 0);
    add_cyl(w, 0, 0, 0, 4.4f, 0.45f, 4.4f, 8, 0xb9b9b4, TEX_CONCRETE, F_COL);
    for (int i = 0; i < 8; i++) bx(w, cosf(i * 0.7854f) * 3.9f, sinf(i * 0.7854f) * 3.9f, 0.09f, 0.09f, 0.45f, 3.6f, 0, 0xf2f2f2, TEX_WHITE, DET | F_COL | F_NOAO);
    add_cyl(w, 0, 3.6f, 0, 4.9f, 5.6f, 0, 8, 0x3f8f7a, TEX_ROOF, F_COL);
    w->org = o;
    shadow_box(w, 46, 100, 4, 4, 0, 3.6f, 4.6f);
    // playground: slide, swing frame, sand
    decal_rect(w, 104, 68, 7, 6, 0, 0xd8c690, 255, 0);
    bx(w, 101, 68, 0.7f, 0.7f, 1.6f, 1.75f, 0, 0xd0342c, TEX_WHITE, DET | F_COL | F_NOAO);
    for (int i = 0; i < 4; i++) bx(w, 101 + (i & 1 ? 0.65f : -0.65f), 68 + (i & 2 ? 0.65f : -0.65f), 0.05f, 0.05f, 0, 2.8f, 0, 0x2e5fa3, TEX_WHITE, DET | F_NOAO);
    add_quad(w, v3(101.7f, 1.7f, 67.6f), v3(105.2f, 0.1f, 67.6f), v3(105.2f, 0.1f, 68.4f), v3(101.7f, 1.7f, 68.4f), 0xf2c230, TEX_WHITE, 1, 1, 1, DET);
    for (int s = -1; s <= 1; s += 2) bx(w, 108, 70.5f + s * 1.8f, 0.06f, 0.06f, 0, 2.5f, 0, 0x2a9d8f, TEX_WHITE, DET | F_NOAO);
    bx(w, 108, 70.5f, 0.06f, 1.9f, 2.5f, 2.62f, 0, 0x2a9d8f, TEX_WHITE, DET | F_NOAO);
    bx(w, 106, 63.5f, 1.0f, 1.0f, 0, 0.35f, 30, 0xe63946, TEX_WHITE, DET);
    // trees, benches, flower beds, lamps
    static const float T[][3] = { {34, 72, 10}, {52, 70, 8}, {74, 60, 11}, {92, 58, 9}, {114, 60, 10}, {36, 112, 9}, {70, 78, 8}, {96, 94, 12}, {74, 118, 9}, {110, 114, 10},
                                  {88, 78, 7}, {52, 116, 8}, {112, 82, 9}, {36, 90, 11} };
    for (int i = 0; i < COUNT(T); i++) add_tree(w, T[i][0], T[i][1], T[i][2], i % 4 == 0 ? 0x86a83a : i % 4 == 1 ? 0x4f9a3a : i % 4 == 2 ? 0x5fa848 : 0x3f8a40);
    bench(w, 60.4f, 74, -90); bench(w, 60.4f, 108, -90); bench(w, 84, 84.2f, 180); bench(w, 99.8f, 100, 90); bench(w, 80, 126, 0); bench(w, 30, 126, 0); bench(w, 108, 126, 0);
    static const float F[][2] = { {62, 92}, {70, 118.5f}, {94, 84}, {40, 84}, {116, 100} };
    for (int i = 0; i < COUNT(F); i++) {
        decal_disc(w, F[i][0], F[i][1], 2.6f, 2.0f, 0x6a4a34, 255, 0);
        for (int k = 0; k < 5; k++) tuft(w, F[i][0] + wrr(-1.8f, 1.8f), F[i][1] + wrr(-1.3f, 1.3f), 0.55f, k & 1 ? 0xf06a9a : (i & 1 ? 0xf2d230 : 0xf2f2f2));
    }
    lamp(w, 56, 78, 0, 4.5f); lamp(w, 56, 112, 0, 4.5f); lamp(w, 104, 122, -90, 4.5f); lamp(w, 30, 122.2f, -90, 4.5f);
    for (int i = 0; i < 26; i++) {                       // reeds around the pond, ducks on it
        float a = i * 0.2417f + wrr(-0.05f, 0.05f), r = wrr(10.5f, 12.5f);
        if (i % 6 != 5) tuft(w, 84 + cosf(a) * r, 104 + sinf(a) * r, wrr(1.1f, 1.6f), 0x8fa24a);
    }
    for (int i = 0; i < 3; i++) bx(w, 82 + i * 2.2f, 103 + (i & 1) * 1.6f, 0.22f, 0.12f, -0.85f, -0.62f, i * 40.0f, i ? 0xf2f2f2 : 0x6b4a2e, TEX_WHITE, DET | F_NOAO);
    add_rock(w, 93, 111, 1.6f, 0.7f, 0x9a968c, DET); add_rock(w, 75.5f, 97, 1.1f, 0.7f, 0x9a968c, DET);
    // ---- football pitch
    for (int k = 0; k < 6; k += 2) decal_rect(w, -29 + k * 10.0f, 96, 5, 19, 0, 0x5cab4a, 255, 0);
    const unsigned L = 0xf2f2ea;
    for (int s = -1; s <= 1; s += 2) {
        decal_rect(w, -4, 96 + s * 19.0f, 30, 0.07f, 0, L, 255, 0); decal_rect(w, -4 + s * 30.0f, 96, 0.07f, 19, 0, L, 255, 0);
        decal_rect(w, -4 + s * 20.0f, 96, 0.07f, 12, 0, L, 255, 0);
        for (int e = -1; e <= 1; e += 2) decal_rect(w, -4 + s * 25.0f, 96 + e * 12.0f, 5, 0.07f, 0, L, 255, 0);
        // goal: posts, crossbar and a net you can fly into
        Org g = sub(w, -4 + s * 30.0f, 96, s > 0 ? 180 : 0);
        for (int e = -1; e <= 1; e += 2) { bx(w, 0, e * 3.66f, 0.06f, 0.06f, 0, 2.44f, 0, 0xf2f2f2, TEX_WHITE, DET | F_COL | F_NOAO); add_card(w, 0, e * 3.66f, -2, e * 3.66f, 0, 2.44f, 0xf2f2f2, TEX_FENCE, 0); }
        bx(w, 0, 0, 0.06f, 3.72f, 2.44f, 2.56f, 0, 0xf2f2f2, TEX_WHITE, DET | F_COL | F_NOAO);
        add_card(w, -2, -3.66f, -2, 3.66f, 0, 2.44f, 0xf2f2f2, TEX_FENCE, 0);
        add_quad(w, v3(0, 2.44f, -3.66f), v3(0, 2.44f, 3.66f), v3(-2, 2.44f, 3.66f), v3(-2, 2.44f, -3.66f), 0xf2f2f2, TEX_FENCE, 3.6f, 1, 0, 0);
        w->org = g;
        float fx = -4 + s * 35.0f;
        const float p[2][2] = { {fx, 82}, {fx, 110} };
        add_fence(w, p, 2, 4.0f, 0xb4c0b4, TEX_FENCE);   // ball stop
    }
    decal_rect(w, -4, 96, 0.07f, 19, 0, L, 255, 0);
    for (int i = 0; i < 12; i++) { float a = i * 0.5236f; decal_rect(w, -4 + cosf(a) * 6, 96 + sinf(a) * 6, 0.07f, 1.62f, -a / DEG, L, 255, 0); }
    // covered stand on the north side, club house, floodlights, parking
    for (int k = 0; k < 4; k++) bx(w, -4, 74.2f - k * 0.9f, 13, 0.45f, 0, 0.45f * (k + 1), 0, k & 1 ? 0x3d6fb0 : 0xa9a59c, TEX_CONCRETE, F_COL);
    bx(w, -4, 70.6f, 13, 0.15f, 0, 4.6f, 0, 0xa9a59c, TEX_CONCRETE, SOLID); bx(w, -4, 72.6f, 13.6f, 2.6f, 4.6f, 4.8f, 0, 0x3d6fb0, TEX_CORR, SOLID | F_NOAO);
    for (int s = -1; s <= 1; s += 2) bx(w, -4 + s * 13.0f, 74.8f, 0.1f, 0.1f, 0, 4.6f, 0, 0xd8d8d8, TEX_WHITE, DET | F_COL | F_NOAO);
    house(w, 19, 69, 0, 9, 6, 1, 0xe9e2d0, 0x3d6fb0, TEX_CORR);
    static const float FL[4][2] = { {-37, 73}, {29, 73}, {-37, 119}, {29, 119} };
    for (int i = 0; i < 4; i++) {
        bx(w, FL[i][0], FL[i][1], 0.14f, 0.14f, 0, 15, 0, 0x8a9098, TEX_METAL, DET | F_COL | F_NOAO);
        bx(w, FL[i][0], FL[i][1], 1.2f, 0.25f, 15, 15.9f, 0, 0xf0f0d8, TEX_WHITE, DET | F_NOAO);
    }
    decal_rect(w, -44, 100, 2.8f, 17, 0, 0x9a9684, 255, 0);
    for (int i = 0; i < 9; i++) if (i % 4 != 2) car(w, -44, 86 + i * 3.4f, i & 1 ? 0 : 180, CARS[(i * 3 + 1) % COUNT(CARS)], i == 5);
    bench(w, -18, 117.5f, 0); bench(w, 10, 117.5f, 0);
}

// ----------------------------------------------------------------------------- bridge, river banks
static void bridge(World *w) {
    const unsigned C = 0x9c9a94, R = 0xb6402c;
    add_box(w, -60, 6.6f, 172, 4.5f, 0.4f, 36, 0, 0x6c6e74, TEX_ASPHALT, 0, 0, SOLID);
    bx(w, -60, 172, 0.07f, 36, 7.0f, 7.03f, 0, 0xe8e8e0, TEX_WHITE, DET | F_NOAO);
    for (int i = 0; i < 4; i++)
        for (int s = -1; s <= 1; s += 2) add_box(w, -60 + s * 3.6f, 1.1f, 142 + i * 20.0f, 0.5f, 5.1f, 0.5f, 0, C, TEX_CONCRETE, 0, 0, F_COL | F_NOAO);
    for (int i = 0; i < 4; i++) bx(w, -60, 142 + i * 20.0f, 4.3f, 0.6f, 5.5f, 6.2f, 0, C, TEX_CONCRETE, F_NOAO);
    for (int s = -1; s <= 1; s += 2) {
        bx(w, -60 + s * 4.3f, 172, 0.2f, 36, 6.9f, 7.25f, 0, C, TEX_CONCRETE, F_COL | F_NOAO);
        add_box(w, -60 + s * 4.4f, 7.75f, 172, 0.06f, 0.5f, 36, 0, R, TEX_WHITE, 1, 1, F_COL | F_NOAO);
    }
    for (int i = 0; i < 2; i++) {                        // portals
        float z = 157 + i * 30.0f;
        for (int s = -1; s <= 1; s += 2) add_box(w, -60 + s * 4.2f, 13, z, 0.35f, 6, 0.35f, 0, R, TEX_METAL, 0, 0, F_COL | F_NOAO);
        add_box(w, -60, 19.3f, z, 4.6f, 0.35f, 0.35f, 0, R, TEX_METAL, 0, 0, F_COL);
    }
    lamp(w, -64.9f, 100, 0, 7); lamp(w, -55.1f, 120, 180, 7); lamp(w, -64.9f, 228, 0, 7); lamp(w, -55.1f, 248, 180, 7);
}
static void riverside(World *w) {
    wseed(7900);
    // jetty with rowing boats, a boat house
    bx(w, 8, 140.5f, 1.2f, 12.5f, 0.2f, 0.38f, 0, 0x9a7a52, TEX_WOOD, SOLID | F_NOAO); bx(w, 8, 154.5f, 4.2f, 1.5f, 0.2f, 0.38f, 0, 0x9a7a52, TEX_WOOD, SOLID | F_NOAO);
    for (int i = 0; i < 8; i++) bx(w, 8 + (i & 1 ? 1.1f : -1.1f) * (i < 6 ? 1 : 3.6f), i < 6 ? 132 + (i / 2) * 8.0f : 155.6f, 0.11f, 0.11f, -3.6f, 0.75f, 0, 0x6b5138, TEX_WOOD, DET | F_NOAO);
    bx(w, 10.6f, 147, 0.55f, 1.7f, -0.98f, -0.45f, 0, 0x8a5a36, TEX_WOOD, DET | F_COL | F_NOAO); bx(w, 5.4f, 151, 0.55f, 1.7f, -0.98f, -0.45f, 6, 0xe8e8e4, TEX_WOOD, DET | F_COL | F_NOAO);
    bx(w, 14.5f, 154.3f, 0.6f, 1.9f, -0.98f, -0.4f, 80, 0x2e5fa3, TEX_WOOD, DET | F_COL | F_NOAO);
    house(w, 24, 129.6f, 180, 7, 5.5f, 1, 0x8a6a48, 0x5a5f6c, TEX_ROOF);
    for (int i = 0; i < 5; i++) add_rock(w, i < 3 ? -22 + i * 60.0f + wrr(-8, 8) : 180 + (i - 3) * 70.0f, 170 + wrr(-14, 14), wrr(3.3f, 4.6f), 1.0f, 0x8f8a80, F_COL);   // boulders in the river
    for (int i = 0; i < 90; i++) {                       // reeds along both banks
        float x = wrr(-330, 330), s = wrnd() < 0.5f ? -1 : 1;
        if (fabsf(x + 60) < 9 || (fabsf(x - 8) < 6 && s < 0) || vnoise(x / 17.0f, s * 5 + 9.5f) < 0.42f) continue;
        tuft(w, x, 170 + s * wrr(27.6f, 31.0f), wrr(1.1f, 1.7f), 0x8fa24a);
    }
    for (int i = 0; i < 22; i++) {                       // willows and alders on the banks
        float x = -340 + i * 31.0f + wrr(-9, 9), s = (i & 1) ? -1 : 1, z = 170 + s * wrr(36, 40);
        if (fabsf(x + 60) < 16 || (x > -50 && x < 130 && s < 0) || (x > 320 && s < 0)) continue;
        add_tree(w, x, z, wrr(7, 11), i % 3 ? 0x7aa844 : 0x5f9a3a);
    }
}

// ----------------------------------------------------------------------------- the farm in the north-west
static void cow(World *w, float x, float z, float yaw, unsigned rgb) {
    Org o = sub(w, x, z, yaw);
    bx(w, 0, 0, 0.95f, 0.33f, 0.62f, 1.35f, 0, rgb, TEX_WHITE, DET | F_COL);
    bx(w, 1.15f, 0, 0.3f, 0.2f, 0.9f, 1.45f, 0, shade(rgb, 0.8f), TEX_WHITE, DET | F_NOAO);
    for (int s = -1; s <= 1; s += 2) bx(w, s * 0.68f, 0, 0.12f, 0.3f, 0, 0.62f, 0, shade(rgb, 0.6f), TEX_WHITE, DET | F_NOAO);
    w->org = o;
}
static void farm(World *w) {
    wseed(7100);
    const unsigned RED = 0xa8442f, STRAW = 0xd9c070;
    // the barn: both gable ends stand open, fly through it
    Org o = sub(w, -240, -294, 0);
    for (int s = -1; s <= 1; s += 2) {
        bx(w, 0, s * 6.3f, 11, 0.2f, 0, 6, 0, RED, TEX_WOOD, SOLID);
        for (int e = -1; e <= 1; e += 2) bx(w, s * 10.8f, e * 4.4f, 0.2f, 2.1f, 0, 6, 0, RED, TEX_WOOD, F_COL);
        bx(w, s * 10.8f, 0, 0.2f, 2.3f, 4.6f, 6, 0, 0xe8e2d0, TEX_WOOD, F_COL | F_NOAO);
    }
    add_roof(w, 0, 6, 0, 11.7f, 7.2f, 4.4f, 0, 0x6f737a, TEX_CORR, SOLID);
    bx(w, -4, 4.7f, 3.4f, 1.2f, 0, 2.4f, 0, STRAW, TEX_GROUND, DET | F_COL); bx(w, 5, -4.8f, 2.2f, 1.1f, 0, 1.2f, 0, STRAW, TEX_GROUND, DET | F_COL);
    w->org = o;
    // open cattle shed, farmhouse, silos
    o = sub(w, -206, -304, 0);
    bx(w, 0, -4.4f, 11, 0.15f, 0, 3.6f, 0, 0x9aa39a, TEX_CORR, SOLID);
    for (int s = -1; s <= 1; s += 2) bx(w, s * 10.9f, 0, 0.15f, 4.4f, 0, 3.8f, 0, 0x9aa39a, TEX_CORR, F_COL);
    for (int i = 0; i < 4; i++) bx(w, -10.5f + i * 7.0f, 4.3f, 0.12f, 0.12f, 0, 4.3f, 0, 0x6b5138, TEX_WOOD, DET | F_COL | F_NOAO);
    bx(w, 0, 0, 11.4f, 4.9f, 4.3f, 4.5f, 0, 0x7d6a5a, TEX_CORR, SOLID | F_NOAO);
    cow(w, -5, -1.5f, 80, 0xf0ece0); cow(w, 2, -2, 100, 0x3a2a22); bx(w, 7, -3, 1.2f, 0.6f, 0, 1.1f, 0, STRAW, TEX_GROUND, DET | F_COL);
    w->org = o;
    house(w, -200, -256, 0, 11, 8, 2, 0xf2ead8, 0xa8443a, TEX_TILE);
    hedge(w, -210, -246, -190, -246, 1.2f, 0x356f30); hedge(w, -210.5f, -246, -210.5f, -262, 1.2f, 0x356f30);
    for (int i = 0; i < 3; i++) {
        float x = -262 + (i == 2 ? 6.5f : 0), z = -279 + i * 6.4f - (i == 2 ? 9.5f : 0), h = 11 + i * 1.5f;
        add_cyl(w, x, 0, z, 2.7f, h, 2.7f, 8, i == 1 ? 0xc9ced2 : 0xb4bcc2, TEX_METAL, SOLID);
        add_cyl(w, x, h, z, 2.9f, h + 2.0f, 0, 8, 0x8a9098, TEX_WHITE, F_COL);
    }
    // tractor with a trailer of bales, a stack of bales, bales left on the stubble field
    o = sub(w, -222, -272, 15);
    bx(w, 0, 0, 1.7f, 0.95f, 0, 1.3f, 0, 0x1b1d21, TEX_WHITE, DET | F_NOAO); bx(w, 0.6f, 0, 1.3f, 0.6f, 1.0f, 1.75f, 0, 0x2f7d4f, TEX_METAL, DET | SOLID);
    bx(w, -0.8f, 0, 0.75f, 0.8f, 1.3f, 2.7f, 0, 0x27303c, TEX_WHITE, DET | F_NOAO); bx(w, -0.8f, 0, 0.85f, 0.9f, 2.7f, 2.8f, 0, 0x2f7d4f, TEX_WHITE, DET | F_NOAO);
    bx(w, -5.2f, 0, 2.6f, 1.1f, 0.6f, 1.0f, 0, 0x6b5138, TEX_WOOD, DET | SOLID); bx(w, -5.2f, 0, 2.4f, 1.0f, 1.0f, 2.3f, 0, STRAW, TEX_GROUND, DET | F_NOAO);
    w->org = o;
    for (int i = 0; i < 5; i++) bx(w, -226 + (i % 3) * 2.6f + (i > 2 ? 1.3f : 0), -284, 1.2f, 0.65f, i > 2 ? 1.25f : 0, i > 2 ? 2.5f : 1.25f, 0, STRAW, TEX_GROUND, DET | F_COL);
    for (int i = 0; i < 14; i++) bx(w, wrr(-330, -180), wrr(-352, -322), 1.2f, 0.65f, 0, 1.25f, wrr(0, 180), STRAW, TEX_GROUND, DET | F_COL);
    // paddock with cows, a trough and a shelter; the pond with reeds
    { static const float p[][2] = { {-300, -262}, {-256, -262}, {-256, -226}, {-300, -226}, {-300, -262} }; add_fence(w, p, COUNT(p), 1.3f, 0x9a7a52, TEX_BARS); }
    static const unsigned COWS[] = { 0xf0ece0, 0x3a2a22, 0x8a5a36, 0xf0ece0, 0x2a2624 };
    for (int i = 0; i < 6; i++) cow(w, wrr(-296, -260), wrr(-258, -230), wrr(0, 360), COWS[i % 5]);
    bx(w, -258.5f, -244, 0.4f, 1.4f, 0, 0.6f, 0, 0x7d8288, TEX_METAL, DET | F_COL);
    bx(w, -293, -231, 3, 2, 2.3f, 2.5f, 0, 0x7d6a5a, TEX_CORR, DET | SOLID | F_NOAO); for (int i = 0; i < 4; i++) bx(w, -293 + (i & 1 ? 2.8f : -2.8f), -231 + (i & 2 ? 1.8f : -1.8f), 0.08f, 0.08f, 0, 2.3f, 0, 0x6b5138, TEX_WOOD, DET | F_NOAO);
    for (int i = 0; i < 20; i++) { float a = i * 0.314f; if (i % 5 != 4) tuft(w, -292 + cosf(a) * wrr(10, 12), -296 + sinf(a) * wrr(10, 12), wrr(1.1f, 1.6f), 0x8fa24a); }
    add_tree(w, -280, -306, 10, 0x7aa844); add_tree(w, -305, -288, 9, 0x5f9a3a); add_tree(w, -214, -252, 9, 0x4f9a3a); add_tree(w, -188, -266, 8, 0x5fa040);
    bx(w, -170, -330, 0.05f, 0.05f, 0, 2.0f, 0, 0x6b5138, TEX_WOOD, DET | F_NOAO); bx(w, -170, -330, 0.8f, 0.07f, 1.35f, 1.6f, 0, 0xb5462f, TEX_WHITE, DET | F_NOAO);     // scarecrow
    bx(w, -170, -330, 0.16f, 0.16f, 1.75f, 2.1f, 0, STRAW, TEX_WHITE, DET | F_NOAO);
    // the orchard: rows of apple trees
    for (int r = 0; r < 3; r++)
        for (int k = 0; k < 5; k++) add_tree(w, -160 + k * 17.0f + wrr(-1, 1), -244 + r * 20.0f + wrr(-1, 1), wrr(10, 13), (r + k) % 3 ? 0x5aa83a : 0x86a83a);
    { static const float p[][2] = { {-64, -266}, {-106, -266.5f}, {-150, -266}, {-192, -265} }; powerline(w, p, COUNT(p)); }
}

// ----------------------------------------------------------------------------- south bank: radio tower, chapel, camp site
static void south_bank(World *w) {
    wseed(8000);
    world_at(w, -170, 230, 0);
    for (int i = 0; i < 10; i++) add_box(w, 0, 5 + i * 10.0f, 0, 0.8f, 5, 0.8f, 0, (i & 1) ? 0xf2f2f2 : 0xd0342c, TEX_METAL, 0, 0, F_COL | F_NOAO);
    add_box(w, 0, 60, 0, 2.2f, 0.15f, 2.2f, 0, 0x60656c, TEX_METAL, 0, 0, F_COL);
    for (int i = 0; i < 4; i++) bx(w, i & 1 ? 2.0f : -2.0f, i & 2 ? 2.0f : -2.0f, 0.05f, 0.05f, 60.15f, 64, 0, 0xd8d8d8, TEX_WHITE, DET | F_NOAO);
    add_cyl(w, 1.9f, 38, 0, 1.2f, 38.5f, 1.2f, 8, 0xe8e8e8, TEX_WHITE, 0); add_cyl(w, -1.9f, 46, 0, 1.0f, 46.5f, 1.0f, 8, 0xe8e8e8, TEX_WHITE, 0);
    bx(w, 6, -5, 2.4f, 1.8f, 0, 2.8f, 0, 0xb9b6ae, TEX_CONCRETE, SOLID); bx(w, 6, -3.17f, 0.5f, 0.04f, 0, 2.0f, 0, 0x4d525a, TEX_METAL, DET | F_NOAO);
    world_at_reset(w);
    shadow_box(w, -170, 230, 0.8f, 0.8f, 0, 0, 100);
    { static const float p[][2] = { {-158, 233}, {-158, 218}, {-182, 218}, {-182, 242}, {-158, 242}, {-158, 239} }; add_fence(w, p, COUNT(p), 2.4f, 0xc9ced2, TEX_FENCE); }
    // chapel with a spire, a walled graveyard
    Org o = sub(w, 44, 250, 90);
    add_box(w, 0, 3.25f, 0, 8, 3.25f, 4.5f, 0, 0xf0ece0, TEX_HOUSE, 4, 13, SOLID);
    add_roof(w, 0, 6.5f, 0, 8.4f, 4.9f, 4.0f, 0, 0x555a66, TEX_ROOF, F_COL);
    bx(w, -10, 0, 2.2f, 2.2f, 0, 13, 0, 0xe6e0d0, TEX_PLASTER, SOLID);
    Org o2 = sub(w, -10, 0, 45);
    add_cyl(w, 0, 13, 0, 3.4f, 21, 0, 4, 0x555a66, TEX_ROOF, F_COL);
    w->org = o2;
    bx(w, -12.23f, 0, 0.04f, 0.6f, 0, 2.3f, 0, 0x6b4a2e, TEX_WOOD, DET | F_NOAO);
    for (int i = 0; i < 10; i++) bx(w, 2 + (i % 5) * 2.6f, 8.5f + (i / 5) * 3.0f, 0.3f, 0.09f, 0, 0.55f + 0.2f * (i % 3), 0, 0xa9a59c, TEX_ROCK, DET);
    bx(w, 2, 15.5f, 10, 0.25f, 0, 1.0f, 0, 0xa39f96, TEX_ROCK, DET | F_COL); bx(w, 12.2f, 10.5f, 0.25f, 5.2f, 0, 1.0f, 0, 0xa39f96, TEX_ROCK, DET | F_COL);
    w->org = o;
    fir(w, 34, 268, 11, 2); fir(w, 56, 240, 12, 2); add_tree(w, 60, 262, 10, 0x4f9a3a);
    // camp site on the bank
    static const unsigned TENT[] = { 0xe07b28, 0x2a9d8f, 0xd0342c, 0x4a6fa5 };
    for (int i = 0; i < 4; i++) add_roof(w, 118 + i * 9.0f + wrr(-1, 1), 0, 218 + (i & 1) * 6.0f, 1.7f, 1.4f, 1.5f, wrr(0, 180), TENT[i], TEX_WHITE, DET | F_COL);
    car(w, 152, 226, 30, 0xf0f0f0, 1); bx(w, 133, 228, 0.9f, 0.45f, 0, 0.75f, 10, 0xb89a6a, TEX_WOOD, DET | F_COL);
    add_rock(w, 128, 213, 0.5f, 0.6f, 0x5a5650, DET); bx(w, 128, 213, 0.25f, 0.25f, 0, 0.5f, 30, 0xf07a1a, TEX_WHITE, DET | F_NOAO);
    add_tree(w, 110, 226, 9, 0x5f9a3a); add_tree(w, 160, 216, 10, 0x7aa844);
    { static const float p[][2] = { {-66, 230}, {-66, 262}, {-66, 296} }; powerline(w, p, COUNT(p)); }
}

// ----------------------------------------------------------------------------- nature: forest, hedgerows, hills, tall grass
static const float ZONE[][4] = {       // x0, x1, z0, z1: plots where nothing random is planted
    {-60, 132, -150, 42}, {128, 306, -90, 42}, {96, 340, -356, -152}, {34, 124, -220, -154}, {-76, 48, -296, -178}, {-312, -180, -314, -220},
    {-174, -80, -254, -194}, {124, 346, 50, 134}, {-52, 124, 50, 134}, {-190, -150, 210, 250}, {24, 72, 232, 284}, {104, 166, 208, 234},
};
static int built(float x, float z, float margin) {
    for (int i = 0; i < COUNT(ZONE); i++)
        if (x > ZONE[i][0] - margin && x < ZONE[i][1] + margin && z > ZONE[i][2] - margin && z < ZONE[i][3] + margin) return 1;
    return on_road(x, z, margin);
}
static void nature(World *w) {
    // the forest: big pines and firs over a filler of young trees, logs, a cabin in the big glade
    wseed(7001);
    for (float gz = -184; gz < 126; gz += 13.0f)
        for (float gx = -360; gx < -80; gx += 13.0f) {
            float x = gx + wrr(0, 10), z = gz + wrr(0, 10), f = forest(x, z), r = wrnd();
            if (f < 0.5f) continue;
            if (r < 0.18f) add_pine(w, x, z, wrr(22, 32));
            else if (r < 0.85f) fir(w, x, z, wrr(20, 30), 2);
            else add_tree(w, x, z, wrr(16, 22), 0x6a9a3a);
        }
    house(w, -222, -56, 160, 7, 5.5f, 1, 0x8a6a48, 0x4a4f44, TEX_ROOF);                               // forester's cabin
    for (int i = 0; i < 4; i++) bx(w, -206 + (i % 2) * 2.3f, -58 - (i / 2) * 0.9f, 1.0f, 0.42f, 0, 0.8f, 6, 0x8a6a48, TEX_WOOD, DET | F_COL);   // stacked logs
    bx(w, -212, -40, 0.9f, 0.45f, 0, 0.75f, 30, 0xb89a6a, TEX_WOOD, DET | F_COL); bench(w, -212.6f, -38.6f, 210); add_rock(w, -207, -36, 0.6f, 0.6f, 0x5a5650, DET);
    for (int i = 0; i < 12; i++) {                       // fallen logs and boulders along the trail
        const float *a = TRAIL[1 + i % 4], *b = TRAIL[2 + i % 4];
        float t = wrnd(), x = a[0] + (b[0] - a[0]) * t + wrr(-9, 9), z = a[1] + (b[1] - a[1]) * t + wrr(-9, 9);
        if (on_road(x, z, 2.5f)) continue;
        if (i & 1) bx(w, x, z, wrr(1.8f, 3.2f), 0.25f, 0, 0.5f, wrr(0, 180), 0x6b4a2e, TEX_WOOD, DET | F_COL); else add_rock(w, x, z, wrr(0.9f, 1.8f), 0.7f, 0x8a8a80, DET);
    }
    // hedgerow trees and bushes along the field edges on the open land
    wseed(7002);
    for (float gx = -512; gx <= 512; gx += 64)
        for (float z = -470; z < 400; z += 15) {
            float x = gx + wrr(-1.5f, 1.5f), zz = z + wrr(-5, 5), ca[3], cb[3], r = wrnd();
            if (hill_mask(x, zz) > 0.5f || built(x, zz, 6) || forest(x, zz) > 0.05f || fabsf(zz - 170) < 44) continue;
            if (field(gx - 8, zz, ca) == 0 && field(gx + 8, zz, cb) == 0) continue;
            if (r < 0.22f) add_tree(w, x, zz, wrr(6, 11), r < 0.1f ? 0x4f9a3a : 0x5f9440);
            else if (r < 0.55f) add_bush(w, x, zz, wrr(1.0f, 2.0f), 0x3f7a34);
        }
    // the hills: woods of plain cones, lone trees, boulders on the steep slopes
    wseed(7003);
    for (float gz = -1000; gz < 1000; gz += 34)
        for (float gx = -1000; gx < 1000; gx += 34) {
            float x = gx + wrr(0, 30), z = gz + wrr(0, 30), m = hill_mask(x, z), r = wrnd();
            V3 n;
            if (m < 0.04f || built(x, z, 8)) continue;
            float h = terrain_h(w, x, z, &n);
            if (h < 0.3f) continue;
            if (n.y < 0.84f) { if (r < 0.30f) add_rock(w, x, z, wrr(2.5f, 6.0f), wrr(0.6f, 1.0f), 0x9a958c, r < 0.12f ? 0 : DET); continue; }
            if (r > (wood(x, z) > 0.5f ? 0.70f : 0.07f) * (1.15f - 0.75f * m)) continue;
            fir(w, x, z, wrr(9, 17), 0);
        }
    for (int i = 0; i < 16; i++) {                       // the crag is strewn with rock
        float a = wrr(0, 6.28f), d = wrr(20, 150), x = 590 + cosf(a) * d, z = 540 + sinf(a) * d;
        add_rock(w, x, z, wrr(4, 9), wrr(0.7f, 1.1f), 0x9a958c, 0);
    }
    // tall grass and bushes where the flying happens
    wseed(7004);
    for (int i = 0; i < 300; i++) {
        float x = wrr(-78, 340), z = wrr(-300, 134), k = vnoise(x / 21.0f + 3.3f, z / 21.0f + 8.1f);
        if (k < 0.5f || on_road(x, z, 1.0f)) continue;
        if ((x > 180 && x < 301 && z > -85 && z < 1) || (x > 104 && x < 334 && z > -350 && z < -216) || (x > 129 && x < 167 && z > 8 && z < 38)) continue;   // paved
        if ((x > -38 && x < 31 && z > 73 && z < 119) || (x > 46 && x < 62 && z > -110 && z < 16) || (x > 40 && x < 116 && z > -212 && z < -160)) continue;   // pitch, runway, depot
        if ((fabsf(x) < 4 && fabsf(z) < 4) || (x > 66 && x < 102 && z > 90 && z < 120) || (x > 128 && x < 344 && z > 52 && z < 132 && k < 0.8f)) continue;
        if (wrnd() < 0.07f && !built(x, z, -6)) add_bush(w, x, z, wrr(0.7f, 1.5f), 0x4c8a36);
        else tuft(w, x, z, wrr(0.45f, 0.95f), k > 0.72f ? 0xc9c070 : 0x8fb850);
    }
}

// ----------------------------------------------------------------------------- landmarks on the hills
static void turbine(World *w, float x, float z, float yaw) {
    Org o = sub(w, x, z, yaw);
    add_cyl(w, 0, -3, 0, 2.2f, 62, 1.2f, 6, 0xf0f0f0, TEX_WHITE, SOLID);
    bx(w, 0, 0.6f, 1.5f, 3.0f, 61.5f, 64.2f, 0, 0xe8e8e8, TEX_WHITE, F_COL | F_NOAO);
    for (int k = 0; k < 3; k++) {
        float a = k * 2.0944f + 0.4f, c = cosf(a), s = sinf(a);
        add_quad(w, v3(-s * 1.2f, 62.8f + c * 1.2f, 3.8f), v3(c * 27 - s * 0.3f, 62.8f + s * 27 + c * 0.3f, 3.8f), v3(c * 27 + s * 0.3f, 62.8f + s * 27 - c * 0.3f, 3.8f),
                 v3(s * 1.2f, 62.8f - c * 1.2f, 3.8f), 0xf4f4f4, TEX_WHITE, 1, 1, 1, 0);
    }
    w->org = o;
}

// ----------------------------------------------------------------------------- freestyle: things worth flying around
// a ruined aqueduct: tall arches to thread, a broken span to gap, a deck to skim
static void aqueduct(World *w, float x0, float z, float yaw, int n) {
    Org o = sub(w, x0, z, yaw);
    const unsigned C = 0xc9b79a;
    for (int i = 0; i <= n; i++) {
        float x = i * 13.0f, top = (i == 3 || i == 4) ? 9.5f : 22;           // two piers broken off
        bx(w, x, 0, 1.6f, 2.4f, -1, top, 0, shade(C, wrr(0.9f, 1.05f)), TEX_BRICK, SOLID);
        if (i < n && i != 3) bx(w, x + 6.5f, 0, 6.5f, 2.4f, 17.5f, 22, 0, C, TEX_BRICK, SOLID);   // the span above the arch
    }
    for (int i = 0; i < 4; i++) add_rock(w, 3 * 13.0f + wrr(-6, 8), wrr(-5, 5), wrr(1.2f, 2.4f), 0.7f, 0xb5a488, DET);   // rubble of the fallen span
    w->org = o;
}
// a giant old oak standing alone: dive along its trunk, orbit its crown
static void oak(World *w, float x, float z, float h) {
    add_tree(w, x, z, h, 0x4f8f34);
}
// an air-race pylon: the campaign's slalom and hairpin markers on the open strip north of the container yard
static void pylon(World *w, float x, float z) {
    const float H = 20;
    world_at(w, x, z, 0);
    for (int k = 0; k < 3; k++) {                         // red, white, red; 6 sides keep it cheap
        float y0 = k * H / 3, y1 = (k + 1) * H / 3, r0 = 1.6f - 0.8f * k / 3, r1 = 1.6f - 0.8f * (k + 1) / 3;
        add_cyl(w, 0, k ? y0 : -0.5f, 0, r0, y1, r1, 6, k & 1 ? 0xf4f4f0 : 0xe8402a, TEX_WHITE, F_NOAO);
    }
    add_cyl(w, 0, H, 0, 0.8f, H + 1.6f, 0, 6, 0xe8402a, TEX_WHITE, F_NOAO);
    add_col(w, 0, H * 0.5f, 0, 1.25f, H * 0.5f + 0.7f, 1.25f, 0);
    world_at_reset(w);
    shadow_box(w, x, z, 1.1f, 1.1f, 0, 0, H);
}

// ----------------------------------------------------------------------------- everything
static void build(World *w) {
    // ground paint first (decals are drawn in this order): plots, then roads and their markings
    decal_rect(w, 188, -283, 84, 67, 0, 0x8c8f93, 255, 1);     // town pavement
    decal_rect(w, 303, -287, 31, 57, 0, 0x60636a, 255, 1);     // supermarket car park
    decal_rect(w, 240, -42, 60, 43, 0, 0x7d7f84, 255, 1);      // container yard apron
    decal_rect(w, 148, 23, 19, 15, 0, 0x8d8f92, 255, 1);       // petrol station forecourt
    decal_rect(w, -20, -240, 25, 15, 0, 0x8b8880, 255, 1);     // bando slab
    decal_rect(w, 78, -186, 37, 25, 0, 0x85868a, 255, 1);      // depot yard
    decal_rect(w, 54, -47, 6.5f, 62, 0, 0x8fbf58, 150, 1);     // mown runway
    decal_rect(w, -4, 96, 33, 22, 0, 0x4e9a40, 255, 1);        // football pitch
    roads(w);
    airfield(w); petrol(w); yard(w); bando(w, -20, -240); industry(w); city(w); site(w); suburb(w); park(w);
    bridge(w); riverside(w); farm(w); south_bank(w);
    turbine(w, -250, -700, 20); turbine(w, -20, -705, 35); turbine(w, 220, -698, 10);
    nature(w);
    aqueduct(w, 200, 262, 0, 10);
    oak(w, -40, -70, 30); oak(w, 150, 150, 28); oak(w, -150, 160, 26); oak(w, 330, -130, 30);
    for (int i = 0; i < 5; i++) pylon(w, 170 + i * 30.0f, -118);
    world_at_reset(w);
}

const MapDef MAP_OUTSKIRTS = {
    .name = "Outskirts",
    .env = {
        .fog = {0.74f, 0.83f, 0.92f}, .fog_density = 0.0011f,
        .sky_mid = {0.46f, 0.67f, 0.93f}, .sky_zenith = {0.20f, 0.44f, 0.86f},
        .sun = {0.449f, 0.799f, 0.400f}, .sun_rgb = {1.0f, 0.98f, 0.88f},
        .ambient = 0.52f, .diffuse = 0.48f, .shadow = 0.37f,
        .clouds = 22, .stars = 0, .night = 0, .detail_range = 120.0f,
        .mountain = {0xa5b6cd, 0x8fa3bf},
    },
    .cell = 8.0f, .height = height, .ground_rgb = ground_rgb, .build = build,
    .tracks = TRACKS, .ntracks = 3, .spawns = SPAWNS, .nspawns = 7, .levels = LEVELS, .nlevels = COUNT(LEVELS),
    .water_alpha = 215, .water_y = -0.8f, .water_rgb = 0x3d7ab8,
};
