// map_japan.c - "Japan": a spring valley under a snow-capped volcano. A temple with a five-storey pagoda and a
// two-storey gate (sanmon), a line of vermilion torii climbing the shrine hill, a castle keep on a stone-walled
// mound in its moat, a bamboo grove with a slalom lane, a red arched bridge on the river, a lake with a great
// torii standing in the water, a village street, flooded rice paddies and a shinkansen viaduct across the valley.
#include "world.h"

#define DEG 0.01745329252f
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define DET F_DETAIL

// ----------------------------------------------------------------------------- key places
#define PG_X 40.0f          // pagoda (the menu camera orbits it)
#define PG_Z -60.0f
#define SM_Z 30.0f          // sanmon in the temple's south wall, at (PG_X, SM_Z)
#define HL_Z -132.0f        // main hall
#define CAS_X -384.0f       // castle mound: square plateau |dx|,|dz| <= 48 at CAS_TOP, on the terrain grid
#define CAS_Z -64.0f
#define CAS_TOP 24.0f
#define LAKE_X 430.0f
#define LAKE_Z 170.0f
#define LAKE_R 95.0f
#define GT_X 400.0f         // the great torii in the lake
#define GT_Z 165.0f
#define VIA_Z 290.0f        // shinkansen viaduct along this line, deck top at VIA_Y
#define VIA_Y 19.0f
#define BR_Z 92.0f          // red arched bridge at (PG_X, BR_Z), over the river
#define ST_Z 168.0f         // village street centre line
#define VT_X -56.0f         // the village torii at (VT_X, ST_Z)

// the torii path climbing the shrine hill (x, z, yaw of travel), 7.5 m apart
static const float TORII[][3] = {
    {140.0f, -20.0f, -58.0f}, {146.3f, -24.0f, -57.7f}, {152.7f, -28.0f, -57.6f}, {159.0f, -32.0f, -57.9f},
    {165.4f, -36.0f, -58.4f}, {171.8f, -39.9f, -59.0f}, {178.3f, -43.6f, -61.9f}, {185.0f, -47.0f, -62.9f},
    {191.6f, -50.5f, -62.2f}, {198.2f, -54.1f, -60.0f}, {204.6f, -58.0f, -56.1f}, {210.6f, -62.5f, -50.7f},
    {216.3f, -67.4f, -47.9f}, {221.7f, -72.5f, -45.1f}, {226.9f, -78.0f, -42.2f}, {231.8f, -83.7f, -39.1f},
    {236.4f, -89.6f, -35.6f}, {240.5f, -95.8f, -31.3f}, {244.0f, -102.5f, -25.0f}, {246.9f, -109.4f, -20.9f},
    {249.5f, -116.5f, -18.7f}, {251.8f, -123.6f, -18.5f}, {254.3f, -130.6f, -20.3f}, {257.1f, -137.6f, -21.4f},
    {259.7f, -144.6f, -19.8f}, {262.2f, -151.7f, -20.1f}, {264.9f, -158.7f, -22.5f}, {268.0f, -165.5f, -27.5f},
    {271.9f, -171.9f, -35.7f}, {276.7f, -177.7f, -42.2f}, {282.0f, -183.0f, -47.6f}, {287.7f, -187.9f, -52.4f},
    {293.8f, -192.2f, -56.6f}, {300.2f, -196.1f, -60.8f}, {307.0f, -199.2f, -69.6f}, {314.2f, -201.5f, -75.1f},
    {321.5f, -203.3f, -76.8f}, {328.7f, -205.1f, -74.8f},
};
// the slalom lane through the bamboo grove
static const float LANE[][2] = { {-80, -184}, {-95, -198}, {-118, -222}, {-125, -252}, {-150, -270}, {-158, -300}, {-185, -315},
                                 {-192, -345}, {-220, -358}, {-240, -390}, {-252, -420} };
static const float RIVER[][2] = { {-1030, 150}, {-700, 125}, {-480, 108}, {-250, 100}, {-60, 88}, {40, 92}, {150, 110},
                                  {260, 140}, {360, 160}, {500, 190}, {620, 228}, {800, 268}, {1030, 300} };

// ----------------------------------------------------------------------------- tracks, levels, spawns
#define FR(x, z, yaw, w, h) {x, z, yaw, (h) * 0.5f + 0.3f, w, h, GATE_FRAME}
#define HP(x, z, yaw, cy, w, h) {x, z, yaw, cy, w, h, GATE_HOOP}
#define CG(x, z, yaw, cy, w, h, t) {x, z, yaw, (cy) - CAS_TOP, w, h, t, 1, CAS_X, CAS_Z}          // castle: cy = absolute height
#define SANMON(yaw, w, h) {PG_X, SM_Z, yaw, 4.7f, w, h, GATE_WINDOW}
#define BRIDGE_UNDER(yaw) {PG_X, BR_Z, yaw, 4.0f, 6.0f, 3.6f, GATE_HOOP}                         // river bed -1.6, water 0
// campaign levels: every gate at least 12 x 8 (pads 12 x 12); frames stand 1.5 m clear of the ground
#define FL(x, z, yaw, w, h) {x, z, yaw, (h) * 0.5f + 1.5f, w, h, GATE_FRAME}
#define TH(i) {TORII[i][0], TORII[i][1], TORII[i][2], 14.0f, 12.0f, 8.0f, GATE_HOOP}           // hoop over a torii of the path
#define BRIDGE_OVER(yaw) {PG_X, BR_Z, yaw, 15.0f, 12.0f, 8.0f, GATE_HOOP}                       // over the red bridge's deck
#define GREAT_TORII(yaw) {GT_X, GT_Z, yaw, 7.2f, 12.0f, 8.0f, GATE_WINDOW}                      // lake bed -2.2; opening 12.8 wide
static const Track TRACKS[] = {
    { "Temple Loop", "Medium. Pagoda, temple gate, under the red bridge.", 3, 1, 0, 0, -34, 8, {
        FR(16, -24, -34, 6.0f, 4.4f), FR(40, -96, -90, 6.0f, 4.4f), FR(96, -50, 180, 6.0f, 4.4f), SANMON(180, 5.6f, 6.6f),
        HP(75, 97.7f, 81, 4.0f, 6.0f, 3.6f), BRIDGE_UNDER(90), HP(0, 89.6f, 92, 4.0f, 6.0f, 3.6f), HP(-10, 42, 0, 6.0f, 6.0f, 4.4f) } },
    { "Moat Sprint", "Easy. Skim the castle moat, 3 laps.", 3, 1, -288, 10, -10, 8, {
        CG(-304, -20, 0, 2.4f, 6.0f, 4.0f, GATE_HOOP), CG(-304, -110, 0, 2.4f, 6.0f, 4.0f, GATE_HOOP),
        CG(-340, -144, 90, 2.4f, 6.0f, 4.0f, GATE_HOOP), CG(-430, -144, 90, 2.4f, 6.0f, 4.0f, GATE_HOOP),
        CG(-464, -110, 180, 2.4f, 6.0f, 4.0f, GATE_HOOP), CG(-464, -20, 180, 2.4f, 6.0f, 4.0f, GATE_HOOP),
        CG(-430, 16, -90, 2.4f, 6.0f, 4.0f, GATE_HOOP), CG(-340, 16, -90, 2.4f, 6.0f, 4.0f, GATE_HOOP) } },
};
// AB: a gate at an absolute height (measured from the castle plateau, which is level at CAS_TOP)
#define AB(x, z, yaw, cy, w, h, t) CG(x, z, yaw, cy, w, h, t)
// campaign levels 18-24: each starts up on a landmark (the last field, sy = height of the start above the ground)
static const Track LEVELS[] = {
    // 18: off the pagoda's top roof (39.4 m), a clockwise corkscrew down round it (radius 26-30 m), out over the wall
    { "Pagoda Spiral", "Step off the pagoda roof, corkscrew down round it and leap the temple wall.", 1, 0, 35, -60, 90, 10, {
        HP(12, -60, 90, 33.0f, 12, 8), HP(40, -86, -90, 27.0f, 12, 8), HP(66, -60, 180, 21.0f, 12, 8), HP(40, -34, 90, 15.0f, 12, 8),
        HP(10, -60, 0, 10.0f, 12, 8), HP(40, -90, -90, 8.0f, 12, 8), HP(70, -60, 180, 6.0f, 12, 8), HP(74, 30, 180, 12.0f, 12, 8), BRIDGE_OVER(180),
        FL(40, 140, 180, 12, 8) }, 40.0f },
    // 19: off the sanmon roof (24 m), over the east wall, then skim the roofs of the torii tunnel up to the hill shrine
    { "Thousand Torii", "Leap off the temple gate and skim the torii tunnel up to the hill shrine.", 1, 0, 50.5f, 30, -60, 11, {
        HP(118, -8, -60, 14.0f, 12, 8), TH(4), TH(8), TH(12), TH(16), TH(20), TH(24), TH(28), TH(32), TH(36),
        HP(347, -210, -75, 17.0f, 12, 8) }, 24.6f },
    // 20: off the main hall roof (22 m), over the west wall, the slalom lane, then burst out over the bamboo
    { "Bamboo Slalom", "Dive off the temple hall, weave the bamboo lane and burst out above it.", 1, 0, 30.5f, -132, 94, 11, {
        HP(-40, -126, 94, 9.0f, 12, 8),
        FL(-106.5f, -210, 43.8f, 12, 8), FL(-121.5f, -237, 13.1f, 12, 8), FL(-137.5f, -261, 54.2f, 12, 8),
        FL(-154, -285, 14.9f, 12, 8), FL(-171.5f, -307.5f, 60.9f, 12, 8), FL(-188.5f, -330, 13.1f, 12, 8),
        FL(-206, -351.5f, 65.1f, 12, 8), FL(-230, -374, 32.0f, 12, 8), HP(-250, -414, 20, 9.0f, 12, 8),
        HP(-262, -448, 12, 26.0f, 12, 8) }, 22.8f },
    // 21: off the village torii (10.6 m), over the red bridge, low along the river, over the footbridges, through the great torii, round the lake
    { "River Run", "Launch off the village torii, hop the red bridge, skim the river, thread the great torii.", 1, 0, VT_X, ST_Z, -38, 13, {
        HP(5, 90.6f, -92, 6.6f, 12, 8), BRIDGE_OVER(-90),
        HP(95, 101, -99, 6.6f, 12, 8), HP(150, 110, -102, 13.6f, 12, 8),
        HP(205, 125, -105, 6.6f, 12, 8), HP(258, 138, -104, 13.6f, 12, 8), HP(310, 150, -101, 6.6f, 12, 8), GREAT_TORII(-90),
        HP(480, 150, -60, 7.2f, 12, 8), HP(470, 222, 170, 7.2f, 12, 8), HP(400, 238, 90, 7.2f, 12, 8), HP(350, 205, 60, 5.5f, 12, 8),
        FL(300, 200, 90, 12, 8) }, 11.0f },
    // 22: off the castle keep (71 m), over the gatehouse, a lap of the moat under the walls, back up into the bailey
    { "Castle Keep", "Dive off the castle keep, lap the moat under its walls and climb back to the keep.", 1, 0, CAS_X - 1, CAS_Z - 8, -90, 12, {
        AB(-345, -64, -90, 52.0f, 12, 8, GATE_HOOP), AB(-304, -10, 180, 4.5f, 12, 8, GATE_HOOP), AB(-350, 16, 90, 4.5f, 12, 8, GATE_HOOP),
        AB(-430, 16, 90, 4.5f, 12, 8, GATE_HOOP), AB(-464, -30, 0, 4.5f, 12, 8, GATE_HOOP), AB(-464, -110, 0, 4.5f, 12, 8, GATE_HOOP),
        AB(-430, -144, -90, 4.5f, 12, 8, GATE_HOOP), AB(-365, -110, -145, 34.0f, 12, 8, GATE_HOOP),
        AB(-352, -40, 180, 27.0f, 12, 12, GATE_PAD), AB(-392, -36, 90, 29.5f, 12, 8, GATE_FRAME), AB(-418, -62, 0, 29.5f, 12, 8, GATE_FRAME),
        AB(-418, -104, 0, 48.0f, 12, 8, GATE_HOOP) }, 49.3f },
    // 23: off the bullet train's roof on the viaduct (22.7 m): along the deck, down to the paddies, under and over the deck
    { "Bullet Train", "Ride the bullet train's roof, then drop off the viaduct and weave under it.", 1, 0, -60, VIA_Z - 2.2f, -90, 8, {
        AB(32, VIA_Z, -90, 28.0f, 12, 8, GATE_HOOP), AB(96, VIA_Z, -90, 28.0f, 12, 8, GATE_HOOP), HP(176, 320, -100, 6.0f, 12, 8),
        HP(240, VIA_Z, 0, 6.0f, 12, 8), HP(300, 255, -90, 6.0f, 12, 8), AB(352, VIA_Z, 180, 28.0f, 12, 8, GATE_HOOP), HP(268, 325, 105, 5.0f, 12, 8),
        {195, 335, 106, 3.5f, 12, 12, GATE_PAD} }, 23.3f },
    // 24: from the hill shrine's terrace (59 m up), down into the valley, then up the volcano's flank to touch down on the summit (484 m)
    { "Volcano Summit", "From the hill shrine, climb the snowy volcano and land on its summit.", 1, 0, 345.3f, -217.3f, 22, 10, {
        HP(309, -302, 15, 14.0f, 12, 8), HP(298, -396, 29, 12.0f, 12, 8), HP(218, -460, 21, 25.0f, 12, 8), HP(233, -553, 24, 25.0f, 12, 8),
        HP(161, -599, 22, 22.0f, 12, 8), HP(180, -682, 24, 22.0f, 12, 8), HP(111, -719, 30, 20.0f, 12, 8), HP(113, -779, 10, 20.0f, 12, 8),
        HP(96, -820, 22, 16.0f, 12, 8), {80, -860, 22, 4.0f, 12, 12, GATE_PAD} }, 3.0f },
};
static const Spawn SPAWNS[] = {
    { "Temple", 0, 0, 0, -34 },
    { "Hill shrine", 336, 0, -207, 116 },
    { "Castle", -350, 0, -64, 90 },
    { "Bamboo grove", -84, 0, -188, 44 },
    { "Village street", -36, 0, ST_Z, 90 },
    { "Bullet train", 6, 30, VIA_Z - 2.2f, -90 },
};
static const Pad PADS[] = {
    { PG_X, -67, 82, 99, 0, 25 },          // temple courtyard
    { 335, -205, 20, 16, 0, 14 },          // hill shrine summit
    { -165, ST_Z, 122, 30, 0, 12 },        // village
    { 215, 352, 14, 12, 0, 6 },            // farmstead island in the paddies
};

// ----------------------------------------------------------------------------- terrain
static float sstep(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
static float sq(float v) { return v * v; }
static void mix(float *c, float r, float g, float b, float t) { c[0] += (r - c[0]) * t; c[1] += (g - c[1]) * t; c[2] += (b - c[2]) * t; }
static float seg_t(float x, float z, float ax, float az, float qx, float qz, float *t) {
    float dx = qx - ax, dz = qz - az, u = ((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz + 1e-6f);
    u = u < 0 ? 0 : u > 1 ? 1 : u;
    *t = u;
    return hypotf(x - ax - dx * u, z - az - dz * u);
}
static float poly_d(const float (*p)[2], int n, float x, float z) {
    float d = 1e9f, t;
    for (int i = 0; i + 1 < n; i++) d = fminf(d, seg_t(x, z, p[i][0], p[i][1], p[i + 1][0], p[i + 1][1], &t));
    return d;
}
static float fuji_d(float x, float z) { return hypotf(x - 80, z + 860) / 600.0f; }
static float mount_m(float x, float z) { return sstep((hypotf(x / 650.0f, z / 540.0f) - 0.92f) / 0.7f); }
static float base_h(float x, float z) {
    float h = 1.4f + 1.8f * (fbm(x / 260.0f + 3.1f, z / 260.0f + 5.3f, 2) - 0.5f);
    float m = mount_m(x, z), df = fuji_d(x, z);
    if (m > 0) m *= sstep((poly_d(RIVER, COUNT(RIVER), x, z) - 30) / 220);          // the river cuts a broad valley
    if (m > 0) {
        float f = fbm(x / 560.0f + 7.7f, z / 560.0f + 1.3f, 2), rn = 1 - sq(2 * vnoise(x / 420.0f + 4.4f, z / 420.0f + 9.1f) - 1);
        h += m * (30 + 120 * f * f + 55 * rn * rn) * (1 - 0.7f * sstep((1.35f - df) / 0.5f));
    }
    if (df < 1.1f) {                                    // the volcano: a concave cone with a rounded top
        float ds = fminf((sqrtf(df * df + 0.0064f) - 0.08f) / 0.9232f, 1.0f);
        float hf = 450 * sq(1 - ds) * (1 + 0.6f * ds);
        h += hf;
    }
    float dh = hypotf(x - 335, z + 205) / 240.0f;       // the shrine hill
    if (dh < 1) h += 50 * sstep(1 - dh);
    return h;
}
static float height(float x, float z) {
    float h = base_h(x, z);
    {   // the torii path: flat across, following the hill along its line
        float best = 1e9f, px = 0, pz = 0, t;
        for (int i = 0; i + 1 < COUNT(TORII); i++) {
            float d = seg_t(x, z, TORII[i][0], TORII[i][1], TORII[i + 1][0], TORII[i + 1][1], &t);
            if (d < best) { best = d; px = TORII[i][0] + (TORII[i + 1][0] - TORII[i][0]) * t; pz = TORII[i][1] + (TORII[i + 1][1] - TORII[i][1]) * t; }
        }
        if (best < 16) h += (base_h(px, pz) - h) * (1 - sstep((best - 5) / 10));
    }
    {   // castle mound: a square plateau with curved stone walls, a berm, then the moat
        float dd = fmaxf(fabsf(x - CAS_X), fabsf(z - CAS_Z));
        if (dd < 64) { float t = fminf((64 - dd) / 16, 1); h += (CAS_TOP - h) * powf(t, 1.5f); }
        else if (dd < 92) h += (-1.8f - h) * sstep(fminf(dd - 66, 92 - dd) / 6);
    }
    float m = mount_m(x, z), dr = poly_d(RIVER, COUNT(RIVER), x, z);
    h += (-1.6f - h) * sstep(1 - (dr - 9) / (9 + 70 * m));                            // river
    float dl = hypotf(x - LAKE_X, z - LAKE_Z) / (LAKE_R * (1 + 0.12f * (vnoise(x / 40.0f, z / 40.0f) - 0.5f)));
    if (dl < 1.3f) h += (-2.2f - h) * sstep((1 - dl) * 5);                             // lake
    float e = fminf(fminf(x - 80, 330 - x), fminf(z - 215, 390 - z));                 // rice paddies
    if (e > -12) h += (-0.35f - h) * sstep((e + 8) / 8);
    return h;
}
static float grove(float x, float z) {                  // the bamboo grove, > 0 inside
    return fminf(fminf(x + 262, -84 - x), fminf(z + 400, -184 - z)) + 22 * (vnoise(x / 34.0f + 3, z / 34.0f + 8) - 0.5f);
}
static void ground_rgb(float x, float z, float h, float ny, float *c) {
    float a = vnoise(x * 0.006f, z * 0.006f), b = vnoise(x * 0.02f + 31, z * 0.02f + 17);
    float g = 0.92f + 0.22f * a + 0.10f * b;
    c[0] = 0.40f * g; c[1] = 0.62f * g; c[2] = 0.25f * g;                                   // fresh spring grass
    mix(c, 0.66f, 0.68f, 0.34f, 0.35f * sstep((vnoise(x * 0.017f + 5, z * 0.017f + 60) - 0.6f) / 0.2f));
    mix(c, 0.26f, 0.48f, 0.22f, 0.40f * sstep((vnoise(x * 0.012f + 70, z * 0.012f + 9) - 0.6f) / 0.2f));
    float gv = fminf(fminf(x + 40, 120 - x), fminf(z + 165, 30 - z));                   // temple courtyard: raked gravel
    if (gv > -6) mix(c, 0.80f, 0.77f, 0.70f, sstep(gv / 4 + 0.5f));
    float ds = hypotf(x - 340, z + 208);
    if (ds < 26) mix(c, 0.78f, 0.74f, 0.66f, sstep((26 - ds) / 6));                    // shrine summit
    float dd = fmaxf(fabsf(x - CAS_X), fabsf(z - CAS_Z));
    if (dd < 47) mix(c, 0.74f, 0.71f, 0.63f, 0.9f);                                    // castle bailey
    else if (dd < 64) { float s = 0.58f + 0.08f * b; mix(c, s, s * 0.97f, s * 0.92f, 0.95f); }   // stone walls
    float gr = grove(x, z);
    if (gr > -10) mix(c, 0.36f, 0.42f, 0.20f, 0.8f * sstep(gr / 12 + 0.5f));          // bamboo floor: old leaves
    float m = mount_m(x, z), df = fuji_d(x, z);
    mix(c, 0.18f, 0.32f, 0.17f, 0.85f * sstep((m - 0.15f) / 0.3f) * sstep((h - 6) / 20));   // forested mountains
    mix(c, 0.50f, 0.47f, 0.40f, sstep((h - 150) / 80));                                // high: bare
    float rk = 0.52f + 0.1f * b;
    if (dd >= 64 || dd < 47) mix(c, rk, rk * 0.97f, rk * 0.92f, sstep((0.82f - ny) / 0.12f));   // steep: rock
    if (df < 1.05f) {                                                                   // the volcano (over the rock): dark ash, then snow
        mix(c, 0.31f, 0.27f, 0.28f, sstep((1.0f - df) / 0.25f) * sstep((h - 70) / 60));
        float ang = atan2f(z + 860, x - 80), sl = 175 + 80 * vnoise(ang * 5.0f + 10, 2.0f) - 45 * vnoise(ang * 17.0f, 7.0f);
        mix(c, 0.96f, 0.97f, 1.0f, sstep((h - sl) / 18));
    }
    mix(c, 0.70f, 0.66f, 0.52f, sstep((0.25f - h) / 0.9f));                            // banks: sand, then mud
    mix(c, 0.30f, 0.32f, 0.26f, sstep((-1.0f - h) / 0.8f));
    float e = fminf(fminf(x - 80, 330 - x), fminf(z - 215, 390 - z));
    if (e > -4) mix(c, 0.34f, 0.40f, 0.26f, 0.8f);                                     // paddy mud
}

// ----------------------------------------------------------------------------- building blocks
typedef __typeof__(((World *)0)->org) Org;
static Org sub(World *w, float lx, float lz, float yaw) {              // returns the group to go back to: w->org = o
    Org o = w->org;
    world_at(w, o.x + lx * o.cs + lz * o.sn, o.z - lx * o.sn + lz * o.cs, o.yaw + yaw);
    return o;
}
static void bx(World *w, float x, float z, float hx, float hz, float y0, float y1, float yaw, unsigned rgb, int tex, int flags) {
    add_box(w, x, (y0 + y1) * 0.5f, z, hx, (y1 - y0) * 0.5f, hz, yaw, rgb, tex, 0, 0, flags);
}
// a sloped band of roof: from half sizes (ax, az) at y0 up to (bx, bz) at y1, open on top, closed below
static void skirt(World *w, float cx, float cz, float y0, float ax, float az, float y1, float bxh, float bz, unsigned rgb, int flags) {
    V3 A[5] = { v3(cx - ax, y0, cz + az), v3(cx + ax, y0, cz + az), v3(cx + ax, y0, cz - az), v3(cx - ax, y0, cz - az), v3(cx - ax, y0, cz + az) };
    V3 B[5] = { v3(cx - bxh, y1, cz + bz), v3(cx + bxh, y1, cz + bz), v3(cx + bxh, y1, cz - bz), v3(cx - bxh, y1, cz - bz), v3(cx - bxh, y1, cz + bz) };
    float sl = hypotf(y1 - y0, fmaxf(ax - bxh, az - bz)) / 2.0f;
    for (int k = 0; k < 4; k++) add_quad(w, A[k], A[k + 1], B[k + 1], B[k], rgb, TEX_TILE, ((k & 1) ? az : ax), sl, 0, flags);
    add_quad(w, A[3], A[2], A[1], A[0], shade(rgb, 0.7f), TEX_WOOD, ax, az, 0, flags);
}
// hipped roof from half sizes (ax, az) at y to a ridge of half length r (along x) at y + h
static void hip(World *w, float cx, float cz, float y, float ax, float az, float h, float r, unsigned rgb, int flags) {
    V3 P0 = v3(cx - ax, y, cz + az), P1 = v3(cx + ax, y, cz + az), P2 = v3(cx + ax, y, cz - az), P3 = v3(cx - ax, y, cz - az);
    V3 R0 = v3(cx - r, y + h, cz), R1 = v3(cx + r, y + h, cz);
    float sl = hypotf(h, az) / 2.0f;
    add_quad(w, P0, P1, R1, R0, rgb, TEX_TILE, ax, sl, 0, flags);
    add_quad(w, P2, P3, R0, R1, rgb, TEX_TILE, ax, sl, 0, flags);
    add_quad(w, P1, P2, R1, R1, shade(rgb, 0.92f), TEX_TILE, az, sl, 0, flags);
    add_quad(w, P3, P0, R0, R0, shade(rgb, 0.92f), TEX_TILE, az, sl, 0, flags);
}
// upturned eave tips at the four corners of a roof edge (half sizes ax, az at height y)
static void tips(World *w, float cx, float cz, float y, float ax, float az, float up, unsigned rgb) {
    for (int i = 0; i < 4; i++) {
        float sx = (i & 1) ? 1.0f : -1.0f, sz = (i & 2) ? 1.0f : -1.0f, l = up * 1.6f;
        V3 a = v3(cx + sx * (ax - l), y, cz + sz * az), b = v3(cx + sx * ax, y, cz + sz * (az - l)), t = v3(cx + sx * (ax + up * 0.5f), y + up, cz + sz * (az + up * 0.5f));
        add_quad(w, a, b, t, t, rgb, TEX_WHITE, 1, 1, 1, 0);
    }
}
static const unsigned RED = 0xc8402a, RED_D = 0x8a2a1c, TILE = 0x464c56, TILE_L = 0x58606c, PLASTER = 0xf1ece0, STONE = 0xa29c90,
                      PINK = 0xf3b4cb, PINK_L = 0xf8cad9, GOLD = 0xd4a640, PINE = 0x2f5a30;

// ----------------------------------------------------------------------------- the temple
static void pagoda(World *w, float x, float z) {
    world_at(w, x, z, 0);
    bx(w, 0, 0, 10.5f, 10.5f, 0, 1.6f, 0, STONE, TEX_CONCRETE, SOLID);
    for (int s = -1; s <= 1; s += 2) bx(w, 0, s * 11.4f, 3.0f, 1.0f, 0, 0.8f, 0, STONE, TEX_CONCRETE, DET | F_COL);   // steps
    float y = 1.6f;
    for (int i = 0; i < 5; i++) {
        float b = 6.2f - 0.55f * i, hg = i ? 4.4f : 5.6f, e = b + 4.0f, nb = i < 4 ? b - 0.55f : 0.9f;
        bx(w, 0, 0, b, b, y, y + hg, 0, RED, TEX_WOOD, SOLID);
        for (int k = 0; k < 4; k++)                                                            // white panels between the posts
            bx(w, (k & 1) ? 0 : (k & 2 ? 1 : -1) * (b + 0.02f), (k & 1) ? (k & 2 ? 1 : -1) * (b + 0.02f) : 0, (k & 1) ? b * 0.42f : 0.02f, (k & 1) ? 0.02f : b * 0.42f,
               y + hg * 0.55f, y + hg - 0.3f, 0, PLASTER, TEX_PLASTER, F_NOAO | (i ? DET : 0));
        bx(w, 0, 0, b + 0.9f, b + 0.9f, y + hg, y + hg + 0.8f, 0, 0xe6d7b8, TEX_WOOD, F_NOAO);   // brackets
        float ey = y + hg + 0.8f;
        skirt(w, 0, 0, ey, e, e, ey + 0.7f, b + 2.0f, b + 2.0f, TILE, 0);
        if (i < 4) skirt(w, 0, 0, ey + 0.7f, b + 2.0f, b + 2.0f, ey + 1.9f, nb, nb, TILE, 0);
        else { skirt(w, 0, 0, ey + 0.7f, b + 2.0f, b + 2.0f, ey + 3.6f, nb, nb, TILE, 0); bx(w, 0, 0, nb, nb, ey + 3.5f, ey + 4.1f, 0, TILE, TEX_TILE, 0); }
        tips(w, 0, 0, ey, e, e, 0.9f, TILE);
        add_col(w, 0, ey + 0.8f, 0, e - 0.8f, 0.8f, e - 0.8f, 0);
        y = ey + 1.9f;
    }
    y += 2.2f;                                                                                 // the spire (sorin)
    add_cyl(w, 0, y, 0, 0.30f, y + 11.0f, 0.18f, 6, GOLD, TEX_METAL, F_COL);
    for (int k = 0; k < 5; k++) add_cyl(w, 0, y + 1.5f + k * 1.25f, 0, 1.25f - k * 0.08f, y + 1.68f + k * 1.25f, 1.25f - k * 0.08f, 6, GOLD, TEX_METAL, 0);
    add_cyl(w, 0, y + 9.2f, 0, 0.75f, y + 11.6f, 0, 6, GOLD, TEX_METAL, 0);
    world_at_reset(w);
}
static void sanmon(World *w, float x, float z) {
    world_at(w, x, z, 0);
    bx(w, 0, 0, 16.5f, 7.0f, 0, 0.8f, 0, STONE, TEX_CONCRETE, SOLID);
    static const float PX[6] = { -14.2f, -8.6f, -3.6f, 3.6f, 8.6f, 14.2f };
    for (int i = 0; i < 6; i++)
        for (int s = -1; s <= 1; s += 2) bx(w, PX[i], s * 4.6f, 0.45f, 0.45f, 0.8f, 9.6f, 0, RED, TEX_WOOD, SOLID);
    for (int s = -1; s <= 1; s += 2) {
        bx(w, s * 11.4f, 0, 2.4f, 0.35f, 0.8f, 8.6f, 0, PLASTER, TEX_PLASTER, SOLID);       // guardian niches
        bx(w, s * 11.4f, 0.5f, 2.2f, 0.3f, 0.8f, 3.2f, 0, RED_D, TEX_WOOD, DET);
        bx(w, 0, s * 4.6f, 14.8f, 0.5f, 8.6f, 9.6f, 0, RED, TEX_WOOD, F_COL | F_NOAO);
    }
    bx(w, 0, 0, 15.2f, 5.4f, 9.6f, 10.6f, 0, 0xe6d7b8, TEX_WOOD, F_COL | F_NOAO);
    skirt(w, 0, 0, 10.6f, 17.8f, 8.6f, 11.4f, 15.0f, 6.0f, TILE, 0);
    tips(w, 0, 0, 10.6f, 17.8f, 8.6f, 0.9f, TILE);
    add_col(w, 0, 11.0f, 0, 17.0f, 0.4f, 7.8f, 0);
    bx(w, 0, 0, 12.8f, 4.0f, 11.4f, 16.4f, 0, RED, TEX_WOOD, SOLID);
    for (int s = -1; s <= 1; s += 2) bx(w, 0, s * 4.03f, 11.0f, 0.03f, 12.6f, 15.6f, 0, PLASTER, TEX_SHOJI, DET | F_NOAO);
    bx(w, 0, 0, 13.4f, 4.6f, 16.4f, 17.2f, 0, 0xe6d7b8, TEX_WOOD, F_NOAO);
    skirt(w, 0, 0, 17.2f, 18.2f, 9.0f, 18.2f, 15.4f, 6.4f, TILE, 0);
    hip(w, 0, 0, 18.2f, 15.4f, 6.4f, 5.4f, 9.0f, TILE, 0);
    tips(w, 0, 0, 17.2f, 18.2f, 9.0f, 1.0f, TILE);
    add_col(w, 0, 17.7f, 0, 17.4f, 0.5f, 8.2f, 0);
    add_col(w, 0, 20.4f, 0, 14.0f, 2.2f, 4.6f, 0);
    world_at_reset(w);
}
static void hall(World *w, float x, float z) {
    world_at(w, x, z, 0);
    bx(w, 0, 0, 21.5f, 15.0f, 0, 1.4f, 0, STONE, TEX_CONCRETE, SOLID);
    bx(w, 0, 0, 14.0f, 8.5f, 1.4f, 6.8f, 0, 0x7a3524, TEX_WOOD, SOLID);
    bx(w, 0, 0, 14.0f, 8.5f, 6.8f, 9.6f, 0, PLASTER, TEX_PLASTER, SOLID);
    bx(w, 0, 8.53f, 8.0f, 0.03f, 1.4f, 5.6f, 0, 0xe8dcc0, TEX_SHOJI, DET | F_NOAO);
    for (int i = -3; i <= 3; i++)
        for (int s = -1; s <= 1; s += 2) bx(w, i * 6.0f, s * 12.5f, 0.45f, 0.45f, 1.4f, 9.0f, 0, RED, TEX_WOOD, SOLID);
    for (int i = -1; i <= 1; i++)
        for (int s = -1; s <= 1; s += 2) bx(w, s * 18.0f, i * 6.0f, 0.45f, 0.45f, 1.4f, 9.0f, 0, RED, TEX_WOOD, SOLID);
    for (int s = -1; s <= 1; s += 2) {
        bx(w, 0, s * 12.5f, 18.5f, 0.45f, 9.0f, 9.8f, 0, RED, TEX_WOOD, F_COL | F_NOAO);
        bx(w, s * 18.0f, 0, 0.45f, 12.0f, 9.0f, 9.8f, 0, RED, TEX_WOOD, F_COL | F_NOAO);
    }
    bx(w, 0, 0, 14.6f, 9.1f, 9.6f, 10.4f, 0, 0xe6d7b8, TEX_WOOD, F_COL | F_NOAO);
    skirt(w, 0, 0, 9.8f, 23.0f, 17.0f, 11.3f, 19.0f, 13.0f, TILE, 0);
    skirt(w, 0, 0, 11.3f, 19.0f, 13.0f, 13.6f, 15.2f, 9.4f, TILE, 0);
    hip(w, 0, 0, 13.6f, 15.2f, 9.4f, 8.6f, 8.0f, TILE, 0);
    tips(w, 0, 0, 9.8f, 23.0f, 17.0f, 1.2f, TILE);
    for (int s = -1; s <= 1; s += 2) bx(w, s * 8.0f, 0, 0.6f, 0.5f, 21.8f, 23.6f, 0, GOLD, TEX_METAL, 0);   // ridge ornaments
    add_col(w, 0, 10.6f, 0, 21.0f, 0.8f, 15.0f, 0);
    add_col(w, 0, 12.5f, 0, 17.0f, 1.1f, 11.0f, 0);
    add_col(w, 0, 17.2f, 0, 12.5f, 3.6f, 5.0f, 0);
    world_at_reset(w);
}
static void lantern_stone(World *w, float x, float z, float s) {      // toro: stone lantern
    Org o = sub(w, x, z, 0);
    add_cyl(w, 0, 0, 0, 0.55f * s, 0.35f * s, 0.45f * s, 6, STONE, TEX_CONCRETE, DET | F_COL);
    add_cyl(w, 0, 0.35f * s, 0, 0.17f * s, 1.5f * s, 0.17f * s, 6, STONE, TEX_CONCRETE, DET);
    bx(w, 0, 0, 0.42f * s, 0.42f * s, 1.5f * s, 2.15f * s, 0, 0xc8c2b4, TEX_CONCRETE, DET | F_NOAO);
    add_cyl(w, 0, 2.15f * s, 0, 0.85f * s, 2.75f * s, 0.12f * s, 6, 0x8e887c, TEX_CONCRETE, DET);
    w->org = o;
}
static void lantern_red(World *w, float x, float y, float z) {         // chochin: paper lantern
    add_cyl(w, x, y, z, 0.30f, y + 0.75f, 0.30f, 6, 0xe0402c, TEX_SHOJI, DET | F_GLOW);
}
static void cherry(World *w, float x, float z, float h) {
    add_tree(w, x, z, h, wrnd() < 0.5f ? PINK : PINK_L);
    decal_disc(w, x + wrr(-1, 1), z + wrr(-1, 1), h * 0.42f, h * 0.38f, 0xf2c6d4, 110, 0);   // fallen petals
}
static void pine(World *w, float x, float z, float h) {               // a Japanese pine: dark, wide, flat-topped
    Org o = sub(w, x, z, wrr(0, 90));
    add_cyl(w, 0, -0.3f, 0, 0.35f, h * 0.7f, 0.2f, 5, 0x5a4232, TEX_WOOD, F_COL);
    for (int k = 0; k < 2; k++) {
        float a = k * 2.6f + wrr(0, 1), r = h * (0.32f - k * 0.07f), d = h * 0.16f;
        add_cyl(w, cosf(a) * d, h * (0.58f + k * 0.17f), sinf(a) * d, r, h * (0.74f + k * 0.17f), r * 0.55f, 5, shade(PINE, wrr(0.85f, 1.1f)), TEX_WHITE, 0);
    }
    w->org = o;
}
static void temple(World *w) {
    world_at_reset(w);
    // walls with tiled caps; the sanmon fills the gap in the south wall, a small gap in the east wall opens to the torii path
    static const float WALLS[][4] = { {-40, 30, 23.5f, 30}, {56.5f, 30, 120, 30}, {-40, -165, 120, -165}, {-40, -165, -40, 30},
                                      {120, -165, 120, -25}, {120, -15, 120, 30} };
    for (int i = 0; i < COUNT(WALLS); i++) {
        float x0 = WALLS[i][0], z0 = WALLS[i][1], x1 = WALLS[i][2], z1 = WALLS[i][3], cx = (x0 + x1) * 0.5f, cz = (z0 + z1) * 0.5f;
        float hl = hypotf(x1 - x0, z1 - z0) * 0.5f, yaw = x0 == x1 ? 90 : 0;
        world_at(w, cx, cz, yaw);
        bx(w, 0, 0, hl, 0.45f, 0, 3.0f, 0, PLASTER, TEX_PLASTER, SOLID);
        bx(w, 0, 0, hl, 0.48f, 0.4f, 0.9f, 0, 0x8a8478, TEX_CONCRETE, F_NOAO);
        skirt(w, 0, 0, 3.0f, hl + 0.3f, 1.0f, 3.6f, hl + 0.3f, 0.15f, TILE, 0);
    }
    world_at_reset(w);
    decal_rect(w, PG_X, -40, 3.2f, 70, 0, 0xc4bcaa, 255, 1);              // stone path, sanmon to hall
    decal_rect(w, PG_X, -60, 14, 14, 0, 0xc4bcaa, 255, 1);
    pagoda(w, PG_X, PG_Z);
    sanmon(w, PG_X, SM_Z);
    hall(w, PG_X, HL_Z);
    // bell tower
    world_at(w, 96, -112, 0);
    for (int i = 0; i < 4; i++) bx(w, (i & 1 ? 3.2f : -3.2f), (i & 2 ? 3.2f : -3.2f), 0.3f, 0.3f, 0, 7.0f, 0, RED, TEX_WOOD, SOLID | DET);
    bx(w, 0, 0, 4.6f, 4.6f, 0, 1.0f, 0, STONE, TEX_CONCRETE, SOLID | DET);
    add_cyl(w, 0, 3.6f, 0, 1.0f, 6.2f, 0.85f, 8, 0x6c5a3a, TEX_METAL, DET);
    skirt(w, 0, 0, 7.0f, 5.8f, 5.8f, 7.8f, 3.6f, 3.6f, TILE, 0);
    hip(w, 0, 0, 7.8f, 3.6f, 3.6f, 3.0f, 1.0f, TILE, 0);
    add_col(w, 0, 8.4f, 0, 5.0f, 1.4f, 5.0f, 0);
    world_at_reset(w);
    for (int i = 0; i < 6; i++) { lantern_stone(w, PG_X - 6, 22 - i * 9.0f, 1.0f); lantern_stone(w, PG_X + 6, 22 - i * 9.0f, 1.0f); }
    for (int i = 0; i < 2; i++) { lantern_stone(w, PG_X - 6, -104 - i * 6.0f, 1.0f); lantern_stone(w, PG_X + 6, -104 - i * 6.0f, 1.0f); }
    add_cyl(w, PG_X, gy(w, PG_X, -110), -110, 1.4f, gy(w, PG_X, -110) + 1.2f, 1.6f, 8, 0x5a5048, TEX_METAL, DET | F_COL);   // incense burner
    wseed(5101);
    static const float CH[][3] = { {-26, 14, 15}, {-28, -26, 13}, {-25, -150, 16}, {104, -150, 15}, {106, 14, 14}, {-12, -102, 12},
                                   {92, -76, 13}, {104, -36, 12}, {-24, -62, 14} };
    for (int i = 0; i < COUNT(CH); i++) cherry(w, CH[i][0], CH[i][1], CH[i][2]);
    pine(w, 6, -150, 11); pine(w, 74, -152, 10); pine(w, 70, 8, 9);
    add_tree(w, -14, -62, 27, PINK_L);                   // the great cherry of the temple: orbit it, dive through its shade
    decal_disc(w, -14, -62, 12, 11, 0xf2c6d4, 120, 1);
    // a raked stone garden west of the hall
    decal_rect(w, -16, -128, 14, 18, 0, 0xd8d4c8, 255, 0);
    add_rock(w, -20, -132, 2.2f, 0.8f, 0x8a867c, SOLID); add_rock(w, -12, -120, 1.4f, 0.9f, 0x7e7a70, DET); add_rock(w, -10, -140, 1.7f, 0.7f, 0x8a867c, DET);
}

// ----------------------------------------------------------------------------- torii
// a torii: posts W apart (centres), top beam at H; the opening is about W - 1.2 wide and H - 2.3 high. y0: post bottom.
static void torii(World *w, float x, float z, float yaw, float W, float H, float y0, unsigned rgb, int far) {
    world_at(w, x, z, yaw);
    if (y0 != 0) world_at_y(w, x, y0, z, yaw);
    float r = 0.26f + W * 0.045f, base = y0 != 0 ? -y0 - 3.0f : -0.4f;
    int k = far ? 0 : DET;
    for (int s = -1; s <= 1; s += 2) {
        add_cyl(w, s * W * 0.5f, base, 0, r, H - 0.5f, r * 0.85f, 6, rgb, TEX_WOOD, F_COL | (far ? F_SHADOW : 0));
        add_cyl(w, s * W * 0.5f, base, 0, r * 1.18f, (y0 != 0 ? 0.6f : 0.9f), r * 1.18f, 6, 0x24201e, TEX_WOOD, DET);
    }
    float hb = W * 0.5f + r + 0.9f + W * 0.04f, hk = W * 0.5f + r + 1.7f + W * 0.10f;
    bx(w, 0, 0, hb, 0.18f + W * 0.012f, H - 2.2f, H - 1.6f, 0, rgb, TEX_WOOD, F_COL | F_NOAO);          // nuki
    bx(w, 0, 0, 0.22f + W * 0.02f, 0.16f, H - 1.6f, H - 0.7f, 0, rgb, TEX_WOOD, k | F_NOAO);           // strut
    bx(w, 0, 0, hk - 0.3f, 0.30f + W * 0.02f, H - 0.75f, H - 0.15f, 0, rgb, TEX_WOOD, F_COL | F_NOAO);  // kasagi
    bx(w, 0, 0, hk, 0.36f + W * 0.025f, H - 0.15f, H + 0.35f, 0, 0x2a2422, TEX_WOOD, F_COL | F_NOAO);
    for (int s = -1; s <= 1; s += 2)                                                                   // upswept ends
        add_quad(w, v3(s * (hk - 1.2f), H + 0.35f, 0.4f), v3(s * hk, H + 0.35f, 0.4f), v3(s * (hk + 0.5f), H + 0.85f, 0.4f), v3(s * (hk + 0.5f), H + 0.85f, 0.4f), 0x2a2422, TEX_WHITE, 1, 1, 1, k);
    world_at_reset(w);
}
static void torii_path(World *w) {
    float pts[COUNT(TORII)][2];
    for (int i = 0; i < COUNT(TORII); i++) { pts[i][0] = TORII[i][0]; pts[i][1] = TORII[i][1]; }
    decal_road(w, (const float (*)[2])pts, COUNT(TORII), 4.6f, 0xb8ae98, 1);
    for (int i = 0; i < COUNT(TORII); i++) {
        unsigned c = shade(0xd8452a, 0.92f + 0.12f * vnoise(i * 0.7f, 3.0f));
        if (i == 0) torii(w, TORII[i][0], TORII[i][1], TORII[i][2], 10.0f, 12.0f, 0, c, 1);
        else torii(w, TORII[i][0], TORII[i][1], TORII[i][2], 7.6f, 9.0f, 0, c, (i % 3) == 1);
    }
    // the hill shrine at the top: platform, red hall with a copper-green roof, lanterns
    float yaw = TORII[COUNT(TORII) - 1][2];
    world_at(w, 347, -210, yaw);
    bx(w, 0, 0, 9.0f, 7.0f, 0, 1.2f, 0, STONE, TEX_CONCRETE, SOLID);
    bx(w, 0, 0, 6.0f, 4.5f, 1.2f, 6.2f, 0, RED, TEX_WOOD, SOLID);
    bx(w, 0, 4.53f, 4.5f, 0.03f, 1.6f, 5.0f, 0, 0xe8dcc0, TEX_SHOJI, DET | F_NOAO);
    add_roof(w, 0, 6.2f, 0, 7.4f, 6.4f, 4.2f, 0, 0x5c9a86, TEX_TILE, F_COL);
    for (int s = -1; s <= 1; s += 2) { lantern_stone(w, s * 6.5f, 10.5f, 1.2f); }
    world_at_reset(w);
    wseed(5201);
    for (int i = 0; i < 36; i++) {                     // cedars and cherries along the path: a wooded corridor
        int k = 2 + (int)(wrnd() * (COUNT(TORII) - 4));
        float side = wrnd() < 0.5f ? -1.0f : 1.0f, a = TORII[k][2] * DEG, d = wrr(11, 19);
        float x = TORII[k][0] + cosf(a) * side * d, z = TORII[k][1] - sinf(a) * side * d;
        if (wrnd() < 0.35f) cherry(w, x, z, wrr(10, 14)); else add_pine(w, x, z, wrr(18, 26));
    }
}

// ----------------------------------------------------------------------------- the castle
static void turret(World *w, float x, float z, float s) {
    Org o = sub(w, x, z, 0);
    bx(w, 0, 0, 4.2f * s, 4.2f * s, 0, 5.2f * s, 0, PLASTER, TEX_PLASTER, SOLID);
    skirt(w, 0, 0, 5.2f * s, 6.0f * s, 6.0f * s, 6.2f * s, 3.4f * s, 3.4f * s, TILE_L, 0);
    bx(w, 0, 0, 3.4f * s, 3.4f * s, 6.2f * s, 9.0f * s, 0, PLASTER, TEX_PLASTER, SOLID);
    skirt(w, 0, 0, 9.0f * s, 4.9f * s, 4.9f * s, 9.6f * s, 3.6f * s, 3.6f * s, TILE_L, 0);
    hip(w, 0, 0, 9.6f * s, 3.6f * s, 3.6f * s, 2.8f * s, 1.2f * s, TILE_L, 0);
    tips(w, 0, 0, 5.2f * s, 6.0f * s, 6.0f * s, 0.8f, TILE_L);
    add_col(w, 0, 5.7f * s, 0, 5.4f * s, 0.5f * s, 5.4f * s, 0);
    add_col(w, 0, 10.6f * s, 0, 3.6f * s, 1.2f * s, 3.6f * s, 0);
    w->org = o;
}
static void castle(World *w) {
    world_at(w, CAS_X, CAS_Z, 0);                       // origin on the plateau (y = CAS_TOP)
    // the bailey wall along the edge of the plateau, a gatehouse over the opening in the east side
    const float E = 46.5f;
    static const float SEG[][4] = { {-E + 6, E, E - 6, E}, {-E + 6, -E, E - 6, -E}, {-E, -E + 6, -E, E - 6}, {E, -E + 6, E, -7}, {E, 7, E, E - 6} };
    for (int i = 0; i < COUNT(SEG); i++) {
        float cx = (SEG[i][0] + SEG[i][2]) * 0.5f, cz = (SEG[i][1] + SEG[i][3]) * 0.5f, hl = hypotf(SEG[i][2] - SEG[i][0], SEG[i][3] - SEG[i][1]) * 0.5f;
        Org o = sub(w, cx, cz, SEG[i][0] == SEG[i][2] ? 90 : 0);
        bx(w, 0, 0, hl, 0.6f, -0.5f, 3.2f, 0, PLASTER, TEX_PLASTER, SOLID);
        skirt(w, 0, 0, 3.2f, hl, 1.1f, 3.9f, hl, 0.15f, TILE_L, 0);
        w->org = o;
    }
    for (int i = 0; i < 4; i++) turret(w, (i & 1 ? 1 : -1) * (E - 2.5f), (i & 2 ? 1 : -1) * (E - 2.5f), 1.0f);
    {   // gatehouse (yagura-mon) spanning the 14 m opening, 5.5 m clear under it
        Org o = sub(w, E, 0, 0);
        for (int s = -1; s <= 1; s += 2) bx(w, 0, s * 7.6f, 1.6f, 0.9f, -0.5f, 5.5f, 0, STONE, TEX_ROCK, SOLID);
        bx(w, 0, 0, 3.2f, 9.0f, 5.5f, 10.5f, 0, PLASTER, TEX_PLASTER, SOLID);
        bx(w, 0, 0, 3.3f, 8.4f, 5.5f, 6.3f, 0, 0x2a2826, TEX_WOOD, F_NOAO);
        skirt(w, 0, 0, 10.5f, 5.0f, 10.8f, 11.3f, 3.6f, 9.2f, TILE_L, 0);
        hip(w, 0, 0, 11.3f, 3.6f, 9.2f, 3.0f, 0.0f, TILE_L, 0);
        add_col(w, 0, 12.0f, 0, 4.0f, 1.6f, 10.0f, 0);
        w->org = o;
    }
    // the keep (tenshu) on its battered stone base
    Org o = sub(w, -6, -8, 0);
    const float S = 1.3f;
    { Org k = w->org; world_at_y(w, k.x, k.y, k.z, 45); add_cyl(w, 0, -0.5f, 0, 15.5f * S * 1.4142f, 7.0f * S, 13.0f * S * 1.4142f, 4, 0x96918a, TEX_ROCK, 0); w->org = k; }   // square stone base
    add_col(w, 0, 3.5f * S - 0.25f, 0, 14.0f * S, 3.5f * S + 0.25f, 14.0f * S, 0);
    static const float T[4][4] = { {12.0f, 7.0f, 13.6f, 15.0f}, {10.0f, 15.0f, 20.0f, 12.6f}, {8.0f, 21.4f, 25.8f, 10.4f}, {6.2f, 27.2f, 31.6f, 8.4f} };
    for (int i = 0; i < 4; i++) {
        float b = T[i][0] * S, y0 = T[i][1] * S, y1 = T[i][2] * S, e = T[i][3] * S;
        bx(w, 0, 0, b, b, y0, y1, 0, PLASTER, TEX_PLASTER, SOLID);
        for (int k = 0; k < 4; k++)                                                             // dark window bands
            bx(w, (k & 1) ? 0 : (k & 2 ? 1 : -1) * (b + 0.03f), (k & 1) ? (k & 2 ? 1 : -1) * (b + 0.03f) : 0, (k & 1) ? b * 0.6f : 0.03f, (k & 1) ? 0.03f : b * 0.6f,
               y1 - 2.4f, y1 - 1.3f, 0, 0x34302c, TEX_SHOJI, F_NOAO | DET);
        float top = i < 3 ? T[i + 1][1] * S : y1 + 1.4f, nb = i < 3 ? T[i + 1][0] * S : b + 0.5f;
        skirt(w, 0, 0, y1, e, e, top, nb, nb, TILE_L, 0);
        tips(w, 0, 0, y1, e, e, 1.0f, TILE_L);
        add_col(w, 0, (y1 + top) * 0.5f, 0, e - 1.0f, (top - y1) * 0.5f, e - 1.0f, 0);
        if (i == 1 || i == 2) for (int s = -1; s <= 1; s += 2)                                 // gables on the roofs (chidori hafu)
            add_roof(w, 0, top - 0.2f, s * (nb + 1.5f), 4.0f, 2.8f, 3.3f, 0, TILE_L, TEX_TILE, 0);
    }
    float ty = 31.6f * S + 1.4f;
    hip(w, 0, 0, ty, 6.2f * S + 0.5f, 6.2f * S + 0.5f, 6.5f, 3.4f, TILE_L, 0);
    add_col(w, 0, ty + 2.4f, 0, 6.6f, 2.4f, 4.6f, 0);
    for (int s = -1; s <= 1; s += 2) bx(w, s * 3.4f, 0, 0.45f, 0.4f, ty + 6.3f, ty + 8.2f, 0, GOLD, TEX_METAL, 0);    // golden shachi
    w->org = o;
    world_at_reset(w);
    wseed(5301);
    for (int i = 0; i < 28; i++) {                     // cherry park around the moat
        float a = wrr(0, 6.2832f), d = wrr(100, 130), x = CAS_X + cosf(a) * d * 1.05f, z = CAS_Z + sinf(a) * d;
        if (fmaxf(fabsf(x - CAS_X), fabsf(z - CAS_Z)) < 96 || poly_d(RIVER, COUNT(RIVER), x, z) < 24 || hypotf(x + 288, z - 10) < 14 || (x > CAS_X && fabsf(z - CAS_Z) < 16)) continue;
        cherry(w, x, z, wrr(11, 15));
    }
    pine(w, CAS_X - 44 + 6, CAS_Z + 40, 9); pine(w, CAS_X + 38, CAS_Z - 40, 10); pine(w, CAS_X - 38, CAS_Z - 40, 9);
}

// ----------------------------------------------------------------------------- bamboo grove
static void bamboo(World *w) {
    wseed(5401);
    int n = 0;
    for (float gz = -420; gz < -176; gz += 7.5f)
        for (float gx = -280; gx < -72; gx += 7.5f) {
            float x = gx + wrr(0, 6), z = gz + wrr(0, 6);
            if (grove(x, z) < 0 || poly_d(LANE, COUNT(LANE), x, z) < 7.0f) continue;
            float h = wrr(16, 22);
            world_at(w, x, z, wrr(0, 90));
            int k = 2 + (wrnd() < 0.5f);
            for (int i = 0; i < k; i++) {
                float sx = wrr(-0.8f, 0.8f), sz = wrr(-0.8f, 0.8f);
                add_cyl(w, sx, -0.3f, sz, wrr(0.12f, 0.19f), h * wrr(0.88f, 1.0f), 0, 4, shade(0x86b04a, wrr(0.75f, 1.15f)), TEX_WHITE, i ? DET : 0);
            }
            add_col(w, 0, h * 0.5f, 0, 0.9f, h * 0.5f, 0.9f, 0);
            unsigned lc = shade(0x8cbc4c, wrr(0.82f, 1.1f));
            float lr = wrr(1.4f, 1.9f), ly = h - wrr(4.5f, 6.0f);
            add_cyl(w, 0, ly, 0, lr, ly - 5.5f, 0, 4, shade(lc, 0.8f), TEX_WHITE, 0);           // leafy plume: two long cones
            add_cyl(w, 0, ly, 0, lr, ly + 7.5f, 0, 4, lc, TEX_WHITE, 0);
            n++;
        }
    world_at_reset(w);
    float lp[COUNT(LANE)][2];
    for (int i = 0; i < COUNT(LANE); i++) { lp[i][0] = LANE[i][0]; lp[i][1] = LANE[i][1]; }
    decal_road(w, (const float (*)[2])lp, COUNT(LANE), 3.0f, 0x9a8a62, 1);
    (void)n;
}

// ----------------------------------------------------------------------------- river, bridge, lake
static void bridge(World *w) {
    float g0 = gy(w, PG_X, BR_Z - 22), g1 = gy(w, PG_X, BR_Z + 22);
    world_at_y(w, PG_X, 0, BR_Z, 0);
    const int N = 10;
    const float L = 22.0f, RISE = 5.6f;
#define BRY(s) (g0 + (g1 - g0) * ((s) + L) / (2 * L) + RISE * (1 - sq((s) / L)))
    for (int i = 0; i < N; i++) {
        float s0 = -L + 2 * L * i / N, s1 = s0 + 2 * L / N, y0 = BRY(s0), y1 = BRY(s1);
        const float hw = 2.4f;
        add_quad(w, v3(-hw, y1 + 0.3f, s1), v3(hw, y1 + 0.3f, s1), v3(hw, y0 + 0.3f, s0), v3(-hw, y0 + 0.3f, s0), 0x9a7650, TEX_WOOD, 2.4f, 2.2f, 0, 0);
        add_quad(w, v3(-hw, y0 - 0.4f, s0), v3(hw, y0 - 0.4f, s0), v3(hw, y1 - 0.4f, s1), v3(-hw, y1 - 0.4f, s1), RED_D, TEX_WOOD, 2.4f, 2.2f, 0, 0);
        add_quad(w, v3(hw, y1 - 0.4f, s1), v3(hw, y0 - 0.4f, s0), v3(hw, y0 + 0.3f, s0), v3(hw, y1 + 0.3f, s1), RED, TEX_WOOD, 2.2f, 0.35f, 0, 0);
        add_quad(w, v3(-hw, y0 - 0.4f, s0), v3(-hw, y1 - 0.4f, s1), v3(-hw, y1 + 0.3f, s1), v3(-hw, y0 + 0.3f, s0), RED, TEX_WOOD, 2.2f, 0.35f, 0, 0);
        for (int sd = -1; sd <= 1; sd += 2) {                                           // railing
            add_quad(w, v3(sd * 2.25f, y0 + 1.15f, s0), v3(sd * 2.25f, y1 + 1.15f, s1), v3(sd * 2.25f, y1 + 1.4f, s1), v3(sd * 2.25f, y0 + 1.4f, s0), RED, TEX_WHITE, 1, 1, 1, 0);
            add_quad(w, v3(sd * 2.25f, y0 + 0.55f, s0), v3(sd * 2.25f, y1 + 0.55f, s1), v3(sd * 2.25f, y1 + 0.65f, s1), v3(sd * 2.25f, y0 + 0.65f, s0), RED, TEX_WHITE, 1, 1, 1, DET);
            bx(w, sd * 2.25f, s0, 0.11f, 0.11f, y0 + 0.3f, y0 + 1.5f, 0, RED, TEX_WOOD, DET | F_NOAO);
        }
        float sl = atan2f(y1 - y0, s1 - s0) / DEG, len = hypotf(s1 - s0, y1 - y0);
        add_colp(w, 0, (y0 + y1) * 0.5f - 0.05f, (s0 + s1) * 0.5f, hw, 0.35f, len * 0.5f, 0, sl);
    }
    for (int sd = -1; sd <= 1; sd += 2) {
        for (int e = -1; e <= 1; e += 2) {
            float s = e * L, y = BRY(s);
            bx(w, sd * 2.25f, s, 0.16f, 0.16f, y + 0.3f, y + 1.7f, 0, RED, TEX_WOOD, DET | F_NOAO);
            add_cyl(w, sd * 2.25f, y + 1.7f, s, 0.2f, y + 2.1f, 0, 6, GOLD, TEX_METAL, DET);
            float sp = e * 13.0f, yp = BRY(sp);
            add_cyl(w, sd * 1.8f, -3.0f, sp, 0.28f, yp - 0.4f, 0.28f, 6, RED_D, TEX_WOOD, F_COL);   // piles in the river
        }
    }
#undef BRY
    world_at_reset(w);
}
// a low timber footbridge straight across the river (north-south) at x, deck underside at absolute height y: a
// ceiling to skim under on the river line (the piles stand clear of the middle 8 m)
static void footbridge(World *w, float x, float zc, float half, float y, unsigned rgb) {
    world_at_y(w, x, 0, zc, 0);
    bx(w, 0, 0, 1.5f, half, y, y + 0.45f, 0, rgb, TEX_WOOD, SOLID);
    for (int s = -1; s <= 1; s += 2) {
        bx(w, s * 1.38f, 0, 0.09f, half, y + 1.25f, y + 1.45f, 0, shade(rgb, 0.8f), TEX_WOOD, F_NOAO);            // hand rail
        add_card(w, s * 1.38f, -half, s * 1.38f, half, y + 0.45f, 0.8f, shade(rgb, 0.8f), TEX_BARS, DET);
        for (float pz = 4.6f; pz < half - 2; pz += 7.5f)
            for (int e = -1; e <= 1; e += 2) add_cyl(w, s * 1.1f, -3.0f, e * pz, 0.24f, y, 0.24f, 6, 0x4a3a2c, TEX_WOOD, F_COL);
        bx(w, 0, s * (half - 0.8f), 1.9f, 1.2f, -1.0f, y + 0.45f, 0, STONE, TEX_ROCK, SOLID);                         // abutments
    }
    world_at_reset(w);
}
static void lake(World *w) {
    footbridge(w, 150, 110, 23, 5.5f, 0x8a6a48);
    footbridge(w, 258, 138, 24, 5.5f, 0x7a5c40);
    torii(w, GT_X, GT_Z, -90, 14.0f, 22.0f, 0.01f, 0xd8402a, 1);         // the great torii, standing in the water
    // a little island with a pine and a lantern; reeds and rocks on the shores
    wseed(5501);
    for (int i = 0; i < 18; i++) {
        float a = wrr(0, 6.2832f), d = LAKE_R * wrr(1.0f, 1.25f), x = LAKE_X + cosf(a) * d, z = LAKE_Z + sinf(a) * d;
        if (gy(w, x, z) < 0.1f) continue;
        if (i & 1) cherry(w, x, z, wrr(10, 14)); else pine(w, x, z, wrr(8, 11));
    }
    for (int i = 0; i < 14; i++) {                     // rocks in the river
        int k = 4 + (int)(wrnd() * 4);
        float t = wrnd(), x = RIVER[k][0] + (RIVER[k + 1][0] - RIVER[k][0]) * t, z = RIVER[k][1] + (RIVER[k + 1][1] - RIVER[k][1]) * t + wrr(-12, 12);
        if (fabsf(x - PG_X) < 26) continue;
        add_rock(w, x, z, wrr(1.0f, 2.0f), 0.6f, 0x7e7a72, DET | F_COL);
    }
    for (int i = 0; i < 16; i++) {                     // cherries along the river banks
        int k = 3 + (int)(wrnd() * 4);
        float t = wrnd(), x = RIVER[k][0] + (RIVER[k + 1][0] - RIVER[k][0]) * t, z = RIVER[k][1] + (RIVER[k + 1][1] - RIVER[k][1]) * t;
        z += (wrnd() < 0.5f ? -1 : 1) * wrr(22, 28);
        if (fabsf(x - PG_X) < 14 || (x > -290 && x < -36 && z > 132)) continue;
        cherry(w, x, z, wrr(11, 15));
    }
}

// ----------------------------------------------------------------------------- village
static void machiya(World *w, float x, float z, float yaw, float wd, float dp, int two, unsigned roofc) {   // front on local +z
    Org o = sub(w, x, z, yaw);
    float H = two ? 6.2f : 3.6f;
    bx(w, 0, 0, wd * 0.5f, dp * 0.5f, 0, 3.3f, 0, 0x5e3e2a, TEX_WOOD, SOLID);
    bx(w, 0, dp * 0.5f + 0.03f, wd * 0.5f - 0.6f, 0.04f, 0.2f, 2.7f, 0, 0x9a7a58, TEX_SHOJI, DET | F_NOAO);
    if (two) {
        bx(w, 0, -0.3f, wd * 0.5f, dp * 0.5f - 0.3f, 3.3f, H, 0, 0xeee4cc, TEX_PLASTER, SOLID);
        bx(w, 0, dp * 0.5f - 0.27f, wd * 0.5f - 1.0f, 0.04f, 4.0f, 5.4f, 0, 0x4a3426, TEX_SHOJI, DET | F_NOAO);
        add_quad(w, v3(-wd * 0.5f - 0.2f, 3.3f, dp * 0.5f + 1.1f), v3(wd * 0.5f + 0.2f, 3.3f, dp * 0.5f + 1.1f), v3(wd * 0.5f + 0.2f, 3.9f, dp * 0.5f - 0.3f),
                 v3(-wd * 0.5f - 0.2f, 3.9f, dp * 0.5f - 0.3f), roofc, TEX_TILE, wd * 0.5f, 0.8f, 1, DET);
    }
    add_roof(w, 0, H, 0, wd * 0.5f + 0.5f, dp * 0.5f + 0.8f, dp * 0.26f, 0, roofc, TEX_TILE, F_COL);
    bx(w, 0, dp * 0.5f + 0.06f, 0.9f, 0.03f, 1.6f, 2.6f, 0, wrnd() < 0.5f ? 0x2a3a6a : 0x8a2a24, TEX_WHITE, DET | F_NOAO);   // noren
    w->org = o;
}
static void village(World *w) {
    world_at_reset(w);
    { static const float p[][2] = { {-300, ST_Z}, {-40, ST_Z}, {0, 150}, {PG_X, 128}, {PG_X, BR_Z + 24} }; decal_road(w, p, COUNT(p), 9.0f, 0xa89c88, 1); }
    { static const float p[][2] = { {PG_X, BR_Z - 24}, {PG_X, SM_Z + 7} }; decal_road(w, p, COUNT(p), 6.0f, 0xbab09c, 1); }
    wseed(5601);
    static const unsigned RC[] = { 0x464c56, 0x3e4450, 0x52565e, 0x5a4a40 };
    for (int side = -1; side <= 1; side += 2) {
        float x = -282;
        while (x < -66) {
            float wd = wrr(7.0f, 11.0f), dp = wrr(9, 12);
            if (x + wd > -64) break;
            machiya(w, x + wd * 0.5f, ST_Z + side * (6.0f + dp * 0.5f), side < 0 ? 0 : 180, wd, dp, wrnd() < 0.7f, RC[(int)(wrnd() * 3.99f)]);
            x += wd + wrr(0.4f, 1.6f);
        }
    }
    // lantern strings across the street
    for (float x = -270; x < -70; x += 14) {
        float y = gy(w, x, ST_Z) + 5.4f;
        add_quad(w, v3(x, y, ST_Z - 6.2f), v3(x, y, ST_Z + 6.2f), v3(x, y + 0.05f, ST_Z + 6.2f), v3(x, y + 0.05f, ST_Z - 6.2f), 0x2a2622, TEX_WHITE, 1, 1, 1, DET);
        for (int k = -1; k <= 1; k++) lantern_red(w, x, y - 0.85f, ST_Z + k * 3.6f);
    }
    torii(w, VT_X, ST_Z, -90, 7.2f, 8.6f, 0, 0xc83c28, 1);
    for (int i = 0; i < 6; i++) cherry(w, -300 + i * 4.0f + wrr(-2, 2), ST_Z + (i & 1 ? 16 : -16) + wrr(-3, 3), wrr(10, 13));
    // farmhouses scattered south of the village and on the paddy island
    static const float FH[][3] = { {-200, 232, 10}, {-120, 240, -15}, {-250, 250, 5}, {-60, 228, 20} };
    for (int i = 0; i < COUNT(FH); i++) {
        machiya(w, FH[i][0], FH[i][1], FH[i][2], 12, 9, 0, 0x6a5a40);
        add_tree(w, FH[i][0] + 12, FH[i][1] + 6, wrr(9, 12), 0x4f8a34);
    }
    world_at(w, 215, 352, 15);
    bx(w, 0, 0, 7.0f, 5.0f, 0, 3.0f, 0, 0x6a4e36, TEX_WOOD, SOLID);
    add_roof(w, 0, 3.0f, 0, 7.8f, 6.0f, 5.2f, 0, 0x9a8458, TEX_ROOF, F_COL);                // thatched farmhouse
    world_at_reset(w);
    add_tree(w, 228, 346, 13, 0x4f8a34); pine(w, 204, 360, 8);
}

// ----------------------------------------------------------------------------- paddies and the shinkansen
static void paddies(World *w) {
    world_at_reset(w);
    for (int i = 0; i <= 8; i++) add_box(w, 80 + i * 31.25f, 0.0f, 302.5f, 0.5f, 0.32f, 87.5f, 0, 0x6f9440, TEX_GROUND, 4, 4, F_NOAO);
    for (int i = 0; i <= 7; i++) add_box(w, 205, 0.0f, 215 + i * 25.0f, 125, 0.32f, 0.5f, 0, 0x6f9440, TEX_GROUND, 4, 4, F_NOAO);
    for (int i = 0; i < 10; i++) {                     // the young rice: lines of green paint in some fields
        int fi = (int)(wrnd() * 8), fj = (int)(wrnd() * 7);
        float cx = 80 + 31.25f * (fi + 0.5f), cz = 215 + 25.0f * (fj + 0.5f);
        if (hypotf(cx - 215, cz - 352) < 22) continue;
        decal_rect(w, cx, cz, 14.5f, 11.5f, 0, 0x7fae4c, 120, 1);
    }
}
static void viaduct(World *w) {
    world_at_reset(w);
    const float top = VIA_Y, dk = 1.6f;
    int have[41];
    for (int k = -20; k <= 20; k++) {
        float x = k * 32.0f, g = gy(w, x, VIA_Z);
        have[k + 20] = g < top - 5;
        if (!have[k + 20]) continue;
        float pb = g - 1.0f, pt = top - dk - 0.8f;
        add_box(w, x, (pb + pt) * 0.5f, VIA_Z, 1.3f, (pt - pb) * 0.5f, 2.6f, 0, 0xcdcac2, TEX_CONCRETE, 0, 0, SOLID);
        add_box(w, x, pt + 0.4f, VIA_Z, 1.8f, 0.4f, 6.0f, 0, 0xc4c1b9, TEX_CONCRETE, 0, 0, F_COL | F_NOAO);
    }
    for (int k = -20; k < 20; k++) {
        if (!have[k + 20] && !have[k + 21]) continue;
        float x = k * 32.0f + 16;
        add_box(w, x, top - dk * 0.5f, VIA_Z, 16.0f, dk * 0.5f, 6.0f, 0, 0xd2cfc7, TEX_CONCRETE, 0, 0, SOLID | F_NOAO);
        for (int s = -1; s <= 1; s += 2) add_box(w, x, top + 0.8f, VIA_Z + s * 5.8f, 16.0f, 0.8f, 0.2f, 0, 0xdedbd4, TEX_CONCRETE, 0, 0, F_COL | F_NOAO);
        if (!have[k + 20] || !have[k + 21]) {          // runs into the hillside: a tunnel portal
            float px = have[k + 20] ? x + 16 : x - 16;
            add_box(w, px, top + 2.5f, VIA_Z, 1.5f, 5.0f, 8.0f, 0, 0xb8b4aa, TEX_CONCRETE, 0, 0, SOLID);
        }
        if ((k & 1) == 0) for (int s = -1; s <= 1; s += 2) add_box(w, x - 16, top + 3.2f, VIA_Z + s * 5.4f, 0.12f, 3.2f, 0.12f, 0, 0x8a8e94, TEX_METAL, 0, 0, DET | F_NOAO);
    }
    // a bullet train waiting on the north track
    const float tz = VIA_Z - 2.2f, ty = top;
    for (int c = 0; c < 8; c++) {
        float x0 = -100 + c * 25.0f, cx = x0 + 12.5f;
        int nose = c == 0 ? -1 : c == 7 ? 1 : 0;
        float hl = nose ? 8.0f : 12.3f, ccx = nose ? cx - nose * 4.3f : cx;
        add_box(w, ccx, ty + 2.0f, tz, hl, 1.7f, 1.7f, 0, 0xf4f4f2, TEX_WHITE, 0, 0, SOLID | F_NOAO);
        add_box(w, ccx, ty + 0.9f, tz, hl, 0.25f, 1.72f, 0, 0x1d4fa3, TEX_WHITE, 0, 0, DET | F_NOAO);
        add_box(w, ccx, ty + 2.5f, tz, hl - 0.6f, 0.35f, 1.73f, 0, 0x2a3440, TEX_WHITE, 0, 0, DET | F_NOAO);
        if (nose) {                                    // the long nose: three steps down
            float nx = cx + nose * 3.8f;
            add_box(w, nx + nose * 2.0f, ty + 1.6f, tz, 2.0f, 1.3f, 1.6f, 0, 0xf4f4f2, TEX_WHITE, 0, 0, F_COL | F_NOAO);
            add_box(w, nx + nose * 5.5f, ty + 1.2f, tz, 1.6f, 0.9f, 1.4f, 0, 0xf4f4f2, TEX_WHITE, 0, 0, F_COL | F_NOAO);
            add_box(w, nx + nose * 8.0f, ty + 0.9f, tz, 1.0f, 0.6f, 1.1f, 0, 0xf4f4f2, TEX_WHITE, 0, 0, F_NOAO);
            add_box(w, nx + nose * 2.6f, ty + 2.6f, tz, 1.0f, 0.3f, 1.3f, 0, 0x2a3440, TEX_WHITE, 0, 0, DET | F_NOAO);
        }
    }
}

// ----------------------------------------------------------------------------- nature
static int busy(float x, float z) {                     // places where nothing random grows
    if (x > -48 && x < 128 && z > -172 && z < 38) return 1;                                   // temple
    if (fmaxf(fabsf(x - CAS_X), fabsf(z - CAS_Z)) < 96) return 1;                              // castle
    if (x > -300 && x < -40 && z > 140 && z < 200) return 1;                                   // village
    if (x > 70 && x < 340 && z > 205 && z < 400) return 1;                                     // paddies
    if (fabsf(z - VIA_Z) < 14) return 1;
    if (grove(x, z) > -8) return 1;
    if (hypotf(x - LAKE_X, z - LAKE_Z) < LAKE_R * 1.1f) return 1;
    if (poly_d(RIVER, COUNT(RIVER), x, z) < 20) return 1;
    for (int i = 0; i + 1 < COUNT(TORII); i += 3) if (hypotf(x - TORII[i][0], z - TORII[i][1]) < 14) return 1;
    return 0;
}
static void cone(World *w, float x, float z, float h) {               // far conifer: a single cone
    float r = h * wrr(0.22f, 0.28f);
    world_at(w, x, z, wrr(0, 72));
    add_cyl(w, 0, -0.5f, 0, r, h, 0, 5, shade(0x2c5a30, wrr(0.75f, 1.1f)), TEX_WHITE, 0);
    add_col(w, 0, h * 0.3f, 0, r * 0.4f, h * 0.3f, r * 0.4f, 0);
    world_at_reset(w);
}
static void nature(World *w) {
    wseed(5701);
    for (float gz = -1000; gz < 1000; gz += 30)
        for (float gx = -1000; gx < 1000; gx += 30) {
            float x = gx + wrr(0, 26), z = gz + wrr(0, 26), r = wrnd();
            if (busy(x, z)) continue;
            V3 n;
            float h = terrain_h(w, x, z, &n), m = mount_m(x, z), df = fuji_d(x, z);
            if (h < 0.3f || n.y < 0.75f) continue;
            if (df < 0.75f && h > 140) continue;                                               // the volcano's upper slopes are bare
            float dens = m > 0.1f ? 0.45f * sstep((vnoise(x / 160.0f + 9, z / 160.0f + 3) - 0.35f) / 0.2f) : 0.015f;
            if (h > 190) dens *= 0.3f;
            if (r > dens) continue;
            if (m < 0.2f && wrnd() < 0.5f) cherry(w, x, z, wrr(15, 20));
            else if (m < 0.2f) add_tree(w, x, z, wrr(14, 20), 0x4f8f36);
            else cone(w, x, z, wrr(12, 22));
        }
    world_at_reset(w);
    wseed(5702);                                        // the shrine hill is wooded below the path
    for (int i = 0; i < 45; i++) {
        float a = wrr(0, 6.2832f), d = wrr(40, 220), x = 335 + cosf(a) * d, z = -205 + sinf(a) * d;
        if (busy(x, z) || x < 135) continue;
        if (wrnd() < 0.6f) add_pine(w, x, z, wrr(18, 26)); else cherry(w, x, z, wrr(11, 15));
    }
}

// ----------------------------------------------------------------------------- everything
static void giants(World *w) {                         // lone giant trees in the open: things to orbit and dive
    wseed(5801);
    static const float G[][4] = { {-82, 126, 25, 1}, {250, 40, 26, 0}, {-200, -40, 24, 1}, {150, 200, 23, 1}, {-140, 250, 26, 0}, {520, 60, 25, 1} };
    for (int i = 0; i < COUNT(G); i++) {
        add_tree(w, G[i][0], G[i][1], G[i][2], G[i][3] > 0 ? PINK : 0x4a8a32);
        if (G[i][3] > 0) decal_disc(w, G[i][0], G[i][1], 11, 10, 0xf2c6d4, 110, 1);
    }
}
static void build(World *w) {
    giants(w);
    temple(w);
    torii_path(w);
    castle(w);
    bamboo(w);
    bridge(w);
    lake(w);
    village(w);
    paddies(w);
    viaduct(w);
    nature(w);
    world_at_reset(w);
}

const MapDef MAP_JAPAN = {
    .name = "Japan",
    .env = {
        .fog = {0.80f, 0.84f, 0.90f}, .fog_density = 0.00085f,
        .sky_mid = {0.55f, 0.72f, 0.93f}, .sky_zenith = {0.26f, 0.48f, 0.86f},
        .sun = {0.352f, 0.755f, 0.553f}, .sun_rgb = {1.0f, 0.95f, 0.84f},
        .ambient = 0.54f, .diffuse = 0.50f, .shadow = 0.36f,
        .clouds = 20, .stars = 0, .night = 0, .detail_range = 165.0f,
        .mountain = {0xa9b6cc, 0x93a4bf},
    },
    .cell = 8.0f, .height = height, .ground_rgb = ground_rgb, .build = build,
    .tracks = TRACKS, .ntracks = COUNT(TRACKS), .spawns = SPAWNS, .nspawns = COUNT(SPAWNS),
    .levels = LEVELS, .nlevels = COUNT(LEVELS), .pads = PADS, .npads = COUNT(PADS),
    .water_alpha = 210, .water_y = 0.0f, .water_rgb = 0x3f86a6,
};
