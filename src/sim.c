// sim.c - quadcopter flight physics. See sim.h for axes and units.
//
// Model, per 1 ms step:
//   sticks -> RC smoothing -> Betaflight "Actual" rate curves -> rate setpoint (or self-level in angle mode)
//   -> rate PID with feedforward (in angular-acceleration units) -> torque demand
//   -> airmode mixer in the thrust domain (scale on saturation, shift the collective) -> per-motor rpm target
//   -> motor lag (different up/down) -> thrust = Tmax * n^2 * inflow loss * prop wash * ground effect
//   -> forces: thrust, gravity, quadratic body drag (per body axis), linear rotor drag
//   -> torques: thrust differences, prop reaction + rotor acceleration (yaw), gyroscopic term, air damping
//   -> semi-implicit Euler, quaternion attitude; sphere contacts against the ground and boxes.
#include "sim.h"
#include <string.h>

#define GRAV 9.81f
#define RHO 1.225f
#define DEG 0.01745329252f

// Motor layout: FR, FL, RR, RL.  SX/SZ = sign of the motor position, SPIN = +1 for a prop turning CCW seen from above.
static const float SX[4] = {+1, -1, +1, -1};
static const float SZ[4] = {-1, -1, +1, +1};
static const float SPIN[4] = {+1, -1, -1, +1};

// Controller gains in physical units (demanded angular acceleration per rad/s of rate error, etc.).
#define KP_RP 115.0f
#define KD_RP 1.7f
#define KI_RP 250.0f
#define KFF_RP 0.6f
#define KP_YAW 45.0f
#define KI_YAW 150.0f
#define KFF_YAW 0.3f
#define ITERM_MAX 60.0f          // rad/s^2
#define RC_SMOOTH_HZ 30.0f
#define DTERM_HZ 90.0f

// Numbers: see docs in apps/fpv/README.md (bench thrust data, published quad identification papers, CFD drag).
// thrust_max is per motor at the sagged full-throttle voltage of a fresh pack (vref = cells*4.2 - i_max*r_int).
const QuadParams QUAD_PRESETS[] = {
    {   .name = "5\" Freestyle 6S",
        .mass = 0.70f, .arm = 0.0795f, .Ix = 0.0022f, .Iy = 0.0034f, .Iz = 0.0017f,
        .thrust_max = 11.7f, .thr_exp = 1.5f, .kq = 0.0135f, .rotor_k = 0.0107f,
        .tau_up = 0.030f, .tau_dn = 0.035f, .idle = 0.055f, .v0 = 50.5f,
        .cda_x = 0.010f, .cda_y = 0.019f, .cda_z = 0.007f, .rotor_drag = 0.39f,
        .cells = 6, .r_int = 0.025f, .i_max = 107.0f, .cap_ah = 1.3f,
        .wash = 1.0f, .radius = 0.07f, .prop_r = 0.0635f, .rpm_max = 29240.0f, .blades = 3 },
    {   .name = "5\" Racer 6S",
        .mass = 0.58f, .arm = 0.0780f, .Ix = 0.0018f, .Iy = 0.0028f, .Iz = 0.0014f,
        .thrust_max = 12.8f, .thr_exp = 1.5f, .kq = 0.0135f, .rotor_k = 0.0110f,
        .tau_up = 0.026f, .tau_dn = 0.032f, .idle = 0.055f, .v0 = 55.0f,
        .cda_x = 0.008f, .cda_y = 0.016f, .cda_z = 0.0055f, .rotor_drag = 0.36f,
        .cells = 6, .r_int = 0.022f, .i_max = 120.0f, .cap_ah = 1.1f,
        .wash = 1.0f, .radius = 0.07f, .prop_r = 0.0635f, .rpm_max = 31500.0f, .blades = 3 },
    {   .name = "3\" Cinewhoop 4S",
        .mass = 0.34f, .arm = 0.050f, .Ix = 0.00055f, .Iy = 0.00090f, .Iz = 0.00045f,
        .thrust_max = 4.0f, .thr_exp = 1.5f, .kq = 0.009f, .rotor_k = 0.0023f,
        .tau_up = 0.030f, .tau_dn = 0.035f, .idle = 0.06f, .v0 = 36.0f,
        .cda_x = 0.010f, .cda_y = 0.022f, .cda_z = 0.010f, .rotor_drag = 0.22f,
        .cells = 4, .r_int = 0.030f, .i_max = 50.0f, .cap_ah = 0.85f,
        .wash = 0.8f, .radius = 0.055f, .prop_r = 0.038f, .rpm_max = 36000.0f, .blades = 3 },
    {   .name = "Tiny Whoop 1S",
        .mass = 0.027f, .arm = 0.023f, .Ix = 1.5e-5f, .Iy = 2.6e-5f, .Iz = 1.4e-5f,
        .thrust_max = 0.28f, .thr_exp = 1.5f, .kq = 0.005f, .rotor_k = 6.0e-5f,
        .tau_up = 0.030f, .tau_dn = 0.040f, .idle = 0.07f, .v0 = 21.5f,
        .cda_x = 0.0025f, .cda_y = 0.0050f, .cda_z = 0.0025f, .rotor_drag = 0.018f,
        .cells = 1, .r_int = 0.070f, .i_max = 12.0f, .cap_ah = 0.30f,
        .wash = 0.7f, .radius = 0.024f, .prop_r = 0.0155f, .rpm_max = 50000.0f, .blades = 3 },
};
const int QUAD_PRESET_COUNT = sizeof(QUAD_PRESETS) / sizeof(QUAD_PRESETS[0]);

// ----------------------------------------------------------------------------- quaternions
Quat q_mul(Quat a, Quat b) {
    Quat r = { a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
               a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
               a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
               a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w };
    return r;
}
Quat q_axis(V3 ax, float ang) {
    float s = sinf(ang * 0.5f);
    Quat r = { cosf(ang * 0.5f), ax.x * s, ax.y * s, ax.z * s };
    return r;
}
Quat q_norm(Quat q) {
    float l = sqrtf(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    if (l < 1e-12f) { Quat id = {1, 0, 0, 0}; return id; }
    l = 1.0f / l;
    Quat r = { q.w * l, q.x * l, q.y * l, q.z * l };
    return r;
}
V3 q_rot(Quat q, V3 v) {
    V3 u = v3(q.x, q.y, q.z);
    V3 t = v3mul(v3cross(u, v), 2.0f);
    return v3add(v3add(v, v3mul(t, q.w)), v3cross(u, t));
}
V3 q_irot(Quat q, V3 v) {
    Quat c = { q.w, -q.x, -q.y, -q.z };
    return q_rot(c, v);
}

// ----------------------------------------------------------------------------- helpers
// Betaflight "Actual" rates: centre sensitivity and max rate in deg/s, expo 0..1.
float rate_curve(const RateCurve *r, float x) {
    x = clampf(x, -1, 1);
    float ax = fabsf(x);
    float expof = ax * (x * x * x * x * x * r->expo + x * (1.0f - r->expo));
    float move = r->max - r->center;
    if (move < 0) move = 0;
    return x * r->center + move * expof;
}

static float cell_voltage(float soc) {       // open-circuit volts per cell
    soc = clampf(soc, 0, 1);
    return soc > 0.1f ? 3.55f + 0.65f * (soc - 0.1f) / 0.9f : 3.0f + 5.5f * soc;
}

// Throttle command (0..1) -> fraction of the available static thrust.
static float thrust_curve(const QuadParams *P, float c) {
    return powf(c < 0 ? 0 : c, P->thr_exp);
}

static float frand(Sim *s) {                 // uniform -1..1
    s->rng ^= s->rng << 13; s->rng ^= s->rng >> 17; s->rng ^= s->rng << 5;
    return (float)(s->rng & 0xFFFFFF) / 8388608.0f - 1.0f;
}

void sim_init(Sim *s, const QuadParams *p) {
    memset(s, 0, sizeof(*s));
    s->P = *p;
    s->rate[0] = s->rate[1] = (RateCurve){ 70, 560, 0.50f };
    s->rate[2] = (RateCurve){ 90, 450, 0.40f };
    s->crash_speed = 6.5f;
    s->rng = 0x1234567u;
    s->vref = p->cells * 4.2f - p->i_max * p->r_int;
    s->hover_thr = sim_hover_throttle(s);
    sim_reset(s, v3(0, p->radius, 0), 0);
}

void sim_reset(Sim *s, V3 pos, float yaw) {
    s->pos = pos; s->vel = v3(0, 0, 0);
    s->q = q_axis(v3(0, 1, 0), yaw);
    s->w = v3(0, 0, 0);
    for (int i = 0; i < 4; i++) { s->n[i] = 0; s->noise[i] = 0; }
    s->soc = s->infinite_batt ? 0.9f : 1.0f;
    s->volt = s->P.cells * cell_voltage(s->soc);
    s->amps = 0; s->mah = 0;
    s->armed = 0; s->crashed = 0; s->contact = 0; s->impact = 0;
    s->thrust_now = 0; s->wash_now = 0;
    s->rc = (Sticks){0, 0, 0, 0};
    s->iterm = s->w_prev = s->dterm = s->sp_prev = s->sp = s->sp_lpf = v3(0, 0, 0);
    s->rest_n = v3(0, 1, 0);
    s->agl = pos.y - (s->ground ? s->ground(s->ground_ud, pos.x, pos.z, 0) : 0.0f);
}

float sim_hover_throttle(const Sim *s) {
    const QuadParams *P = &s->P;
    float v = P->cells * cell_voltage(0.85f);
    float vf = v / s->vref;
    float y = P->mass * GRAV / (4.0f * P->thrust_max * vf * vf);   // thrust fraction needed
    float c = powf(clampf(y, 0, 1), 1.0f / P->thr_exp);
    return clampf((c - P->idle) / (1.0f - P->idle), 0.02f, 0.95f);
}

void sim_euler(const Sim *s, float *roll, float *pitch, float *yaw) {
    V3 f = q_rot(s->q, v3(0, 0, -1)), r = q_rot(s->q, v3(1, 0, 0)), u = q_rot(s->q, v3(0, 1, 0));
    if (pitch) *pitch = asinf(clampf(f.y, -1, 1));
    if (roll) *roll = atan2f(-r.y, u.y);
    if (yaw) *yaw = atan2f(-f.x, -f.z);
}

// One contact: `arm` is the contact point relative to the centre of mass (world), n the surface normal.
static void contact(Sim *s, V3 arm, V3 n, float depth) {
    const QuadParams *P = &s->P;
    s->contact = 1;
    s->pos = v3add(s->pos, v3mul(n, depth));
    V3 ww = q_rot(s->q, s->w);
    V3 vp = v3add(s->vel, v3cross(ww, arm));
    float vn = v3dot(vp, n);
    if (vn >= 0) return;
    if (-vn > s->impact) s->impact = -vn;
    float e = (-vn > 1.0f) ? 0.30f : 0.0f;
    V3 rn = q_irot(s->q, v3cross(arm, n));
    V3 irn = q_rot(s->q, v3(rn.x / P->Ix, rn.y / P->Iy, rn.z / P->Iz));
    float k = 1.0f / P->mass + v3dot(v3cross(irn, arm), n);
    float j = -(1.0f + e) * vn / k;
    V3 J = v3mul(n, j);
    // friction along the sliding direction
    V3 vt = v3sub(vp, v3mul(n, vn));
    float vtl = v3len(vt);
    if (vtl > 1e-3f) {
        V3 td = v3mul(vt, 1.0f / vtl);
        V3 rt = q_irot(s->q, v3cross(arm, td));
        V3 irt = q_rot(s->q, v3(rt.x / P->Ix, rt.y / P->Iy, rt.z / P->Iz));
        float kt = 1.0f / P->mass + v3dot(v3cross(irt, arm), td);
        float jt = vtl / kt;
        if (jt > 0.6f * j) jt = 0.6f * j;
        J = v3sub(J, v3mul(td, jt));
    }
    s->vel = v3add(s->vel, v3mul(J, 1.0f / P->mass));
    V3 dl = q_irot(s->q, v3cross(arm, J));
    s->w = v3add(s->w, v3(dl.x / P->Ix, dl.y / P->Iy, dl.z / P->Iz));
    float wl = v3len(s->w);                       // a real frame flexes; cap the spin a point impact can cause
    if (wl > 45.0f) s->w = v3mul(s->w, 45.0f / wl);
}

static void collide(Sim *s, const Box *bx, int nb, V3 p0) {
    const QuadParams *P = &s->P;
    float a = P->arm, R = P->radius;
    const V3 pts[5] = { {a, 0, -a}, {-a, 0, -a}, {a, 0, a}, {-a, 0, a}, {0, 0, 0} };
    s->contact = 0;
    for (int i = 0; i < 5; i++) {
        V3 rw = q_rot(s->q, pts[i]);
        V3 c = v3add(s->pos, rw);
        {                                          // ground: the terrain's local plane under this sphere
            V3 gn = v3(0, 1, 0);
            float gh = s->ground ? s->ground(s->ground_ud, c.x, c.z, &gn) : 0.0f;
            float d = (c.y - gh) * gn.y;
            if (i == 4) s->agl = c.y - (s->has_deck && s->deck > gh && s->deck <= c.y ? s->deck : gh);
            if (d < R) { contact(s, v3sub(rw, v3mul(gn, R)), gn, R - d); s->rest_n = gn; c = v3add(s->pos, rw); }
        }
        for (int b = 0; b < nb; b++) {
            const Box *B = &bx[b];
            V3 l = box_local(B, v3(c.x - B->cx, c.y - B->cy, c.z - B->cz));
            float lx = l.x, ly = l.y, lz = l.z;
            float qx = clampf(lx, -B->hx, B->hx), qy = clampf(ly, -B->hy, B->hy), qz = clampf(lz, -B->hz, B->hz);
            float ex = lx - qx, ey = ly - qy, ez = lz - qz;
            float d2 = ex * ex + ey * ey + ez * ez;
            if (d2 >= R * R) continue;
            float nx, ny, nz, depth;
            if (d2 > 1e-10f) {
                float d = sqrtf(d2);
                nx = ex / d; ny = ey / d; nz = ez / d; depth = R - d;
            } else {                               // centre is inside the box: leave through the nearest face
                float px = B->hx - fabsf(lx), py = B->hy - fabsf(ly), pz = B->hz - fabsf(lz);
                nx = ny = nz = 0;
                if (px <= py && px <= pz) { nx = lx > 0 ? 1 : -1; depth = px + R; }
                else if (py <= pz) { ny = ly > 0 ? 1 : -1; depth = py + R; }
                else { nz = lz > 0 ? 1 : -1; depth = pz + R; }
            }
            V3 n = box_world(B, v3(nx, ny, nz));
            contact(s, v3sub(rw, v3mul(n, R)), n, depth);
            if (n.y > 0.5f) s->rest_n = n;
            c = v3add(s->pos, rw);
        }
    }
    // Resting flat with little thrust: kill the tiny creep the one-pass contact solver leaves behind.
    if (s->contact && s->thrust_now < 0.6f * P->mass * GRAV) {
        V3 up = q_rot(s->q, v3(0, 1, 0));
        // (only where friction would hold it anyway: slopes under about 28 degrees)
        if (fabsf(v3dot(up, s->rest_n)) > 0.97f && s->rest_n.y > 0.88f && v3dot(s->vel, s->vel) < 0.0025f && v3dot(s->w, s->w) < 0.09f) {
            s->vel = v3(0, 0, 0);
            s->w = v3(0, 0, 0);
            // and do not slide: keep only the part of this step's move that is along the surface normal
            s->pos = v3add(p0, v3mul(s->rest_n, v3dot(v3sub(s->pos, p0), s->rest_n)));
        }
    }
}

void sim_step(Sim *s, const Sticks *in, float dt, const Box *boxes, int nboxes) {
    const QuadParams *P = &s->P;
    const V3 p0 = s->pos;
    s->t += dt;

    // --- RC smoothing (like Betaflight's rc smoothing): gamepad updates arrive in steps
    float a = 1.0f - expf(-dt * 6.2832f * RC_SMOOTH_HZ);
    s->rc.thr += (clampf(in->thr, 0, 1) - s->rc.thr) * a;
    s->rc.roll += (clampf(in->roll, -1, 1) - s->rc.roll) * a;
    s->rc.pitch += (clampf(in->pitch, -1, 1) - s->rc.pitch) * a;
    s->rc.yaw += (clampf(in->yaw, -1, 1) - s->rc.yaw) * a;

    // --- rate setpoint (pilot sense), then to body axes: x = pitch up, y = yaw left, z = roll left
    float rr = rate_curve(&s->rate[0], s->rc.roll) * DEG;
    float pr = rate_curve(&s->rate[1], s->rc.pitch) * DEG;
    float yr = rate_curve(&s->rate[2], s->rc.yaw) * DEG;
    if (s->angle_mode) {
        float roll, pitch;
        sim_euler(s, &roll, &pitch, 0);
        const float amax = 55.0f * DEG, k = 6.0f, lim = 500.0f * DEG;
        rr = clampf((s->rc.roll * amax - roll) * k, -lim, lim);
        pr = clampf(-(-s->rc.pitch * amax - pitch) * k, -lim, lim);
    }
    V3 sp = v3(-pr, -yr, -rr);
    if (s->yaw_level) {
        // Level yaw: turn about the world vertical, so a tilted quad carves a flat turn and keeps its tilt to the
        // horizon (with body yaw, a quad pitched 60 deg forward rolls over when yawing). Fades back to body yaw
        // as the quad nears knife-edge or inverted (flips, dives), where "vertical" means nothing to the pilot.
        V3 wu = q_irot(s->q, v3(0, 1, 0));                  // world up in body axes
        float k = clampf(wu.y / 0.35f, 0, 1);
        k = k * k * (3 - 2 * k);
        V3 ax = v3add(v3mul(wu, k), v3(0, 1 - k, 0));
        float al = v3len(ax);
        if (al > 1e-4f) sp = v3add(v3(-pr, 0, -rr), v3mul(ax, -yr / al));
    }
    if (s->sp_override_on) sp = s->sp_override;
    s->sp = sp;

    // --- rate PID + feedforward, output = demanded angular acceleration
    V3 err = v3sub(sp, s->w);
    int grounded = s->contact && s->rc.thr < 0.5f * s->hover_thr;
    if (!s->armed || grounded) s->iterm = v3(0, 0, 0);
    else {
        // "I-term relax": do not wind up while the setpoint is moving fast (prevents bounce-back after flips)
        float al = 1.0f - expf(-dt * 6.2832f * 15.0f);
        s->sp_lpf = v3add(s->sp_lpf, v3mul(v3sub(sp, s->sp_lpf), al));
        V3 hp = v3sub(sp, s->sp_lpf);
        const float rl = 40.0f * DEG;
        float fx = clampf(1.0f - fabsf(hp.x) / rl, 0, 1), fy = clampf(1.0f - fabsf(hp.y) / rl, 0, 1), fz = clampf(1.0f - fabsf(hp.z) / rl, 0, 1);
        if (s->contact) { fx = fy = fz = 0; s->iterm = v3mul(s->iterm, 1.0f - 4.0f * dt); }   // touching something: do not wind the I-term, bleed it off
        s->iterm.x = clampf(s->iterm.x + err.x * KI_RP * dt * fx, -ITERM_MAX, ITERM_MAX);
        s->iterm.y = clampf(s->iterm.y + err.y * KI_YAW * dt * fy, -ITERM_MAX, ITERM_MAX);
        s->iterm.z = clampf(s->iterm.z + err.z * KI_RP * dt * fz, -ITERM_MAX, ITERM_MAX);
    }
    float ad = 1.0f - expf(-dt * 6.2832f * DTERM_HZ);
    V3 wd = v3mul(v3sub(s->w, s->w_prev), 1.0f / dt);
    s->dterm = v3add(s->dterm, v3mul(v3sub(wd, s->dterm), ad));
    s->w_prev = s->w;
    V3 spd = v3mul(v3sub(sp, s->sp_prev), 1.0f / dt);
    s->sp_prev = sp;
    V3 alpha = v3(KP_RP * err.x + s->iterm.x - KD_RP * s->dterm.x + KFF_RP * spd.x,
                  KP_YAW * err.y + s->iterm.y + KFF_YAW * spd.y,
                  KP_RP * err.z + s->iterm.z - KD_RP * s->dterm.z + KFF_RP * spd.z);
    V3 tau = v3(alpha.x * P->Ix, alpha.y * P->Iy, alpha.z * P->Iz);
    if (grounded) tau = v3(0, 0, 0);               // don't fight the ground at zero throttle

    // --- battery
    float n3 = 0, nsum = 0;
    for (int i = 0; i < 4; i++) { float n = s->n[i]; n3 += n * n * n; nsum += n; }
    float navg = nsum * 0.25f;
    float amps = P->i_max * n3 * 0.25f * (s->vref / (s->volt > 1 ? s->volt : 1)) + (s->armed ? 0.8f + 0.5f * P->i_max / 107.0f : 0.3f);
    s->amps += (amps - s->amps) * clampf(dt / 0.03f, 0, 1);
    if (!s->infinite_batt) {
        s->soc -= s->amps * dt / (P->cap_ah * 3600.0f);
        if (s->soc < 0) s->soc = 0;
    }
    s->mah += s->amps * dt / 3.6f;
    float vt = P->cells * cell_voltage(s->soc) - s->amps * P->r_int;
    s->volt += (vt - s->volt) * clampf(dt / 0.05f, 0, 1);
    float vf = s->volt / s->vref;
    float tavail = P->thrust_max * vf * vf;        // static thrust per motor available right now
    if (!s->infinite_batt) tavail *= clampf(s->soc / 0.03f, 0.0f, 1.0f);   // empty pack: no power left

    // --- mixer (thrust domain, airmode)
    float nt[4] = {0, 0, 0, 0};
    if (s->armed) {
        float c = P->idle + (1.0f - P->idle) * s->rc.thr;
        float tmin = tavail * thrust_curve(P, P->idle), tmax = tavail;
        float tc = tavail * thrust_curve(P, c);
        float d[4], y[4], dmin = 1e9f, dmax = -1e9f;
        float ylim = 0.30f * tavail;
        for (int i = 0; i < 4; i++) {                // roll and pitch first, yaw (y) is mixed in last
            y[i] = clampf(-SPIN[i] * tau.y / (4.0f * P->kq), -ylim, ylim);
            d[i] = -SZ[i] * tau.x / (4.0f * P->arm) + SX[i] * tau.z / (4.0f * P->arm);
            if (d[i] < dmin) dmin = d[i];
            if (d[i] > dmax) dmax = d[i];
        }
        float range = dmax - dmin, avail = tmax - tmin;
        if (range > avail) {
            float k = avail / range;
            for (int i = 0; i < 4; i++) d[i] *= k;
            dmin *= k; dmax *= k;
        }
        tc = clampf(tc, tmin - dmin, tmax - dmax);   // airmode: roll and pitch move the collective as needed
        // Yaw may move the collective only a little (like Betaflight's yaw limits): at zero throttle a hard yaw
        // otherwise spins two motors up to near hover thrust and throws the quad up. What does not fit is scaled down.
        float lo = 1e9f, hi = -1e9f, ys = 0.07f * tavail;
        for (int i = 0; i < 4; i++) { float t = tc + d[i] + y[i]; if (t < lo) lo = t; if (t > hi) hi = t; }
        if (lo < tmin) tc += fminf(fminf(tmin - lo, ys), fmaxf(0, tmax - (tc + dmax)));
        else if (hi > tmax) tc -= fminf(fminf(hi - tmax, ys), fmaxf(0, tc + dmin - tmin));
        float ky = 1;
        for (int i = 0; i < 4; i++) {
            float room = y[i] < 0 ? tc + d[i] - tmin : tmax - tc - d[i], need = fabsf(y[i]);
            if (need > 1e-9f && room < need) ky = fminf(ky, fmaxf(room, 0) / need);
        }
        for (int i = 0; i < 4; i++) {
            float t = tc + d[i] + ky * y[i];
            if (t < 0) t = 0;
            nt[i] = sqrtf(t / P->thrust_max);
        }
    }

    // --- motors and thrust
    V3 vb = q_irot(s->q, s->vel);
    V3 up = q_rot(s->q, v3(0, 1, 0));
    float vax = vb.y, sp2 = v3dot(s->vel, s->vel);
    // Prop wash: sinking along the thrust axis into its own wake (vortex-ring regime, 0..2 x induced velocity),
    // fading out when there is enough sideways speed to fly out of the wake.
    float desc = -vax, wash = 0;
    if (desc > 0 && s->armed) {
        float vh = sqrtf((s->thrust_now * 0.25f + 0.02f * P->mass * GRAV) / (2.0f * RHO * 3.14159f * P->prop_r * P->prop_r));
        float sv = clampf(desc / vh, 0, 2), b = sinf(1.5708f * sv);
        float vlat = sqrtf(vb.x * vb.x + vb.z * vb.z);
        wash = b * b * clampf(1.0f - vlat / (2.75f * desc), 0, 1);
    }
    s->wash_now = wash;
    // Ground effect (Cheeseman-Bennett style, clamped): only within about one prop diameter of the ground
    float ge = 1.0f, zr = s->agl > 0.3f * P->prop_r ? s->agl : 0.3f * P->prop_r;
    if (zr < 5.0f * P->prop_r && up.y > 0) {
        float k = P->prop_r / (4.0f * zr), g = 1.0f / (1.0f - 3.4f * k * k);
        if (g > 1.30f || g < 0) g = 1.30f;
        ge = 1.0f + (g - 1.0f) * up.y;
    }
    float an = 1.0f - expf(-dt * 6.2832f * 10.0f);
    float T[4], dn[4], ttot = 0, nmean = 0;
    for (int i = 0; i < 4; i++) {
        float tm = nt[i] > s->n[i] ? P->tau_up : P->tau_dn;
        dn[i] = (nt[i] - s->n[i]) / tm;
        s->n[i] += dn[i] * dt;
        float n = s->n[i];
        s->noise[i] += (frand(s) * 9.8f - s->noise[i]) * an;      // about unit RMS after the 10 Hz filter
        float x = vax / (P->v0 * (n > 0.08f ? n : 0.08f));
        float infl = x >= 1 ? 0 : x >= 0 ? 1.0f - 0.65f * x - 0.35f * x * x : (1.0f - 0.65f * x < 1.15f ? 1.0f - 0.65f * x : 1.15f);
        float w = 1.0f - P->wash * wash * (0.15f - 0.25f * clampf(s->noise[i], -3, 3));
        if (w < 0.1f) w = 0.1f;
        T[i] = P->thrust_max * n * n * infl * w * ge;
        ttot += T[i];
        nmean += 0.25f * n;
    }
    // Windmilling props (dives, pull-outs, flat falls): with air coming up through them, spinning props catch it
    // like an autogyro rotor, even at idle. Disk force about rho*A*V*|vax| (a low aspect ratio disk, lift slope
    // about 2/rad) up to a flat-plate force at high angles, worth more the faster the tips move compared to the
    // airspeed. Where it exceeds the props' own thrust, the difference pushes along the thrust axis (all props
    // alike, so no torque). This is what lets a quad carve and pull out of a dive with the throttle at zero.
    if (vax < 0) {
        float A = 3.14159f * P->prop_r * P->prop_r, V = sqrtf(sp2), ua = -vax;
        float tip = nmean * P->rpm_max * 0.10472f * P->prop_r, e = tip / (tip + V + 1e-3f);
        float vedge = sqrtf(vb.x * vb.x + vb.z * vb.z);
        float D = fminf(RHO * A * e * ua * (0.6f * ua + vedge), 0.5f * RHO * A * e * sp2) * 4.0f;
        if (D > ttot) ttot = D;
    }
    s->thrust_now = ttot;

    // --- forces (body frame), then world
    float spd1 = sqrtf(sp2);
    V3 fb = v3(-0.5f * RHO * spd1 * P->cda_x * vb.x - P->rotor_drag * navg * vb.x,
               ttot - 0.5f * RHO * spd1 * P->cda_y * vb.y,
               -0.5f * RHO * spd1 * P->cda_z * vb.z - P->rotor_drag * navg * vb.z);
    V3 acc = v3mul(q_rot(s->q, fb), 1.0f / P->mass);
    acc.y -= GRAV;

    // --- torques (body frame)
    V3 tq = v3(0, 0, 0);
    for (int i = 0; i < 4; i++) {
        tq.x += -SZ[i] * P->arm * T[i];
        tq.z += SX[i] * P->arm * T[i];
        tq.y += -SPIN[i] * (P->kq * T[i] + P->rotor_k * dn[i]);
    }
    float wl = v3len(s->w);
    float damp = (0.0006f + 0.00008f * wl) * (P->Ix / 0.0036f);
    tq = v3sub(tq, v3mul(s->w, damp));
    V3 w = s->w;
    V3 wdot = v3((tq.x - (P->Iz - P->Iy) * w.y * w.z) / P->Ix,
                 (tq.y - (P->Ix - P->Iz) * w.z * w.x) / P->Iy,
                 (tq.z - (P->Iy - P->Ix) * w.x * w.y) / P->Iz);

    // --- integrate
    s->w = v3add(s->w, v3mul(wdot, dt));
    s->vel = v3add(s->vel, v3mul(acc, dt));
    s->pos = v3add(s->pos, v3mul(s->vel, dt));
    Quat dq = { 1.0f, s->w.x * dt * 0.5f, s->w.y * dt * 0.5f, s->w.z * dt * 0.5f };
    s->q = q_norm(q_mul(s->q, dq));

    // --- contacts
    collide(s, boxes, nboxes, p0);
    if (s->crash_speed > 0 && s->impact > s->crash_speed && s->armed) { s->crashed = 1; s->armed = 0; }
}
