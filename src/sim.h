// sim.h - quadcopter flight physics (no graphics, no SDL). 1 kHz rigid body + motors + rate controller.
// Axes: world Y up. Body: +x right, +y up (thrust), +z back; the nose points along -z.
#ifndef SIM_H
#define SIM_H
#include <math.h>

typedef struct { float x, y, z; } V3;
typedef struct { float w, x, y, z; } Quat;

static inline V3 v3(float x, float y, float z) { V3 r = {x, y, z}; return r; }
static inline V3 v3add(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 v3sub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 v3mul(V3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline float v3dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 v3cross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float v3len(V3 a) { return sqrtf(v3dot(a, a)); }
static inline V3 v3norm(V3 a) { float l = v3len(a); return l > 1e-9f ? v3mul(a, 1.0f / l) : v3(0, 0, 0); }
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

Quat q_mul(Quat a, Quat b);
Quat q_axis(V3 axis, float angle);          // unit axis
Quat q_norm(Quat q);
V3 q_rot(Quat q, V3 v);                     // body -> world
V3 q_irot(Quat q, V3 v);                    // world -> body

typedef struct {
    const char *name;
    float mass;                 // kg, all-up
    float arm;                  // m, motor offset from the centre on each of x and z (X layout)
    float Ix, Iy, Iz;           // kg m^2: pitch axis (x), yaw axis (y), roll axis (z)
    float thrust_max;           // N per motor, static, at full throttle on a fresh pack (sagged voltage)
    float thr_exp;              // thrust fraction = command ^ thr_exp (1.5 fits bench thrust data and idle)
    float kq;                   // m: propeller reaction torque / thrust
    float rotor_k;              // N m s: yaw reaction torque per unit of d(rpm fraction)/dt
    float tau_up, tau_dn;       // s: motor+prop time constants (spin up / spin down)
    float idle;                 // throttle command at idle when armed (dshot idle)
    float v0;                   // m/s: axial inflow speed at which thrust reaches zero at full rpm
    float cda_x, cda_y, cda_z;  // m^2: drag areas (Cd*A) for flow along body x (side), y (top), z (front)
    float rotor_drag;           // N per (m/s) at full rpm: linear rotor drag in the rotor plane
    int cells;                  // battery cells in series
    float r_int;                // ohm: pack + wiring resistance
    float i_max;                // A at full throttle
    float cap_ah;               // Ah
    float wash;                 // prop-wash strength multiplier (1 = realistic)
    float radius;               // m: collision sphere radius (one per motor + centre)
    float prop_r;               // m: propeller radius
    float rpm_max;              // rpm at n = 1 (sound)
    int blades;
} QuadParams;

typedef struct { float center, max, expo; } RateCurve;   // "Actual" rates: deg/s, deg/s, 0..1
typedef struct { float thr, roll, pitch, yaw; } Sticks;   // thr 0..1; roll right+, pitch forward(nose down)+, yaw right+
// Collision box: centre, half sizes, cos/sin of the yaw about Y, and ps = sin of a pitch about the box's own
// x axis applied before the yaw (0 = upright; used for roof slopes and ramps).
typedef struct { float cx, cy, cz, hx, hy, hz, cs, sn, ps; } Box;
static inline V3 box_local(const Box *B, V3 d) {          // world offset from the centre -> box frame
    float lx = d.x * B->cs - d.z * B->sn, lz = d.x * B->sn + d.z * B->cs, ly = d.y;
    if (B->ps != 0.0f) { float pc = sqrtf(1.0f - B->ps * B->ps), y = ly * pc + lz * B->ps; lz = lz * pc - ly * B->ps; ly = y; }
    return v3(lx, ly, lz);
}
static inline V3 box_world(const Box *B, V3 n) {          // direction in the box frame -> world
    if (B->ps != 0.0f) { float pc = sqrtf(1.0f - B->ps * B->ps), y = n.y * pc - n.z * B->ps; n.z = n.y * B->ps + n.z * pc; n.y = y; }
    return v3(n.x * B->cs + n.z * B->sn, n.y, -n.x * B->sn + n.z * B->cs);
}
static inline float box_dist(const Box *B, V3 p) {        // distance from a point to the box (0 inside)
    V3 l = box_local(B, v3(p.x - B->cx, p.y - B->cy, p.z - B->cz));
    float ex = fmaxf(fabsf(l.x) - B->hx, 0), ey = fmaxf(fabsf(l.y) - B->hy, 0), ez = fmaxf(fabsf(l.z) - B->hz, 0);
    return sqrtf(ex * ex + ey * ey + ez * ez);
}

typedef struct {
    QuadParams P;
    RateCurve rate[3];          // roll, pitch, yaw
    int angle_mode;             // 0 = acro (rate), 1 = angle (self-level)
    int yaw_level;              // yaw stick turns about the vertical (world up) instead of the body axis, while upright
    int infinite_batt;
    float crash_speed;          // m/s impact speed (along the surface normal) that counts as a crash; 0 = never
    // rigid body
    V3 pos, vel;
    Quat q;
    V3 w;                       // body angular velocity, rad/s
    float n[4];                 // motor rpm fraction 0..~1.1 (FR, FL, RR, RL)
    // battery
    float soc, volt, amps, mah, vref, hover_thr;
    // status
    int armed, crashed, contact;
    float impact;               // hardest impact speed since it was last cleared by the caller
    float thrust_now;           // N, total
    float wash_now;             // 0..1 prop wash intensity
    float t;
    // controller state
    Sticks rc;                  // smoothed sticks
    V3 iterm, w_prev, dterm, sp_prev, sp, sp_lpf;
    float noise[4];
    unsigned rng;
    int sp_override_on;         // tests: bypass sticks for the rate setpoint
    V3 sp_override;
    // terrain: height of the ground at (x, z) and its unit normal. NULL = flat ground at y = 0.
    // Set it after sim_init() (which clears the struct) and before sim_reset().
    float (*ground)(void *ud, float x, float z, V3 *n);
    void *ground_ud;
    float agl;                  // height of the centre above the ground (or deck) under it (updated every step)
    int has_deck;               // the caller may supply the top of the box under the drone (roof, bridge deck) ...
    float deck;                 // ... so the ground effect works there too
    V3 rest_n;                  // normal of the surface last touched
} Sim;

extern const QuadParams QUAD_PRESETS[];
extern const int QUAD_PRESET_COUNT;

float rate_curve(const RateCurve *r, float x);          // deg/s for stick x in -1..1
void sim_init(Sim *s, const QuadParams *p);
void sim_reset(Sim *s, V3 pos, float yaw);              // on the spot, level, disarmed, fresh battery
float sim_hover_throttle(const Sim *s);                 // throttle (0..1) that hovers in still air
void sim_step(Sim *s, const Sticks *in, float dt, const Box *boxes, int nboxes);
void sim_euler(const Sim *s, float *roll, float *pitch, float *yaw);  // rad: roll right+, pitch up+, yaw left+
#endif
