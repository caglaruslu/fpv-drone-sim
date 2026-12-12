// map_park.c - "National Park": a glacial lake under a 90 m sandstone escarpment, a waterfall plunging off its lip
// (fly behind the curtain), a red-rock river canyon winding north into snowy peaks with a timber rail trestle across
// it (thread its bays, loop its deck), sea stacks and a natural arch in the lake, a grove of giant redwoods (one with
// a tunnel through its foot), a hoodoo garden with a window arch, a fire lookout tower on a high ridge (fly through
// it), a ranger station, a campground and a dock.
// Map is 1536 m square (6 m cells). x east, z south. Water at y = 0.
#include "world.h"

#define DEG 0.01745329252f
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define DET F_DETAIL

// ----------------------------------------------------------------------------- geography
#define LX -40.0f       // the lake: an ellipse, its north part cut off by the escarpment
#define LZ 100.0f
#define LRX 230.0f
#define LRZ 170.0f
#define WFX -150.0f     // the waterfall's x
#define GX -400.0f      // the giant grove
#define GZ 340.0f
#define KX -392.0f      // the king of the grove (tunnel tree)
#define KZ 352.0f
#define KYAW 64.0f
#define LKX 398.0f      // the fire lookout
#define LKZ 464.0f
#define LKYAW 25.0f
#define TRX 116.0f      // the trestle: centre on the canyon, its axis across the canyon, deck height
#define TRZ -180.0f
#define TAX 0.894f
#define TAZ 0.447f
#define YD 94.0f
static const float CANYON[][2] = { {100, 40}, {122, -40}, {92, -130}, {140, -230}, {230, -285}, {300, -262}, {338, -200} };
static const float STREAM[][2] = { {-150, -35}, {-152, -85}, {-128, -150}, {-168, -250}, {-140, -360}, {-170, -460} };
static const float ROAD[][2] = { {230, 768}, {200, 660}, {150, 560}, {110, 470}, {80, 400}, {66, 362}, {30, 346}, {-40, 342},
                                 {-120, 366}, {-180, 410}, {-250, 440}, {-330, 468}, {-420, 505}, {-520, 525}, {-640, 520} };
static const float TRAIL[][2] = { {110, 470}, {190, 486}, {250, 470}, {300, 452}, {350, 446}, {390, 458} };
static const float RAIL1[][2] = { {-768, -440}, {-420, -340}, {-180, -262}, {66, -206} };
static const float RAIL2[][2] = { {166, -154}, {300, -140}, {400, -150}, {520, -180}, {768, -196} };

static float sstep(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
static float sq(float v) { return v * v; }
static void mix(float *c, float r, float g, float b, float t) { c[0] += (r - c[0]) * t; c[1] += (g - c[1]) * t; c[2] += (b - c[2]) * t; }
static float seg_dist(float x, float z, float ax, float az, float qx, float qz) {
    float dx = qx - ax, dz = qz - az, t = ((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz + 1e-6f);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return hypotf(x - ax - dx * t, z - az - dz * t);
}
static float poly_dist(const float (*p)[2], int n, float x, float z) {
    float d = 1e9f;
    for (int i = 0; i + 1 < n; i++) d = fminf(d, seg_dist(x, z, p[i][0], p[i][1], p[i + 1][0], p[i + 1][1]));
    return d;
}
static float cliff_z(float x) { return -25.0f + 16.0f * sinf(x / 105.0f + 0.7f) + 7.0f * sinf(x / 37.0f + 2.0f); }
static float lake_r(float x, float z) {
    float dx = (x - LX) / LRX, dz = (z - LZ) / LRZ;
    return sqrtf(dx * dx + dz * dz) * (1.0f + 0.10f * (vnoise(x / 70.0f + 3.0f, z / 70.0f + 7.0f) - 0.5f));
}
static float canyon_d(float x, float z) { return poly_dist(CANYON, COUNT(CANYON), x, z) + 8.0f * (vnoise(x / 45.0f + 2.0f, z / 45.0f + 8.0f) - 0.5f); }
static float rim_d(float x, float z) { float a = sq(sq(x / 700.0f)), b = sq(sq(z / 700.0f)); return 700.0f * sqrtf(sqrtf(a + b)); }   // rounded square: no crease
static float ridged(float x, float z) { float v = vnoise(x, z), n = 4.0f * v * (1.0f - v); return n * n; }   // rounded crests (no creases: cheap far terrain)

static float height(float x, float z) {
    float h = 3.0f + 9.0f * fbm(x / 240.0f + 1.3f, z / 240.0f + 4.1f, 3);                 // the valley floor
    float rn = ridged(x / 230.0f + 3.0f, z / 230.0f + 9.0f);
    float mt = (50.0f + 170.0f * fbm(x / 320.0f + 7.0f, z / 320.0f + 2.0f, 2)) * (0.5f + 0.6f * rn);
    float e = fmaxf(fmaxf(sstep((-x - 520.0f) / 210.0f), sstep((x - 480.0f) / 230.0f)), sstep((z - 540.0f) / 190.0f));
    e *= 1.0f - 0.75f * sstep((rim_d(x, z) - 560.0f) / 140.0f);           // lower towards the rim (cheap far terrain)
    h += mt * e;                                                                          // mountains around the valley
    h += 125.0f * expf(-sq(seg_dist(x, z, 290, 400, 560, 560) / 100.0f)) * (0.8f + 0.3f * vnoise(x / 70.0f, z / 70.0f));   // the lookout ridge
    float lr = lake_r(x, z);
    if (lr < 1.2f) h += (-9.0f - h) * sstep((1.06f - lr) / 0.30f);                       // the lake basin
    float cz = cliff_z(x), wd = 10.0f + 22.0f * vnoise(x / 60.0f + 5.0f, 3.3f);
    wd += (7.0f - wd) * expf(-sq((x - WFX) / 45.0f));                                     // sheer at the falls
    wd += (95.0f - wd) * sstep((fabsf(x + 60.0f) - 255.0f) / 110.0f);                    // a wooded slope away from the lake
    float pm = sstep((cz - z) / wd);                                                      // the escarpment and the plateau
    if (pm > 0) {
        float ph = 68.0f + 44.0f * fbm(x / 190.0f + 5.0f, z / 190.0f + 1.0f, 3);
        ph += (92.5f - ph) * expf(-sq(hypotf(x - TRX, z - TRZ) / 110.0f));               // level at the trestle
        ph += (50.0f + 200.0f * ridged(x / 340.0f + 1.0f, z / 340.0f + 4.0f)) * sstep((-z - 360.0f) / 260.0f)
              * (1.0f - 0.75f * sstep((rim_d(x, z) - 560.0f) / 140.0f));         // the northern peaks
        ph += mt * e;
        float ds = poly_dist(STREAM, COUNT(STREAM), x, z);
        ph -= 6.0f * (1.0f - sstep((ds - 5.0f) / 10.0f));                                 // the stream's bed
        h += (ph - h) * pm;
    }
    float dc = canyon_d(x, z);
    if (dc < 40) h += (-4.0f - h) * (1.0f - sstep((dc - 15.0f) / 17.0f));                 // the canyon, a river at the bottom
    h += (90.0f - h) * sstep((rim_d(x, z) - 610.0f) / 140.0f);             // level towards the rim (smooth far terrain)
    return h;
}

// clear plots: no random trees (x0, x1, z0, z1)
static const float CLEAR[][4] = {
    {-10, 150, 290, 390},      // ranger station, parking, spawn
    {-250, -150, 425, 495},    // campground
    {230, 360, 50, 260},       // hoodoo garden
    {370, 430, 440, 490},      // lookout summit
    {-200, -100, -115, -30},   // above the falls
    {30, 190, -230, -130},     // trestle ends
};
static int clear_plot(float x, float z, float m) {
    for (int i = 0; i < COUNT(CLEAR); i++)
        if (x > CLEAR[i][0] - m && x < CLEAR[i][1] + m && z > CLEAR[i][2] - m && z < CLEAR[i][3] + m) return 1;
    return 0;
}
static float grove(float x, float z) {                       // the giant redwoods, 0..1
    float d = hypotf(x - GX, z - GZ) / 165.0f;
    if (d > 1.4f) return 0;
    return sstep((1.0f - d) * 3.0f + (vnoise(x / 45.0f + 1.0f, z / 45.0f + 2.0f) - 0.5f) * 1.6f);
}
static float woods(float x, float z) {                       // fir forests on the slopes and the plateau, 0..1
    float f = sstep((vnoise(x / 140.0f + 40.0f, z / 140.0f + 7.0f) - 0.40f) / 0.12f);
    if (f <= 0) return 0;
    f *= sstep((lake_r(x, z) - 1.05f) / 0.08f);
    f *= sstep((canyon_d(x, z) - 36.0f) / 10.0f);
    f *= sstep((poly_dist(STREAM, COUNT(STREAM), x, z) - 14.0f) / 8.0f);
    f *= 1.0f - grove(x, z);
    if (clear_plot(x, z, 10)) f = 0;
    return f;
}
static void ground_rgb(float x, float z, float h, float ny, float *c) {
    float a = vnoise(x * 0.006f, z * 0.006f), b = vnoise(x * 0.021f + 31, z * 0.021f + 17);
    float gr = 0.88f + 0.28f * a + 0.16f * b;
    c[0] = 0.30f * gr; c[1] = 0.56f * gr; c[2] = 0.21f * gr;                         // valley meadow
    mix(c, 0.58f, 0.62f, 0.30f, 0.45f * sstep((vnoise(x * 0.017f + 5, z * 0.017f + 60) - 0.58f) / 0.2f));   // dry grass
    float al = sstep((h - 55.0f) / 25.0f);                                           // alpine meadow on the plateau
    mix(c, 0.55f * gr, 0.64f * gr, 0.30f * gr, al * 0.7f);
    mix(c, 0.74f, 0.56f, 0.74f, 0.5f * al * sstep((vnoise(x * 0.035f + 7, z * 0.035f + 3) - 0.66f) / 0.1f));   // heather
    mix(c, 0.86f, 0.78f, 0.36f, 0.4f * al * sstep((vnoise(x * 0.03f + 70, z * 0.03f + 9) - 0.70f) / 0.1f));    // yellow flowers
    float wf = woods(x, z) * (h < 165.0f);
    mix(c, 0.17f, 0.27f, 0.13f, 0.8f * wf);                                          // forest floor
    mix(c, 0.42f, 0.29f, 0.17f, 0.8f * grove(x, z));                                 // redwood duff
    if (clear_plot(x, z, -10)) mix(c, 0.48f, 0.56f, 0.30f, 0.4f);
    float bd = sstep((1.0f - hypotf(x - 292, z - 165) / 125.0f) * 2.2f + 1.2f * (vnoise(x * 0.018f + 4, z * 0.018f + 1) - 0.5f));
    if (bd > 0) {                                                                    // badlands under the hoodoos: banded red clay
        float bb = 0.5f + 0.5f * sinf(h * 0.9f + 4.0f * vnoise(x * 0.03f, z * 0.03f));
        mix(c, (0.80f + 0.06f * bb) * gr * 0.92f, (0.50f + 0.08f * bb) * gr * 0.92f, (0.34f + 0.05f * bb) * gr * 0.92f, 0.85f * bd);
    }
    mix(c, 0.74f, 0.69f, 0.55f, sstep((1.8f - h) / 1.4f));                           // shingle beach
    mix(c, 0.30f, 0.38f, 0.34f, sstep((-1.5f - h) / 2.5f));                          // lake and river bed
    float rk = sstep((0.76f - ny) / 0.16f);                                          // bare rock where it is steep
    if (rk > 0) {
        float cn = 1.0f - sstep((canyon_d(x, z) - 30.0f) / 40.0f);
        float band = 0.5f + 0.5f * sinf(h * 0.30f + 3.0f * vnoise(x * 0.02f, z * 0.02f));
        float st = 0.82f + 0.30f * vnoise(x * 0.11f + 9.0f, z * 0.11f);               // vertical streaks
        float rc[3] = {(0.82f + 0.08f * band) * st, (0.66f + 0.08f * band) * st, (0.50f + 0.06f * band) * st};   // buff sandstone
        mix(rc, (0.76f + 0.10f * band) * st, (0.40f + 0.10f * band) * st, (0.26f + 0.05f * band) * st, cn);       // red canyon rock
        float gs = sstep((h - 140.0f) / 40.0f), g0 = 0.58f + 0.10f * b;               // grey granite high up
        mix(rc, g0, g0 * 0.98f, g0 * 0.95f, gs);
        mix(c, rc[0], rc[1], rc[2], rk);
    }
    float sn = sstep((h - 210.0f + 30.0f * (vnoise(x * 0.012f, z * 0.012f) - 0.5f)) / 18.0f) * (0.35f + 0.65f * sstep((ny - 0.5f) / 0.25f));
    mix(c, 0.93f, 0.95f, 0.98f, sn);                                                  // snow on the peaks
}

// ----------------------------------------------------------------------------- tracks, levels, spawns
// Gate heights in these tables are above the visible surface (the water where there is water); build() converts.
#define HP(...) {__VA_ARGS__, GATE_HOOP}
#define TW(...) {__VA_ARGS__, GATE_WINDOW, 1, TRX, TRZ}   // trestle bay, height above the river
#define TH(...) {__VA_ARGS__, GATE_HOOP, 1, TRX, TRZ}     // near the trestle, above the river
// trestle bays (t = along the bridge axis from the centre): t = -5 (111.5, -182.2), t = +5 (120.5, -177.8)
// up-canyon there is yaw -26.6, down-canyon 153.4; openings centred at 15, 29, 43 ... above the river
#define BAYW(t) (TRX + TAX * (t)), (TRZ + TAZ * (t))
#define G5 5.0f, 3.6f
static const Track TRACKS_SRC[] = {
    { "Lake Circuit", "Medium. Arch, stacks, behind the falls. 2 laps.", 2, 1, 40, 312, 0, 12, {
        HP(20, 232, 60, 3, G5), HP(-30, 172, 75, 4, G5), HP(-95, 185, 110, 9, G5), HP(-152, 160, 75, 4, G5),
        HP(-175, 117, 20, 4, G5), HP(-185, 5, -20, 5, G5), HP(-150, -36, -90, 7, G5), HP(-80, 8, -100, 6, G5),
        HP(30, 62, -110, 5, G5), HP(120, 120, -150, 5, G5), HP(100, 205, 160, 5, G5), HP(60, 248, 100, 4, G5) } },
    { "Canyon Express", "Hard. To the canyon head and back down.", 1, 0, 205, 95, 60, 13, {
        HP(140, 60, 45, 5, G5), HP(111, 0, -15, 6, G5), HP(106, -80, 18, 6, G5), HP(96, -128, -5, 7, G5),
        TW(BAYW(-5), -26.6f, 15, G5), HP(180.8f, -264.3f, -58.6f, 7, G5), HP(265, -273.5f, -108, 7, G5), HP(312.2f, -226.8f, -148.5f, 8, G5),
        HP(321.6f, -211.5f, 31.5f, 38, G5), HP(280, -268, 72, 30, G5), TW(BAYW(5), 153.4f, 29, G5),
        HP(104, -70, -162, 8, G5), HP(111, 0, 165, 6, G5) } },
};
static Track TRACKS[COUNT(TRACKS_SRC)];

// Campaign gate sizes: 12 x 8 is the minimum anywhere (pads 12 x 12); the early levels get bigger gates.
// The trestle bays (9 m wide) and the King's tunnel (5 m) are too tight for that: hoops stand just before the bays
// (thread the bay behind them, or hop it) and beside the King.
#define S11 18.0f, 12.0f
#define S11A 16.0f, 11.0f
#define S12 15.0f, 10.0f
#define S13 14.0f, 9.0f
#define S14 13.0f, 8.5f
#define S15 13.0f, 8.5f
#define S16 12.5f, 8.5f
#define S17 12.0f, 8.0f
// 10 m down-canyon of the bays at t = -5 / t = +5 (in line with them when flying up-canyon, yaw -26.6)
#define BAYF(t) (TRX + TAX * (t) - 4.477f), (TRZ + TAZ * (t) + 8.942f)
static const Track LEVELS_SRC[] = {
    { "Lakeshore", "Lift off the dock, thread the sea arch, sweep past the waterfall.", 1, 0, 0, 252, 0, 8, {
        HP(0, 200, 20, 8, S11), HP(-43, 166, 80, 9, S11), HP(-95, 185, 110, 10, S11A), HP(-160, 160, 45, 9, S11),
        HP(-175, 117, 15, 9, S11), HP(-185, 40, -10, 10, S11), HP(-150, -8, -70, 12, S11), HP(-80, 15, -105, 9, S11) }, 3 },
    { "Canyon Run", "Dive off the trestle deck and race the canyon down to the dock.", 1, 0, 115.2f, -178.5f, 153.4f, 7, {
        TH(93.6f, -135.3f, 165, 60, S12), HP(101, -80, -170, 30, S12), HP(111, -5, -175, 8, S12), HP(115, 60, 175, 7, S12),
        HP(80, 150, 152, 7, S12), HP(40, 200, 140, 7, S12), HP(5, 240, 130, 7, S12) }, 100 },
    { "Giant Grove", "Tree gaps under the redwoods, then climb the King.", 1, 0, -262, 400, 90, 11, {
        HP(-300, 392, 95, 6, S13), HP(-345, 375, 60, 6, S13), HP(-403.4f, 375.4f, 64, 6, S13),
        HP(-440, 330, 60, 6, S13), HP(-472, 290, 25, 6, S13), HP(-455, 245, -30, 6, S13), HP(-410, 228, -75, 6, S13),
        HP(-362, 250, -125, 6, S13), HP(-338, 295, -170, 6, S13), HP(-368, 338, 150, 40, S13), HP(-360, 395, 175, 10, S13) } },
    { "Trestle Weave", "Leap off a canyon pillar, loop the trestle, thread its bays, climb to the old train.", 1, 0, 187.1f, -250.2f, 132, 12, {
        TH(BAYW(-5), 153.4f, 102, S14), TH(93.6f, -135.3f, 153.4f, 40, S14), TH(BAYF(5), -26.6f, 15, S14),
        TH(136.1f, -220.2f, -26.6f, 45, S14), TH(BAYW(15), 153.4f, 102, S14), TH(98.1f, -144.2f, 153.4f, 50, S14),
        TH(BAYF(-5), -26.6f, 29, S14), TH(133.9f, -215.8f, -40, 25, S14), HP(180.8f, -264.3f, -58.6f, 8, S14),
        HP(265, -273.5f, -108, 8, S14), HP(312.2f, -226.8f, -148.5f, 12, S14), HP(362, -160, -148.5f, 15, S14) }, 64 },
    { "Waterfall Dive", "Ride the stream, dive the falls, fly behind them, climb back up.", 1, 0, -115, -340, 170, 11, {
        HP(-158, -290, 166, 6, S15), HP(-142, -185, -160, 8, S15), HP(-134, -128, 170, 6, 12.0f, 8.0f),
        HP(-151, -72, 180, 6, S15), {-178, -31, 180, 50, 13.0f, 13.0f, GATE_PAD}, HP(-150, -35.5f, -90, 7.5f, 12.0f, 8.5f),
        HP(-95, -5, -135, 9, S15), HP(-80, 55, 150, 8, S15), HP(-130, 50, 40, 20, S15), HP(-128, -22, 0, 92, S15),
        HP(-112, -90, 0, 10, S15) } },
    { "Lookout Ridge", "Hoodoo gaps, the window arch, orbit the lookout.", 1, 0, 272, 62, 180, 12, {
        HP(278, 110, 175, 6, S16), HP(300, 160, -160, 6, S16), HP(288, 205, 165, 6, S16),
        {300, 245, -161, 8, 12.5f, 8.5f, GATE_WINDOW, 1, 300, 245}, HP(318, 300, -165, 8, S16), HP(350, 370, -155, 11, S16),
        HP(414.3f, 456.4f, -170, 9, S16), HP(386.4f, 496, 115, 10, S16), HP(362.2f, 467.5f, 25, 10, S16),
        HP(377.6f, 429.3f, -65, 8, S16), HP(416.8f, 433.1f, -155, 10, S16), HP(445.6f, 486, -155, 6, S16) } },
    { "Park Finale", "The grand tour: arch, falls, canyon, trestle, dive.", 1, 0, 40, 312, 0, 19, {
        HP(40, 238, 20, 6, S17), HP(-30, 172, 80, 6, S17), HP(-95, 185, 110, 9, S17), HP(-152, 160, 75, 6, S17),
        HP(-175, 117, 20, 6, S17), HP(-185, 5, -20, 6, S17), HP(-150, -36, -90, 7, S17), HP(-80, 8, -100, 6, S17), HP(20, 18, -88, 6, S17),
        HP(111, 0, -15, 6, S17), HP(106, -80, 18, 6, S17), TH(BAYF(5), -26.6f, 29, S17), TH(BAYW(-20), 153.4f, 102, S17),
        HP(40, -150, 100, 8, S17), HP(-50, -142, 95, 7, S17), HP(-134, -128, 170, 6, S17), HP(-151, -72, 175, 6, S17),
        {-178, -31, 180, 50, 12.0f, 12.0f, GATE_PAD}, HP(-170, 50, 180, 6, S17) } },
};
static Track LEVELS[COUNT(LEVELS_SRC)];
#define GROVE_LEVEL 2

static const Spawn SPAWNS[] = {
    { "Ranger station", 40, 0, 312, 0 },
    { "Waterfall lip", -122, 0, -70, 160 },
    { "Trestle", 58, 0, -214, -117 },
    { "Giant grove", -262, 0, 400, 90 },
    { "Fire lookout", 396.1f, 24.0f, 460.0f, 25 },
    { "Hoodoo garden", 272, 0, 62, 180 },
};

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
static void car(World *w, float x, float z, float yaw, unsigned rgb, int kind) {     // 0 car, 1 van; nose towards local +x
    Org o = sub(w, x, z, yaw);
    bx(w, 0, 0, 1.55f, 0.90f, 0, 0.55f, 0, 0x191b1f, TEX_WHITE, DET | F_NOAO);
    if (kind == 1) {
        bx(w, 0, 0, 2.6f, 1.05f, 0.32f, 2.6f, 0, rgb, TEX_WHITE, DET | SOLID);
        bx(w, 2.1f, 0, 0.55f, 1.07f, 1.4f, 2.2f, 0, 0x27303c, TEX_WHITE, DET | F_NOAO);
    } else {
        bx(w, 0, 0, 2.2f, 0.88f, 0.30f, 0.92f, 0, rgb, TEX_WHITE, DET | SOLID);
        bx(w, -0.25f, 0, 1.2f, 0.80f, 0.92f, 1.40f, 0, 0x27303c, TEX_WHITE, DET | F_NOAO);
        bx(w, -0.25f, 0, 1.12f, 0.82f, 1.40f, 1.46f, 0, rgb, TEX_WHITE, DET | F_NOAO);
    }
    w->org = o;
}
static void table(World *w, float x, float z, float yaw) {           // picnic table
    Org o = sub(w, x, z, yaw);
    bx(w, 0, 0, 1.0f, 0.42f, 0.72f, 0.80f, 0, 0x8a6a48, TEX_WOOD, DET | F_COL);
    bx(w, 0, 0.72f, 1.0f, 0.16f, 0.42f, 0.48f, 0, 0x7a5a3c, TEX_WOOD, DET);
    bx(w, 0, -0.72f, 1.0f, 0.16f, 0.42f, 0.48f, 0, 0x7a5a3c, TEX_WOOD, DET);
    w->org = o;
}
static void tent(World *w, float x, float z, float yaw, unsigned rgb, float s) {
    Org o = sub(w, x, z, yaw);
    add_roof(w, 0, 0, 0, 1.3f * s, 1.15f * s, 1.35f * s, 0, rgb, TEX_WHITE, DET | F_COL);
    w->org = o;
}
static void firering(World *w, float x, float z) {
    decal_disc(w, x, z, 1.0f, 1.0f, 0x2a2622, 255, 0);
    for (int i = 0; i < 6; i++) { float a = i * 1.047f; add_rock(w, x + cosf(a) * 1.1f, z + sinf(a) * 1.1f, 0.28f, 0.7f, 0x8a8680, DET); }
}
static void tuft(World *w, float x, float z, float h, unsigned rgb) {
    float a = wrr(0, 3.1416f), l = wrr(0.8f, 1.4f), c = cosf(a) * l, s = sinf(a) * l;
    Org o = w->org;
    world_at_y(w, 0, gy(w, x, z) - 0.06f, 0, 0);
    add_card(w, x - c, z - s, x + c, z + s, 0, h, shade(rgb, wrr(0.85f, 1.1f)), TEX_FOLIAGE, 0);
    w->org = o;
}
// A conifer at world (x, z) on the ground (or at height y0 if y0 > -999).
// kind 0: one cone (far filler). 1: one cone, a second tier near. 2: big tree, two tiers on a trunk.
static void fir_at(World *w, float x, float y0, float z, float h, int kind) {
    float r = h * wrr(0.17f, 0.23f);
    unsigned g = shade(0x2a6434, wrr(0.72f, 1.12f));
    Org o = w->org;
    world_at_y(w, x, y0 > -999 ? y0 : gy(w, x, z), z, wrr(0, 72));
    if (kind == 2) {
        add_cyl(w, 0, h * 0.16f, 0, r, h * 0.70f, 0, 6, shade(g, 0.84f), TEX_WHITE, 0);
        add_cyl(w, 0, h * 0.46f, 0, r * 0.66f, h, 0, 5, shade(g, 1.10f), TEX_WHITE, 0);
        add_cyl(w, 0, -0.5f, 0, 0.18f + h * 0.012f, h * 0.30f, 0.10f + h * 0.008f, 4, 0x6b4a2e, TEX_WOOD, DET);
        add_col(w, 0, h * 0.2f, 0, 0.2f + h * 0.01f, h * 0.2f, 0.2f + h * 0.01f, 0);
        add_col(w, 0, h * 0.45f, 0, r * 0.5f, h * 0.2f, r * 0.5f, 0);
    } else {
        add_cyl(w, 0, -0.5f, 0, r * 1.1f, h, 0, 5, g, TEX_WHITE, 0);
        if (kind == 1) add_cyl(w, 0, h * 0.40f, 0, r * 0.8f, h * 1.06f, 0, 5, shade(g, 1.15f), TEX_WHITE, DET);
        add_col(w, 0, h * 0.3f, 0, r * 0.4f, h * 0.3f, r * 0.4f, 0);
    }
    w->org = o;
}
static void fir(World *w, float x, float z, float h, int kind) { fir_at(w, x, -1000, z, h, kind); }

// ----------------------------------------------------------------------------- the giant redwoods
// a tapering trunk (one cone) under a high spire of a crown: fly between the trunks, under the crowns
static void giant(World *w, float x, float z, float h, int shadow) {
    float r = h * wrr(0.044f, 0.052f);
    unsigned bark = shade(0x9a4e2c, wrr(0.82f, 1.08f)), g = shade(0x2f5e2e, wrr(0.8f, 1.1f));
    Org o = w->org;
    world_at(w, x, z, wrr(0, 60));
    add_cyl(w, 0, -1.0f, 0, r * 1.5f, h * 0.92f, 0, 7, bark, TEX_WOOD, 0);
    float c0 = h * wrr(0.48f, 0.56f);
    add_cyl(w, wrr(-0.5f, 0.5f), c0, wrr(-0.5f, 0.5f), r * 3.0f, h * 0.86f, 0, 7, shade(g, 0.84f), TEX_WHITE, 0);
    add_cyl(w, 0, h * 0.70f, 0, r * 2.2f, h * 1.02f, 0, 6, g, TEX_WHITE, 0);
    add_col(w, 0, h * 0.07f - 0.5f, 0, r * 1.15f, h * 0.07f + 0.5f, r * 1.15f, 0);
    add_col(w, 0, h * 0.30f, 0, r * 0.85f, h * 0.16f, r * 0.85f, 0);
    add_col(w, 0, (c0 + h * 0.8f) * 0.5f, 0, r * 2.0f, (h * 0.8f - c0) * 0.5f, r * 2.0f, 0);
    if (shadow) shadow_box(w, w->org.x, w->org.z, r * 2.2f, r * 2.2f, 0, c0, h * 0.9f);
    w->org = o;
}
// the king of the grove: 66 m, a tunnel through its foot along local z, 5 m wide and 6.4 m tall
static void king(World *w) {
    Org o = w->org;
    world_at(w, KX, KZ, KYAW);
    const unsigned bark = 0xa0522d;
    for (int s = -1; s <= 1; s += 2) {
        bx(w, s * 4.5f, 0, 2.0f, 5.4f, -1, 6.4f, 0, bark, TEX_WOOD, SOLID);
        bx(w, s * 6.2f, 0, 2.1f, 4.4f, -1, 8.0f, s * 20.0f, shade(bark, 0.9f), TEX_WOOD, F_COL);
    }
    bx(w, 0, 0, 6.4f, 5.4f, 6.4f, 9.0f, 0, bark, TEX_WOOD, SOLID);
    add_cyl(w, 0, 9.0f, 0, 6.2f, 58.0f, 0, 8, bark, TEX_WOOD, F_COL);
    add_cyl(w, 0, 30.0f, 0, 15.0f, 58.0f, 0, 8, 0x2c5a2c, TEX_WHITE, F_COL);
    add_cyl(w, 0.5f, 46.0f, -0.5f, 10.0f, 68.0f, 0, 7, 0x356632, TEX_WHITE, 0);
    decal_rect(w, KX, KZ, 2.4f, 16, KYAW, 0x6a5038, 255, 0);
    w->org = o;
}

// ----------------------------------------------------------------------------- rock: stacks, arches, hoodoos
// a rock pillar rising from the ground or the lake bed to `top` (absolute): three craggy drums, a pine or two on top
static void stack(World *w, float x, float z, float top, float r, unsigned col, int trees) {
    Org o = w->org;
    float g = gy(w, x, z);
    world_at_y(w, x, g, z, wrr(0, 60));
    float H = top - g, y1 = H * wrr(0.45f, 0.6f), y2 = H * wrr(0.78f, 0.86f);
    add_cyl(w, 0, -1.0f, 0, r * 1.15f, y1, r * 0.92f, 7, shade(col, 0.92f), TEX_ROCK, F_COL);
    float ox = wrr(-0.12f, 0.12f) * r, oz = wrr(-0.12f, 0.12f) * r;
    world_at_y(w, x + ox, g, z + oz, wrr(0, 60));
    add_cyl(w, 0, y1 - 0.4f, 0, r * 0.95f, y2, r * 0.82f, 7, col, TEX_ROCK, F_COL);
    add_cyl(w, 0, y2 - 0.4f, 0, r * 0.84f, H, r * 0.66f, 6, shade(col, 1.08f), TEX_ROCK, F_COL);
    add_cyl(w, 0, H, 0, r * 0.66f, H + r * 0.15f, r * 0.30f, 6, shade(col, 1.12f), TEX_ROCK, 0);
    for (int i = 0; i < trees; i++) fir_at(w, x + ox + wrr(-0.3f, 0.3f) * r, top + r * 0.1f, z + oz + wrr(-0.3f, 0.3f) * r, wrr(6, 10), 1);
    w->org = o;
}
// a natural arch over local z: opening W wide and H tall (above the water if it stands in the lake), legs T thick, D deep
static void arch(World *w, float x, float z, float yaw, float W, float H, float T, float D, unsigned col) {
    Org o = w->org;
    world_at(w, x, z, yaw);
    if (w->org.y < 0) H -= w->org.y;
    for (int s = -1; s <= 1; s += 2) {
        float lx = s * (W * 0.5f + T * 0.5f);
        bx(w, lx, 0, T * 0.62f, D * 0.55f, -2, H * 0.45f, 0, shade(col, 0.92f), TEX_ROCK, SOLID);
        bx(w, lx + s * 0.4f, 0, T * 0.5f + 0.3f, D * 0.48f, H * 0.4f, H + T * 0.5f, s * 4.0f, col, TEX_ROCK, F_COL);
        bx(w, lx - s * 0.9f, 0, T * 0.35f, D * 0.42f, H - T * 0.4f, H + T * 0.4f, 0, col, TEX_ROCK, F_COL);   // haunch
    }
    bx(w, 0, 0, W * 0.5f + T * 0.8f, D * 0.45f, H, H + T * 0.85f, 0, shade(col, 1.06f), TEX_ROCK, SOLID);
    bx(w, W * 0.12f, 0.3f, W * 0.3f, D * 0.35f, H + T * 0.8f, H + T * 1.15f, 3, shade(col, 1.12f), TEX_ROCK, F_COL);
    w->org = o;
}
static void hoodoo(World *w, float x, float z, float h) {               // a sandstone tower with a pale cap rock
    float r = h * 0.12f + 1.6f;
    Org o = w->org;
    world_at(w, x, z, wrr(0, 60));
    unsigned c = shade(0xc8784a, wrr(0.88f, 1.08f));
    add_cyl(w, 0, -1.5f, 0, r * 1.25f, h * 0.35f, r * 0.8f, 6, shade(c, 0.95f), TEX_ROCK, F_COL);
    add_cyl(w, 0, h * 0.35f - 0.3f, 0, r * 0.8f, h * 0.88f, r * 0.62f, 6, c, TEX_ROCK, F_COL);
    add_cyl(w, 0, h * 0.88f, 0, r * 1.05f, h, r * 0.9f, 6, 0xd8c8a8, TEX_ROCK, F_COL);
    w->org = o;
}

static int near_line(float x, float z, float r) {          // within r of a race or level line (keeps them flyable)
    for (int t = 0; t < COUNT(LEVELS_SRC) + COUNT(TRACKS_SRC); t++) {
        const Track *T = t < COUNT(LEVELS_SRC) ? &LEVELS_SRC[t] : &TRACKS_SRC[t - COUNT(LEVELS_SRC)];
        float px = T->sx, pz = T->sz;
        for (int i = 0; i < T->n; i++) {
            const Gate *g = &T->g[i];
            if (seg_dist(x, z, px, pz, g->x, g->z) < r) return 1;
            px = g->x; pz = g->z;
        }
    }
    return 0;
}

// ----------------------------------------------------------------------------- the waterfall
static void falls(World *w) {
    float cz = cliff_z(WFX), top = gy(w, WFX, cz - 22) + 0.5f;           // stream bed level behind the lip
    float zl = cz + 9.0f, zb = cz + 15.0f;                               // where the water leaves the lip, where it lands
    const unsigned RK = 0xc0a07e;
    world_at_reset(w);
    // the lip: an overhanging slab; the curtain falls clear of the cliff, so there is room to fly behind it
    add_box(w, WFX, top - 3.0f, cz - 6.0f, 11.0f, 3.0f, 15.0f, 0, RK, TEX_ROCK, 0, 0, F_COL | F_NOAO);
    add_box(w, WFX, top - 7.0f, cz - 3.0f, 9.0f, 1.5f, 9.0f, 8, shade(RK, 0.85f), TEX_ROCK, 0, 0, F_COL | F_NOAO);
    for (int s = 1; s <= 1; s += 2) {                                    // rock shoulders east of the lip (the dive goes west)
        add_rock(w, WFX + s * 17.0f, cz - 20.0f, 9.0f, 0.75f, 0xb49878, F_COL);
        add_rock(w, WFX + s * 15.0f, cz - 36.0f, 7.0f, 0.7f, 0xa89070, F_COL);
    }
    add_quad(w, v3(WFX - 8, top + 0.15f, zl), v3(WFX + 8, top + 0.15f, zl), v3(WFX + 5, top + 0.15f, cz - 21), v3(WFX - 5, top + 0.15f, cz - 21), 0x5f9cc4, TEX_WHITE, 1, 1, 0, 0);
    static const float L[][4] = { {-9.5f, 9.5f, 0.0f, 0xd2e4ee}, {-7.0f, 2.0f, 0.6f, 0xf2f7fa}, {0.5f, 8.0f, 0.9f, 0xe6eff4}, {-3.5f, 0.5f, 1.4f, 0xffffff}, {4.5f, 6.5f, 1.6f, 0xffffff},
        // the same streaks on the back, for the view from behind the curtain
        {-6.0f, -1.0f, -0.35f, 0xf2f7fa}, {1.5f, 7.5f, -0.45f, 0xe6eff4}, {-8.5f, -6.5f, -0.6f, 0xffffff}, {-3.0f, 0.0f, -0.7f, 0xffffff}, {3.5f, 5.5f, -0.8f, 0xffffff} };
    for (int k = 0; k < 10; k++) {
        float x0 = WFX + L[k][0], x1 = WFX + L[k][1], dz = L[k][2];
        unsigned c = (unsigned)L[k][3];
        V3 a0 = v3(x0, top + 0.2f, zl + dz), a1 = v3(x1, top + 0.2f, zl + dz);
        V3 b0 = v3(x0 - 0.5f, top - 14.0f, zl + 4.5f + dz), b1 = v3(x1 + 0.5f, top - 14.0f, zl + 4.5f + dz);
        V3 c0 = v3(x0 - 1.5f, 0.2f, zb + dz), c1 = v3(x1 + 1.5f, 0.2f, zb + dz);
        add_quad(w, b0, b1, a1, a0, c, TEX_WHITE, 1, 1, 1, F_EVEN);          // lit the same from behind
        add_quad(w, c0, c1, b1, b0, shade(c, 0.96f), TEX_WHITE, 1, 1, 1, F_EVEN);
    }
    // foam and mist where it lands (in front of the curtain: the passage behind it stays open)
    wseed(5150);
    for (int i = 0; i < 6; i++) {
        float a = wrr(0, 6.28f), d = wrr(0, 8), r = wrr(3.0f, 5.0f);
        world_at_y(w, WFX + cosf(a) * d * 1.3f, 0, zb + 5 + sinf(a) * d * 0.6f, wrr(0, 60));
        add_cyl(w, 0, -0.6f, 0, r, wrr(0.8f, 1.8f), r * 0.6f, 6, 0xffffff, TEX_WHITE, F_GLOW);
    }
    world_at_y(w, WFX, 0.06f, zb + 8, 0);
    add_quad(w, v3(-16, 0, 12), v3(16, 0, 12), v3(16, 0, -8), v3(-16, 0, -8), 0x9cc8d8, TEX_WHITE, 1, 1, 0, 0);   // foam on the pool
    world_at_reset(w);
    decal_road(w, STREAM, COUNT(STREAM), 7.0f, 0x4f8fb8, 1);
    for (int i = 0; i < 26; i++) {                                     // boulders along the stream
        int s = 1 + (int)(wrnd() * (COUNT(STREAM) - 1.01f));
        float t = wrnd(), x = STREAM[s - 1][0] + (STREAM[s][0] - STREAM[s - 1][0]) * t, z = STREAM[s - 1][1] + (STREAM[s][1] - STREAM[s - 1][1]) * t;
        if (z > cz - 40 || near_line(x, z, 6)) continue;
        float side = wrnd() < 0.5f ? -1.0f : 1.0f;
        add_rock(w, x + side * wrr(6, 10), z + wrr(-6, 6), wrr(1.2f, 2.6f), 0.7f, 0x9a968e, DET | F_COL);
    }
}

// ----------------------------------------------------------------------------- the trestle across the canyon
static void trestle(World *w) {
    const float ax = TAX, az = TAZ, yaw = atan2f(-TAZ, TAX) / DEG;
    const unsigned WD = 0x8a6040, WD2 = 0x74502f;
    world_at_y(w, TRX, YD, TRZ, yaw);
    bx(w, 0, 0, 62, 2.7f, -0.6f, 0.5f, 0, WD, TEX_WOOD, SOLID | F_NOAO);                 // deck
    bx(w, 0, 0, 62, 3.1f, -1.4f, -0.6f, 0, WD2, TEX_WOOD, F_NOAO);
    for (int s = -1; s <= 1; s += 2) {
        bx(w, 0, s * 0.75f, 62, 0.06f, 0.5f, 0.68f, 0, 0x5a5c62, TEX_METAL, DET | F_NOAO);
        add_card(w, -62, s * 2.6f, 62, s * 2.6f, 0.5f, 1.1f, 0x6a4a30, TEX_BARS, 0);
    }
    // bents every 10 m: two legs, ties every 14 m (at 8, 22, 36 ... above the river), girts between the bents
    for (int b = -5; b <= 5; b++) {
        float t = b * 10.0f, cx = TRX + ax * t, cz = TRZ + az * t;
        float g = fminf(gy(w, cx + az * 4, cz - ax * 4), gy(w, cx - az * 4, cz + ax * 4));
        if (g > YD - 4.0f) continue;
        float gn = fminf(gy(w, cx + ax * 10 + az * 4, cz + az * 10 - ax * 4), gy(w, cx + ax * 10 - az * 4, cz + az * 10 + ax * 4));
        world_at_y(w, cx, 0, cz, yaw);
        for (int s = -1; s <= 1; s += 2) bx(w, 0, s * 4.0f, 0.38f, 0.38f, g - 1.0f, YD - 0.6f, 0, WD, TEX_WOOD, F_COL | F_NOAO);
        bx(w, 0, 0, 0.42f, 4.6f, YD - 1.9f, YD - 1.0f, 0, WD2, TEX_WOOD, F_COL | F_NOAO);       // cap
        int k = 0;
        for (float y = 8.0f; y < YD - 8.0f; y += 14.0f, k++) {
            if (y < g + 2.0f) continue;
            bx(w, 0, 0, 0.26f, 4.4f, y - 0.26f, y + 0.26f, 0, WD2, TEX_WOOD, F_COL | F_NOAO);
            if (b < 5 && y > gn + 2.0f)
                for (int s = -1; s <= 1; s += 2) bx(w, 5.0f, s * 4.0f, 5.0f, 0.22f, y - 0.22f, y + 0.22f, 0, WD2, TEX_WOOD, F_COL | F_NOAO);
            if (y + 14.0f < YD - 8.0f) {                                  // sway brace in the bent (drawn only)
                float s = (k & 1) ? 1.0f : -1.0f;
                add_quad(w, v3(0.05f, y, -3.8f * s), v3(0.05f, y + 0.5f, -3.8f * s), v3(0.05f, y + 14.5f, 3.8f * s), v3(0.05f, y + 14.0f, 3.8f * s), WD2, TEX_WOOD, 1, 1, 1, 0);
            }
        }
    }
    for (int s = -1; s <= 1; s += 2) {                                      // stone abutments
        float ex = TRX + ax * s * 58, ez = TRZ + az * s * 58;
        world_at_y(w, ex, 0, ez, yaw);
        bx(w, 0, 0, 4.5f, 4.0f, gy(w, ex, ez) - 6.0f, YD - 0.6f, 0, 0x9a9488, TEX_ROCK, SOLID);
    }
    world_at_reset(w);
    decal_road(w, RAIL1, COUNT(RAIL1), 4.6f, 0x7d6c5a, 0);
    decal_road(w, RAIL2, COUNT(RAIL2), 4.6f, 0x7d6c5a, 0);
    decal_road(w, RAIL1, COUNT(RAIL1), 2.2f, 0x4c3e32, 0);
    decal_road(w, RAIL2, COUNT(RAIL2), 2.2f, 0x4c3e32, 0);
    // an old locomotive and two cars waiting on the east side
    world_at(w, 340, -144, atan2f(10, 100) / DEG);
    bx(w, 0, 0, 6.0f, 1.3f, 0.2f, 1.2f, 0, 0x1e1e22, TEX_METAL, F_COL);
    bx(w, 1.0f, 0, 4.0f, 1.1f, 1.2f, 3.4f, 0, 0x2a2c30, TEX_METAL, SOLID);              // boiler
    bx(w, -4.0f, 0, 1.6f, 1.4f, 1.2f, 4.4f, 0, 0x7a2a22, TEX_WOOD, SOLID);              // cab
    bx(w, 4.2f, 0, 0.35f, 0.35f, 3.4f, 5.0f, 0, 0x1e1e22, TEX_METAL, F_COL);            // stack
    bx(w, -13.0f, 0, 6.0f, 1.4f, 0.4f, 4.0f, 0, 0x8a3a2a, TEX_WOOD, SOLID);
    bx(w, -26.0f, 0, 6.0f, 1.4f, 0.4f, 4.0f, 0, 0x2f5a4a, TEX_WOOD, SOLID);
    world_at_reset(w);
}

// ----------------------------------------------------------------------------- the fire lookout
static void lookout(World *w) {
    Org o = w->org;
    float g = gy(w, LKX, LKZ);
    world_at_y(w, LKX, g, LKZ, LKYAW);
    const float H = 22.0f, A = 4.0f;
    const unsigned ST = 0x6b6e72;
    for (int i = 0; i < 4; i++) bx(w, (i & 1) ? A : -A, (i & 2) ? A : -A, 0.22f, 0.22f, -3, H, 0, ST, TEX_METAL, F_COL | F_NOAO);
    for (float y = 7.0f; y < H - 2; y += 7.0f)
        for (int s = -1; s <= 1; s += 2) {
            bx(w, 0, s * A, A, 0.12f, y - 0.12f, y + 0.12f, 0, ST, TEX_METAL, F_COL | F_NOAO);
            bx(w, s * A, 0, 0.12f, A, y - 0.12f, y + 0.12f, 0, ST, TEX_METAL, F_COL | F_NOAO);
        }
    bx(w, 0, 0, 5.2f, 5.2f, H, H + 0.4f, 0, 0x7a5a3c, TEX_WOOD, SOLID | F_NOAO);                       // catwalk
    bx(w, 0, 0, 3.6f, 3.6f, H + 0.4f, H + 1.5f, 0, 0x8a3a2a, TEX_WOOD, F_COL | F_NOAO);               // cab
    bx(w, 0, 0, 3.5f, 3.5f, H + 1.5f, H + 3.4f, 0, 0x2b3a46, TEX_WHITE, F_COL | F_NOAO | F_GLOW);
    bx(w, 0, 0, 3.6f, 3.6f, H + 3.4f, H + 3.7f, 0, 0x8a3a2a, TEX_WOOD, F_COL | F_NOAO);
    world_at_y(w, LKX, g, LKZ, LKYAW + 45);
    add_cyl(w, 0, H + 3.7f, 0, 6.0f, H + 6.0f, 0.3f, 4, 0x3f4a3c, TEX_ROOF, F_COL);
    world_at_y(w, LKX, g, LKZ, LKYAW);
    for (int s = -1; s <= 1; s += 2) {
        add_card(w, -5.2f, s * 5.2f, 5.2f, s * 5.2f, H + 0.4f, 1.1f, 0x5a4a3a, TEX_BARS, 0);
        add_card(w, s * 5.2f, -5.2f, s * 5.2f, 5.2f, H + 0.4f, 1.1f, 0x5a4a3a, TEX_BARS, 0);
    }
    bx(w, 0, 0, 0.05f, 0.05f, H + 6, H + 9, 0, 0xc0c0c0, TEX_WHITE, DET);                             // antenna
    w->org = o;
}

// ----------------------------------------------------------------------------- ranger station, campground, dock
static void lodge(World *w, float x, float z, float yaw, float wx, float wz, float hgt, unsigned roof) {   // log building, door on local +z
    Org o = sub(w, x, z, yaw);
    add_box(w, 0, hgt * 0.5f, 0, wx * 0.5f, hgt * 0.5f, wz * 0.5f, 0, 0x8a5a36, TEX_WOOD, 0, 0, SOLID);
    add_roof(w, 0, hgt, 0, wx * 0.5f + 0.8f, wz * 0.5f + 0.9f, wz * 0.32f, 0, roof, TEX_CORR, F_COL);
    bx(w, wx * 0.5f - 1.2f, -wz * 0.15f, 0.9f, 0.9f, 0, hgt + wz * 0.32f + 1.2f, 0, 0x8a857c, TEX_ROCK, F_COL);   // stone chimney
    bx(w, 0, wz * 0.5f + 0.04f, 0.7f, 0.05f, 0, 2.2f, 0, 0x4a3020, TEX_WOOD, DET | F_NOAO);
    for (int i = -2; i <= 2; i++) if (i) bx(w, i * wx * 0.18f, wz * 0.5f + 0.04f, 0.7f, 0.05f, 1.0f, 2.1f, 0, 0x2a3a48, TEX_WHITE, DET | F_NOAO | F_GLOW);
    w->org = o;
}
static void ranger(World *w) {
    lodge(w, 96, 320, 0, 26, 12, 5.0f, 0x2f5a3a);       // visitor centre
    lodge(w, 128, 352, 90, 10, 8, 3.2f, 0x6a3a2a);      // ranger's cabin
    world_at(w, 66, 330, 0);
    bx(w, 0, 0, 0.1f, 0.1f, 0, 12, 0, 0xd8d8d8, TEX_WHITE, DET | F_COL);                     // flagpole
    bx(w, 1.3f, 0, 1.2f, 0.03f, 10.6f, 11.8f, 0, 0x2f6a3a, TEX_WHITE, DET | F_NOAO);
    world_at(w, 18, 352, -20);                                                                // entrance sign
    bx(w, -2.4f, 0, 0.18f, 0.18f, 0, 3.4f, 0, 0x5a3a24, TEX_WOOD, DET | F_COL);
    bx(w, 2.4f, 0, 0.18f, 0.18f, 0, 3.4f, 0, 0x5a3a24, TEX_WOOD, DET | F_COL);
    bx(w, 0, 0, 2.9f, 0.12f, 1.6f, 3.2f, 0, 0x6a4428, TEX_WOOD, DET | SOLID);
    bx(w, 0, 0.13f, 2.3f, 0.02f, 2.0f, 2.8f, 0, 0xe0d0a0, TEX_WHITE, DET | F_NOAO);
    world_at_reset(w);
    decal_rect(w, 96, 362, 30, 11, 0, 0x5f6266, 255, 1);                                      // parking
    static const unsigned C[] = { 0xc0392b, 0x2e5fa3, 0xe8e8e4, 0x30343a, 0x2f7d4f, 0xd9a520, 0x9aa0a8 };
    wseed(4410);
    for (int i = 0; i < 9; i++) if (wrnd() < 0.75f) car(w, 72 + i * 6.0f, 362 + (i & 1) * 0.5f, 90 + (wrnd() < 0.5f ? 180 : 0), C[i % 7], i == 3 || i == 7);
    for (int i = 0; i < 4; i++) table(w, 60 + i * 9.0f, 300 + (i & 1) * 3.0f, 10 + i * 25.0f);
    // the dock with canoes
    const float DX = 0;
    float zs = 300;
    while (zs > 200 && gy(w, DX, zs) > 0.2f) zs -= 1.0f;                // the shore
    world_at_y(w, 0, 0, 0, 0);
    bx(w, DX, zs - 14.5f, 1.6f, 14.5f, 0.55f, 0.85f, 0, 0x9a7a54, TEX_WOOD, SOLID | F_NOAO);
    bx(w, DX - 6, zs - 27.4f, 6, 1.6f, 0.55f, 0.85f, 0, 0x9a7a54, TEX_WOOD, SOLID | F_NOAO);
    for (int i = 0; i < 6; i++) bx(w, DX + (i & 1 ? 1.5f : -1.5f), zs - 4 - (i >> 1) * 11.0f, 0.15f, 0.15f, -6, 0.6f, 0, 0x5a4a38, TEX_WOOD, F_NOAO);
    static const unsigned CN[] = { 0xd0402a, 0xe8b020, 0x2a7a50, 0xd0402a, 0x3060a0 };
    for (int i = 0; i < 5; i++) {
        float x = DX + 3.6f, z = zs - 8.0f - i * 5.5f, yw = 2;
        if (i >= 3) { x = DX - 4 - (i - 3) * 6.0f; z = zs - 30.5f; yw = 92; }
        world_at_y(w, x, 0, z, yw);
        bx(w, 0, 0, 0.45f, 2.6f, -0.1f, 0.32f, 0, CN[i], TEX_WHITE, DET | F_NOAO);
        bx(w, 0, 0, 0.36f, 2.3f, 0.32f, 0.36f, 0, 0x6a4a30, TEX_WOOD, DET | F_NOAO);
    }
    world_at_reset(w);
    lodge(w, 12, 292, 180, 8, 6, 3.0f, 0x3a4a5a);       // boathouse
}
static void campground(World *w) {
    static const unsigned TC[] = { 0xe0682a, 0x2f8f4f, 0x2e6fb0, 0xe8c030, 0xc03a3a, 0x7a4ab0 };
    wseed(4420);
    for (int i = 0; i < 12; i++) {
        float x = -238 + (i % 6) * 15.0f + wrr(-2, 2), z = 440 + (i / 6) * 26.0f + wrr(-2, 2);
        decal_rect(w, x + 2, z, 6.5f, 5.5f, 0, 0x8a7a5a, 200, 0);
        tent(w, x, z, wrr(-30, 30), TC[i % 6], wrr(0.9f, 1.3f));
        table(w, x + 4.5f, z + 2.5f, wrr(0, 180));
        firering(w, x + 3.5f, z - 3.5f);
    }
    car(w, -160, 448, 90, 0xe8e8e4, 1);
    car(w, -172, 474, 90, 0xd9a520, 1);
    lodge(w, -170, 492, 0, 8, 5, 3.0f, 0x2f5a3a);       // wash house
    world_at_reset(w);
}

// ----------------------------------------------------------------------------- vegetation
static void vegetation(World *w) {
    // the grove: a pair of giants frames every gate of the grove level, more giants around
    const Track *GL = &LEVELS_SRC[GROVE_LEVEL];
    wseed(9000);
    for (int i = 0; i < GL->n; i++) {
        const Gate *g = &GL->g[i];
        if (g->type != GATE_HOOP) continue;
        float rx = cosf(g->yaw * DEG), rz = -sinf(g->yaw * DEG), d = g->w * 0.5f + 5.6f;
        giant(w, g->x + rx * d, g->z + rz * d, wrr(38, 46), 1);
        giant(w, g->x - rx * d, g->z - rz * d, wrr(38, 46), 1);
    }
    wseed(9001);
    for (float gz = GZ - 230; gz < GZ + 230; gz += 27.0f)
        for (float gx = GX - 230; gx < GX + 230; gx += 27.0f) {
            float x = gx + wrr(-7, 7), z = gz + wrr(-7, 7);
            float g = grove(x, z);
            if (g < 0.35f || wrnd() > g * 1.1f) continue;
            if (hypotf(x - KX, z - KZ) < 30 || poly_dist(ROAD, COUNT(ROAD), x, z) < 10 || clear_plot(x, z, 6) || near_line(x, z, 13)) continue;
            if (hypotf(x - GX - 60, z - GZ + 40) < 30 || hypotf(x - GX + 40, z - GZ - 70) < 26) continue;     // clearings
            if (wrnd() < 0.15f) { fir(w, x, z, wrr(20, 28), 1); continue; }
            giant(w, x, z, wrr(34, 46), 0);
        }
    king(w);
    for (int i = 0; i < 10; i++) {                       // fallen giants to skim
        float a = wrr(0, 6.28f), d = wrr(30, 140), x = GX + cosf(a) * d, z = GZ + sinf(a) * d;
        if (hypotf(x - KX, z - KZ) < 26 || near_line(x, z, 20) || poly_dist(ROAD, COUNT(ROAD), x, z) < 22) continue;
        bx(w, x, z, wrr(12, 18), 1.3f, -0.3f, 2.2f, wrr(0, 180), 0x7a4228, TEX_WOOD, SOLID);
    }
    for (int i = 0; i < 160; i++) {                      // ferns
        float x = GX + wrr(-160, 160), z = GZ + wrr(-160, 160);
        if (grove(x, z) < 0.5f || poly_dist(ROAD, COUNT(ROAD), x, z) < 6) continue;
        add_bush(w, x, z, wrr(0.8f, 1.6f), 0x3f7a30);
    }
    // fir forests: cones, with a second tier near the camera in the middle of the park
    wseed(9002);
    for (float gz = -760; gz < 760; gz += 25.0f)
        for (float gx = -760; gx < 760; gx += 25.0f) {
            float x = gx + wrr(0, 20), z = gz + wrr(0, 20), r = wrnd(), f = woods(x, z);
            if (f < 0.05f || r > f * 0.95f) continue;
            V3 n;
            float h = terrain_h(w, x, z, &n);
            if (h < 1.5f || h > 170.0f + 20.0f * wrnd() || n.y < 0.70f) continue;
            if (poly_dist(ROAD, COUNT(ROAD), x, z) < 8 || poly_dist(RAIL1, COUNT(RAIL1), x, z) < 6 || poly_dist(RAIL2, COUNT(RAIL2), x, z) < 6) continue;
            if (near_line(x, z, 8)) continue;
            float dm = hypotf(x, z - 100);
            if (dm > 560 && wrnd() < 0.4f) continue;
            int kind = dm < 480 ? 1 : 0;
            fir(w, x, z, wrr(22, 34), kind);
        }
    // big firs on the canyon rims and along the shore
    wseed(9003);
    for (int i = 0; i < 150; i++) {
        int s = (int)(wrnd() * (COUNT(CANYON) - 1.01f));
        float t = wrnd(), x = CANYON[s][0] + (CANYON[s + 1][0] - CANYON[s][0]) * t, z = CANYON[s][1] + (CANYON[s + 1][1] - CANYON[s][1]) * t;
        float dx = CANYON[s + 1][0] - CANYON[s][0], dz = CANYON[s + 1][1] - CANYON[s][1], l = hypotf(dx, dz), side = wrnd() < 0.5f ? -1.0f : 1.0f, off = wrr(38, 60);
        x += -dz / l * off * side; z += dx / l * off * side;
        V3 n;
        float h = terrain_h(w, x, z, &n);
        if (h < 30 || n.y < 0.8f || canyon_d(x, z) < 34 || clear_plot(x, z, 4) || near_line(x, z, 7)) continue;
        if (poly_dist(RAIL1, COUNT(RAIL1), x, z) < 6 || poly_dist(RAIL2, COUNT(RAIL2), x, z) < 6) continue;
        if (wrnd() < 0.6f) fir(w, x, z, wrr(18, 30), 1); else add_rock(w, x, z, wrr(2, 5), 0.7f, 0xb07a58, 0);
    }
    for (int i = 0; i < 60; i++) {
        float a = wrr(0, 6.28f), x = LX + cosf(a) * LRX * 1.13f, z = LZ + sinf(a) * LRZ * 1.13f;
        x += wrr(-12, 12); z += wrr(-12, 12);
        if (z < cliff_z(x) + 10 || clear_plot(x, z, 4) || near_line(x, z, 8) || poly_dist(ROAD, COUNT(ROAD), x, z) < 8 || grove(x, z) > 0.2f) continue;
        if (gy(w, x, z) < 1.2f) continue;
        fir(w, x, z, wrr(22, 32), 1);
    }
    // glacial boulders on the alpine meadow
    wseed(9004);
    for (int i = 0; i < 60; i++) {
        float x = wrr(-560, 480), z = wrr(-420, -30);
        V3 n;
        float h = terrain_h(w, x, z, &n);
        if (h < 60 || n.y < 0.9f || canyon_d(x, z) < 40 || near_line(x, z, 8) || poly_dist(STREAM, COUNT(STREAM), x, z) < 10) continue;
        add_rock(w, x, z, wrr(2.5f, 6.5f), wrr(0.6f, 0.95f), 0xa8a49c, i < 30 ? SOLID : (DET | F_COL));
    }
    // valley meadows: lone trees, tall grass near the start
    wseed(9005);
    for (int i = 0; i < 90; i++) {
        float x = wrr(-260, 300), z = wrr(250, 540);
        if (clear_plot(x, z, 8) || poly_dist(ROAD, COUNT(ROAD), x, z) < 10 || lake_r(x, z) < 1.08f || grove(x, z) > 0.1f || near_line(x, z, 8)) continue;
        if (gy(w, x, z) > 40) continue;
        if (wrnd() < 0.6f) fir(w, x, z, wrr(16, 28), 1); else add_tree(w, x, z, wrr(9, 15), 0x5a9a3c);
    }
    for (int i = 0; i < 220; i++) {
        float x = wrr(-60, 160), z = wrr(275, 420);
        if (poly_dist(ROAD, COUNT(ROAD), x, z) < 6 || (x > 64 && x < 132 && z > 310 && z < 372)) continue;
        if (gy(w, x, z) < 1.0f) continue;
        tuft(w, x, z, wrr(0.4f, 0.9f), vnoise(x / 20, z / 20) > 0.6f ? 0xc9c070 : 0x8fb850);
    }
}

// ----------------------------------------------------------------------------- granite tors on the lookout ridge
// a rocky spine along the crest, pairs framing the climb and the finish of Lookout Ridge, pines on the flanks
static void tor(World *w, float x, float z, float H, float r, unsigned col) {   // a cheap two-block granite tor
    Org o = w->org;
    world_at(w, x, z, wrr(0, 60));
    float y1 = H * wrr(0.5f, 0.62f);
    add_cyl(w, 0, -1.5f, 0, r * 1.1f, y1, r * 0.9f, 6, shade(col, 0.94f), TEX_ROCK, F_COL);
    world_at(w, x + wrr(-0.15f, 0.15f) * r, z + wrr(-0.15f, 0.15f) * r, wrr(0, 60));
    add_cyl(w, 0, y1 - 0.5f, 0, r * 0.82f, H, r * 0.5f, 5, shade(col, 1.06f), TEX_ROCK, F_COL);
    w->org = o;
}
static void ridge_tors(World *w) {
    const unsigned GR = 0x9c9a94;
    const Track *L = &LEVELS_SRC[5];
    static const int FRAME[] = { 5, 11 };                     // gates 6 and 12 of Lookout Ridge
    wseed(7100);
    for (int k = 0; k < 2; k++) {
        const Gate *g = &L->g[FRAME[k]];
        float rx = cosf(g->yaw * DEG), rz = -sinf(g->yaw * DEG), d = g->w * 0.5f + 9.5f;
        for (int s = -1; s <= 1; s += 2) {
            float x = g->x + rx * d * s, z = g->z + rz * d * s;
            tor(w, x, z, wrr(16, 24), wrr(6.0f, 7.5f), shade(GR, wrr(0.9f, 1.08f)));
        }
    }
    const float ux = 0.860f, uz = 0.510f;                    // along the crest from (290, 400)
    for (int i = 0; i < 16; i++) {
        float t = i < 8 ? 205 + i * 30 + wrr(-6, 6) : wrr(-60, 330), off = i < 8 ? wrr(-8, 8) : wrr(-70, 70);
        float x = 290 + ux * t - uz * off, z = 400 + uz * t + ux * off, r = wrr(5.5f, 9.0f);
        if (hypotf(x - LKX, z - LKZ) < 60 || near_line(x, z, r + 12) || rim_d(x, z) > 690) continue;
        tor(w, x, z, wrr(12, 26), r, shade(GR, wrr(0.88f, 1.1f)));
    }
    for (int i = 0; i < 26; i++) {                            // pine clumps on the flanks
        float t = wrr(-40, 300), off = wrr(-110, 110), x = 290 + ux * t - uz * off, z = 400 + uz * t + ux * off;
        V3 n;
        terrain_h(w, x, z, &n);
        if (n.y < 0.8f || hypotf(x - LKX, z - LKZ) < 50 || near_line(x, z, 22) || rim_d(x, z) > 690) continue;
        for (int j = 0; j < 2; j++) fir(w, x + wrr(-9, 9), z + wrr(-9, 9), wrr(18, 28), 1);
    }
}

// ----------------------------------------------------------------------------- everything
static void fix_gates(World *w, const Track *src, Track *dst, int n) {     // gate heights: above the water where there is water
    for (int t = 0; t < n; t++) {
        dst[t] = src[t];
        for (int i = 0; i < dst[t].n; i++) {
            Gate *g = &dst[t].g[i];
            float x = g->ref ? g->rx : g->x, z = g->ref ? g->rz : g->z, gr = gy(w, x, z);
            if (gr < 0) g->cy -= gr;
        }
    }
}
static void build(World *w) {
    fix_gates(w, TRACKS_SRC, TRACKS, COUNT(TRACKS_SRC));
    fix_gates(w, LEVELS_SRC, LEVELS, COUNT(LEVELS_SRC));
    world_at_reset(w);
    decal_road(w, ROAD, COUNT(ROAD), 7.5f, 0x55575c, 1);
    decal_road(w, ROAD, COUNT(ROAD), 0.25f, 0xd8b030, 0);
    decal_road(w, TRAIL, COUNT(TRAIL), 2.5f, 0x8a7458, 0);
    ranger(w);
    campground(w);
    falls(w);
    trestle(w);
    lookout(w);
    // sea stacks in the lake (they frame the Lakeshore gates) and the lake arch
    wseed(6001);
    static const float ST[][4] = { {-138.9f, 78.1f, 40, 8}, {-151.1f, 111.9f, 46, 8}, {-211.1f, 88.1f, 32, 7}, {-198.9f, 121.9f, 28, 7},
                                   {-228.7f, 165.1f, 34, 7}, {-195.3f, 170.9f, 26, 6}, {-178.5f, 229.7f, 22, 6}, {-161.5f, 200.3f, 30, 6},
                                   {-60, 80, 38, 7}, {-228, 42, 50, 8} };
    for (int i = 0; i < COUNT(ST); i++) stack(w, ST[i][0], ST[i][1], ST[i][2], ST[i][3], 0xb8a48a, i < 4 || i > 7 ? 2 : 1);
    arch(w, -95, 185, 110, 18, 20, 7, 9, 0xc0aa8e);
    // canyon pillars standing in the river
    stack(w, 121, -80, 54, 7, 0xb06a48, 1);
    stack(w, 188.6f, -251.5f, 58, 6, 0xb87050, 1);
    stack(w, 325, -234.6f, 62, 7, 0xa86448, 1);
    // the hoodoo garden (pairs frame the Lookout Ridge gates) and its window arch
    wseed(6002);
    static const float HD[][3] = { {264.7f, 108.8f, 30}, {291.3f, 111.2f, 24}, {287.4f, 164.6f, 26}, {312.6f, 155.4f, 34}, {275.4f, 201.6f, 22},
                                   {300.6f, 208.4f, 28}, {245, 150, 18}, {338, 120, 26}, {240, 215, 20}, {345, 200, 24}, {330, 75, 16} };
    for (int i = 0; i < COUNT(HD); i++) hoodoo(w, HD[i][0], HD[i][1], HD[i][2]);
    arch(w, 300, 245, 19, 14, 16, 6, 7, 0xc8784a);
    // rock arches over the stream (they frame the Waterfall Dive gates)
    arch(w, -158, -290, 166, 15, 12, 5, 6, 0xa8a49c);
    arch(w, -134, -128, 170, 15, 11, 5, 6, 0xc0a07e);
    ridge_tors(w);
    vegetation(w);
    world_at_reset(w);
}

const MapDef MAP_PARK = {
    .name = "National Park",
    .env = {
        .fog = {0.72f, 0.81f, 0.90f}, .fog_density = 0.00100f,
        .sky_mid = {0.44f, 0.65f, 0.92f}, .sky_zenith = {0.18f, 0.40f, 0.84f},
        .sun = {0.38f, 0.70f, 0.60f}, .sun_rgb = {1.0f, 0.96f, 0.84f},
        .ambient = 0.50f, .diffuse = 0.52f, .shadow = 0.40f,
        .clouds = 26, .stars = 0, .night = 0, .detail_range = 125.0f,
        .mountain = {0x9fb0c8, 0x8597b4},
    },
    .cell = 6.0f, .height = height, .ground_rgb = ground_rgb, .build = build,
    .tracks = TRACKS, .ntracks = COUNT(TRACKS), .spawns = SPAWNS, .nspawns = COUNT(SPAWNS),
    .levels = LEVELS, .nlevels = COUNT(LEVELS),
    .water_alpha = 210, .water_y = 0.0f, .water_rgb = 0x2f8296,
};
