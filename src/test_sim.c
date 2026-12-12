// test_sim.c - headless checks of the flight model. Build: gcc -O2 test_sim.c sim.c -lm -o test_sim
#include "sim.h"
#include <stdio.h>
#include <string.h>

#define DT 0.001f
#define DEG 0.01745329252f
static int fails = 0;
static void check(const char *name, float v, float lo, float hi, const char *unit) {
    int ok = v >= lo && v <= hi && v == v;
    if (!ok) fails++;
    printf("  %-34s %9.3f %-6s [%g .. %g] %s\n", name, v, unit, lo, hi, ok ? "ok" : "FAIL");
}
static void run(Sim *s, Sticks in, float secs) { for (int i = 0; i < (int)(secs / DT); i++) sim_step(s, &in, DT, 0, 0); }
static void start(Sim *s, const QuadParams *P, float alt) {
    sim_init(s, P); s->infinite_batt = 1; s->crash_speed = 0;
    sim_reset(s, v3(0, alt, 0), 0); s->armed = 1;
}

static void test_quad(const QuadParams *P, int full) {
    Sim s; Sticks in = {0, 0, 0, 0};
    printf("== %s ==\n", P->name);
    start(&s, P, 50);
    float hov = sim_hover_throttle(&s);
    // hover: bisect the throttle that gives zero vertical acceleration
    float lo = 0, hi = 1;
    for (int k = 0; k < 20; k++) {
        float mid = (lo + hi) / 2; start(&s, P, 50); in = (Sticks){mid, 0, 0, 0};
        run(&s, in, 1.0f); float v0 = s.vel.y; run(&s, in, 0.3f);
        if (s.vel.y - v0 > 0) hi = mid; else lo = mid;
    }
    check("hover throttle (measured)", lo * 100, 15, 40, "%");
    check("hover throttle (formula) error", (hov - lo) * 100, -2.5f, 2.5f, "%");
    start(&s, P, 50); in = (Sticks){lo, 0, 0, 0}; run(&s, in, 2);
    check("hover current", s.amps, 0.5f, 16, "A");

    // punch-out from hover
    in = (Sticks){1, 0, 0, 0}; float v0 = s.vel.y; run(&s, in, 0.25f); float v1 = s.vel.y; run(&s, in, 0.25f);
    check("punch accel (0.25-0.5 s)", (s.vel.y - v1) / 0.25f / 9.81f, P->mass < 0.1f ? 0.5f : 1.5f, 9, "g");
    (void)v0;
    run(&s, in, 2.5f);
    check("vertical speed after 3 s punch", s.vel.y * 3.6f, P->mass < 0.1f ? 25 : 60, 190, "km/h");
    check("volts/cell under full load", s.volt / P->cells, 3.1f, 4.0f, "V");
    check("full throttle current", s.amps, P->i_max * 0.5f, P->i_max * 1.05f, "A");

    // top speed: full throttle, hold altitude by pitching forward
    start(&s, P, 200); in = (Sticks){1, 0, 0, 0}; s.sp_override_on = 1;
    float th = -30 * DEG, t100 = -1;
    for (int i = 0; i < 25000; i++) {
        float roll, pitch; sim_euler(&s, &roll, &pitch, 0);
        th -= 0.25f * s.vel.y * DT; th = clampf(th, -88 * DEG, -5 * DEG);
        s.sp_override = v3(clampf(8 * (th - pitch), -6, 6), 0, clampf(8 * roll, -6, 6));
        sim_step(&s, &in, DT, 0, 0);
        float hs = sqrtf(s.vel.x * s.vel.x + s.vel.z * s.vel.z);
        if (t100 < 0 && hs * 3.6f >= 100) t100 = i * DT;
    }
    float top = sqrtf(s.vel.x * s.vel.x + s.vel.z * s.vel.z) * 3.6f;
    check("top speed level", top, P->mass < 0.1f ? 35 : P->mass < 0.5f ? 70 : 120, P->mass < 0.1f ? 110 : 175, "km/h");
    check("pitch angle at top speed", -th / DEG, 45, 88, "deg");
    if (P->mass > 0.4f) check("0-100 km/h", t100, 0.5f, 3.5f, "s");

    // roll rate step response at hover: 0 -> 400 deg/s (roll right = -z)
    start(&s, P, 50); in = (Sticks){lo, 0, 0, 0}; run(&s, in, 1); s.sp_override_on = 1;
    float tgt = 400 * DEG, t10 = -1, t90 = -1, peak = 0;
    for (int i = 0; i < 400; i++) {
        s.sp_override = v3(0, 0, -tgt); sim_step(&s, &in, DT, 0, 0);
        float r = -s.w.z;
        if (t10 < 0 && r >= 0.1f * tgt) t10 = i * DT;
        if (t90 < 0 && r >= 0.9f * tgt) t90 = i * DT;
        if (r > peak) peak = r;
    }
    check("roll step: delay to 10%", t10 * 1000, 0, 25, "ms");
    check("roll step: rise 10-90%", (t90 - t10) * 1000, 5, 45, "ms");
    check("roll step: overshoot", (peak / tgt - 1) * 100, -1, 12, "%");
    check("roll step: error after 0.4 s", fabsf(-s.w.z - tgt) / tgt * 100, 0, 2, "%");
    // pitch and yaw steps
    start(&s, P, 50); run(&s, in, 1); s.sp_override_on = 1; t90 = -1; peak = 0;
    for (int i = 0; i < 400; i++) { s.sp_override = v3(tgt, 0, 0); sim_step(&s, &in, DT, 0, 0); if (t90 < 0 && s.w.x >= 0.9f * tgt) t90 = i * DT; if (s.w.x > peak) peak = s.w.x; }
    check("pitch step: time to 90%", t90 * 1000, 5, 60, "ms");
    check("pitch step: overshoot", (peak / tgt - 1) * 100, -1, 15, "%");
    start(&s, P, 50); run(&s, in, 1); s.sp_override_on = 1; t90 = -1; peak = 0; tgt = 200 * DEG;
    for (int i = 0; i < 600; i++) { s.sp_override = v3(0, tgt, 0); sim_step(&s, &in, DT, 0, 0); if (t90 < 0 && s.w.y >= 0.9f * tgt) t90 = i * DT; if (s.w.y > peak) peak = s.w.y; }
    check("yaw step 200 deg/s: time to 90%", t90 * 1000, 5, 150, "ms");
    check("yaw step: overshoot", (peak / tgt - 1) * 100, -1, 25, "%");

    // full-stick roll through the rate curve: time for one full roll
    start(&s, P, 80); in = (Sticks){lo, 0, 0, 0}; run(&s, in, 0.5f);
    in.roll = 1; float ang = 0, tr = 0;
    while (ang < 360 && tr < 3) { sim_step(&s, &in, DT, 0, 0); ang += -s.w.z / DEG * DT; tr += DT; }
    check("360 roll at full stick", tr, 360.0f / s.rate[0].max, 360.0f / s.rate[0].max + 0.12f, "s");
    for (int i = 0; i < 300; i++) sim_step(&s, &in, DT, 0, 0);       // settled, past the feed-forward overshoot
    check("rate at full stick", -s.w.z / DEG, s.rate[0].max * 0.97f, s.rate[0].max * 1.03f, "deg/s");
    // sign conventions through the sticks
    start(&s, P, 80); in = (Sticks){lo, 0, 0, 0}; run(&s, in, 0.5f);
    in.pitch = 0.5f; run(&s, in, 0.3f); float r0, p0, y0; sim_euler(&s, &r0, &p0, &y0);
    check("stick forward -> nose down", p0 / DEG, -170, -5, "deg");
    in.pitch = 0; run(&s, in, 0.5f);
    check("  ... and flies toward -z", s.vel.z, -100, -0.3f, "m/s");
    start(&s, P, 80); in = (Sticks){lo, 0.5f, 0, 0}; run(&s, in, 0.3f); sim_euler(&s, &r0, &p0, &y0);
    check("stick right -> roll right", r0 / DEG, 5, 170, "deg");
    in.roll = 0; run(&s, in, 0.5f);
    check("  ... and flies toward +x", s.vel.x, 0.3f, 100, "m/s");
    start(&s, P, 80); in = (Sticks){lo, 0, 0, 0.5f}; run(&s, in, 0.3f); sim_euler(&s, &r0, &p0, &y0);
    check("stick yaw right -> heading right", y0 / DEG, -170, -5, "deg");

    // angle mode: hold 30 deg then release
    start(&s, P, 80); s.angle_mode = 1; in = (Sticks){lo, 0.6f, 0, 0}; run(&s, in, 1.0f); sim_euler(&s, &r0, &p0, &y0);
    check("angle mode: roll at 60% stick", r0 / DEG, 27, 33, "deg");
    in.roll = 0; run(&s, in, 1.0f); sim_euler(&s, &r0, &p0, &y0);
    check("angle mode: levels on release", fabsf(r0) / DEG, 0, 1.5f, "deg");

    if (!full) return;
    // free fall, disarmed
    start(&s, P, 3000); s.armed = 0; in = (Sticks){0, 0, 0, 0}; run(&s, in, 12);
    check("terminal velocity (flat)", -s.vel.y * 3.6f, P->mass < 0.1f ? 20 : P->mass < 0.5f ? 45 : 70, 100, "km/h");
    // zero-throttle authority (airmode): flip at zero throttle
    start(&s, P, 300); in = (Sticks){0, 1, 0, 0}; run(&s, in, 0.3f);
    check("airmode: roll rate at zero thr", -s.w.z / DEG, s.rate[0].max * 0.9f, s.rate[0].max * 1.05f, "deg/s");
    // prop wash: vertical descent through own wake at part throttle
    start(&s, P, 300); in = (Sticks){lo * 0.2f, 0, 0, 0}; run(&s, in, 1.5f); in.thr = lo * 1.3f;
    float wsum = 0, wmax = 0; int cnt = 0;
    for (int i = 0; i < 1500; i++) { sim_step(&s, &in, DT, 0, 0); float wl = v3len(s.w) / DEG; wsum += wl; cnt++; if (s.wash_now > wmax) wmax = s.wash_now; }
    check("prop wash intensity reached", wmax, 0.5f, 1, "");
    check("prop wash wobble (mean rate)", wsum / cnt, 0.5f, 40, "deg/s");
    // ground: drop from 0.5 m disarmed and come to rest; then stay put when armed at zero throttle
    start(&s, P, 0.5f); s.armed = 0; in = (Sticks){0, 0, 0, 0}; run(&s, in, 3);
    check("rest on ground: speed", v3len(s.vel), 0, 0.02f, "m/s");
    check("rest on ground: height", s.pos.y - P->radius, -0.002f, 0.004f, "m");
    s.armed = 1; run(&s, in, 3); sim_euler(&s, &r0, &p0, &y0);
    check("armed idle on ground: tilt", (fabsf(r0) + fabsf(p0)) / DEG, 0, 2, "deg");
    check("armed idle on ground: height", s.pos.y - P->radius, -0.002f, 0.02f, "m");
    // crash detection + box collision
    start(&s, P, 2); s.crash_speed = 6.5f; Box wall = {0, 5, -6, 10, 5, 0.5f, 1, 0};
    in = (Sticks){lo, 0, 0, 0}; s.vel = v3(0, 0, -15);
    for (int i = 0; i < 3000; i++) sim_step(&s, &in, DT, &wall, 1);
    check("wall hit at 15 m/s: crashed", s.crashed, 1, 1, "");
    check("wall hit: stays in front of wall", s.pos.z, -5.5f, 50, "m");
    // long random flight: must stay finite and the quaternion normalised
    start(&s, P, 500); unsigned r = 12345; int bad = 0; float wmx = 0;
    for (int i = 0; i < 120000; i++) {
        if (i % 150 == 0) { r = r * 1664525u + 1013904223u; in.thr = (r >> 8 & 255) / 255.0f; in.roll = (r >> 16 & 255) / 127.5f - 1; r = r * 1664525u + 1013904223u; in.pitch = (r >> 8 & 255) / 127.5f - 1; in.yaw = (r >> 16 & 255) / 127.5f - 1; }
        sim_step(&s, &in, DT, 0, 0);
        float qn = s.q.w * s.q.w + s.q.x * s.q.x + s.q.y * s.q.y + s.q.z * s.q.z;
        if (!(qn > 0.999f && qn < 1.001f) || !(v3len(s.vel) < 150) || !(v3len(s.w) < 60) || !(s.pos.y > -0.5f)) bad++;
        if (!s.contact && s.pos.y > 1 && v3len(s.w) > wmx) wmx = v3len(s.w);
    }
    check("random flight 120 s: bad steps", bad, 0, 0, "");
    printf("  (max airborne rate in random flight: %.0f deg/s)\n", wmx / DEG);
    // battery drain at hover (realistic mode)
    start(&s, P, 50); s.infinite_batt = 0; s.soc = 1; in = (Sticks){lo, 0, 0, 0}; run(&s, in, 60);
    check("hover flight time estimate", 60.0f / (1.0f - s.soc) / 60.0f * 0.8f, 2.5f, 14, "min");
}

int main(int argc, char **argv) {
    for (int i = 0; i < QUAD_PRESET_COUNT; i++) test_quad(&QUAD_PRESETS[i], 1);
    // rate curve spot checks (Actual rates): centre slope and end point
    RateCurve rc = {150, 650, 0.4f};
    printf("== rates ==\n");
    check("rate at 100% stick", rate_curve(&rc, 1), 650, 650, "deg/s");
    check("slope at centre", rate_curve(&rc, 0.01f) / 0.01f, 150, 153, "deg/s");
    check("rate at 50% stick", rate_curve(&rc, 0.5f), 150 * 0.5f + 500 * 0.5f * (0.4f / 32 + 0.6f * 0.5f) - 0.01f, 150 * 0.5f + 500 * 0.5f * (0.4f / 32 + 0.6f * 0.5f) + 0.01f, "deg/s");
    check("odd symmetry", rate_curve(&rc, -0.7f) + rate_curve(&rc, 0.7f), -0.001f, 0.001f, "deg/s");
    printf("%s (%d failed)\n", fails ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED", fails);
    (void)argc; (void)argv;
    return fails ? 1 : 0;
}
