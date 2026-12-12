// video.h - part of main.c (included just before main): a gameplay-clip recorder.
//   fpv-bin --video shots.txt out      -> out.mp4 (30 fps, 640x480, via ffmpeg) and out.raw (sound, s16 stereo 44.1 kHz)
// Each line of shots.txt is one shot: level gate seconds speed cam tilt [r<t> | p<t> ...]
//   level: campaign level (1-based); gate: the shot starts just before this gate (0-based), -1 = take off from the
//   level's start; speed m/s; cam 0 = FPV, 1 = chase; tilt = camera tilt; r<t> / p<t> = a roll / flip centred t s in,
//   r@<k> / p@<k> = the flip centred on passing gate k (0-based); "free" = freestyle: the gates are not shown.
// Or a free line (freestyle combos):  P map seconds tilt [tricks] : x y z v ; x y z v ; ...
//   waypoints with the speed there (m/s); y is absolute, or "12g" = 12 m above the terrain; r@k / p@k = the flip
//   centred on waypoint k. The camera looks down the line in dives (like a pilot pointing the nose at the target).
// The drone flies a smooth curve through the level's gates; its attitude comes from the curve (it leans into the
// acceleration it needs, plus drag), so it banks and pitches like a real quad. Gates count, beeps and the HUD work.
#define VS_MAX 8192
static V3 vctl[128]; static int vctln;           // control points: start, then 7 m before / after every gate
static V3 vsmp[VS_MAX]; static float vlen[VS_MAX]; static int vsn;   // dense samples and their arc length
static float v_t, v_s0, v_speed, v_flip[8], v_dt = 1.0f / 30.0f; static int v_ramp, v_nflip; static char v_fkind[8];
static Quat v_qprev; static int v_first;
static int v_custom; static float vcsp[128], vtim[VS_MAX], vspd[VS_MAX]; static V3 v_upprev;

static V3 cr_pt(V3 p0, V3 p1, V3 p2, V3 p3, float u) {     // centripetal Catmull-Rom (no loops, no cusps)
    float t0 = 0, t1 = t0 + sqrtf(fmaxf(v3len(v3sub(p1, p0)), 1e-3f)), t2 = t1 + sqrtf(fmaxf(v3len(v3sub(p2, p1)), 1e-3f)),
          t3 = t2 + sqrtf(fmaxf(v3len(v3sub(p3, p2)), 1e-3f)), t = t1 + u * (t2 - t1);
#define LERP(a, b, ta, tb) v3add(v3mul(a, (tb - t) / (tb - ta)), v3mul(b, (t - ta) / (tb - ta)))
    V3 a1 = LERP(p0, p1, t0, t1), a2 = LERP(p1, p2, t1, t2), a3 = LERP(p2, p3, t2, t3);
    V3 b1 = LERP(a1, a2, t0, t2), b2 = LERP(a2, a3, t1, t3);
    return LERP(b1, b2, t1, t2);
#undef LERP
}
static void vpath_sample(void);
static void vpath_build(void) {
    vctln = 0;
    vctl[vctln++] = v3add(sim.pos, v3(0, 1, 0));
    for (int i = 0; i < act->n && vctln < 120; i++) {
        V3 c, r, f;
        gate_axes(&W.gate[i], &c, &r, &f);
        V3 thru = gate_down(&W.gate[i]) ? v3(0, -1, 0) : f;
        vctl[vctln++] = v3sub(c, v3mul(thru, 7));
        vctl[vctln++] = v3add(c, v3mul(thru, 7));
    }
    V3 d = v3sub(vctl[vctln - 1], vctl[vctln - 2]);
    d.y = 0; d = v3len(d) > 0.1f ? v3norm(d) : v3(0, 0, -1);
    V3 e = vctl[vctln - 1];
    for (int k = 1; k <= 4; k++) vctl[vctln++] = v3add(e, v3add(v3mul(d, 30.0f * k), v3(0, 2.0f * k, 0)));
    for (int i = 0; i < vctln; i++) vcsp[i] = 20;
    vpath_sample();
}
static void vpath_sample(void) {
    vsn = 0;
    for (int i = 0; i + 1 < vctln; i++) {
        V3 p0 = i ? vctl[i - 1] : v3sub(v3mul(vctl[0], 2), vctl[1]);
        V3 p3 = i + 2 < vctln ? vctl[i + 2] : v3sub(v3mul(vctl[i + 1], 2), vctl[i]);
        for (int k = 0; k < 32 && vsn < VS_MAX; k++) {
            vsmp[vsn] = cr_pt(p0, vctl[i], vctl[i + 1], p3, k / 32.0f);
            vlen[vsn] = vsn ? vlen[vsn - 1] + v3len(v3sub(vsmp[vsn], vsmp[vsn - 1])) : 0;
            vspd[vsn] = fmaxf(1.0f, vcsp[i] + (vcsp[i + 1] - vcsp[i]) * k / 32.0f);
            vtim[vsn] = vsn ? vtim[vsn - 1] + (vlen[vsn] - vlen[vsn - 1]) / (0.5f * (vspd[vsn] + vspd[vsn - 1])) : 0;
            vsn++;
        }
    }
}
static V3 v_at(float s) {                                  // point at arc length s (straight on past the end)
    if (s <= 0) return vsmp[0];
    if (s >= vlen[vsn - 1]) { V3 d = v3norm(v3sub(vsmp[vsn - 1], vsmp[vsn - 2])); return v3add(vsmp[vsn - 1], v3mul(d, s - vlen[vsn - 1])); }
    int lo = 0, hi = vsn - 1;
    while (hi - lo > 1) { int m = (lo + hi) / 2; if (vlen[m] <= s) lo = m; else hi = m; }
    float k = (s - vlen[lo]) / fmaxf(vlen[hi] - vlen[lo], 1e-5f);
    return v3add(vsmp[lo], v3mul(v3sub(vsmp[hi], vsmp[lo]), k));
}
static float v_arc(float t) {
    if (t < 0) t = 0;
    if (v_custom) {                                        // free line: follow the time table
        if (t >= vtim[vsn - 1]) return vlen[vsn - 1] + (t - vtim[vsn - 1]) * vspd[vsn - 1];
        int lo = 0, hi = vsn - 1;
        while (hi - lo > 1) { int m = (lo + hi) / 2; if (vtim[m] <= t) lo = m; else hi = m; }
        return vlen[lo] + (vlen[hi] - vlen[lo]) * (t - vtim[lo]) / fmaxf(vtim[hi] - vtim[lo], 1e-5f);
    }
    if (!v_ramp) return v_s0 + v_speed * t;
    const float R = 1.3f;                                  // take off: speed up over R seconds
    return t < R ? v_speed * t * t / (2 * R) : v_speed * (t - R * 0.5f);
}
static V3 v_pos(float t) {
    V3 p = v_at(v_arc(t));
    float g = world_ground(&W, p.x, p.z, 0) + 1.0f;
    if (p.y < g) p.y = g;
    return p;
}
static Quat q_from_basis(V3 r, V3 u, V3 b) {               // rotation whose columns are the body x, y, z axes
    Quat q; float tr = r.x + u.y + b.z;
    if (tr > 0) { float s = sqrtf(tr + 1) * 2; q.w = 0.25f * s; q.x = (u.z - b.y) / s; q.y = (b.x - r.z) / s; q.z = (r.y - u.x) / s; }
    else if (r.x > u.y && r.x > b.z) { float s = sqrtf(1 + r.x - u.y - b.z) * 2; q.w = (u.z - b.y) / s; q.x = 0.25f * s; q.y = (u.x + r.y) / s; q.z = (b.x + r.z) / s; }
    else if (u.y > b.z) { float s = sqrtf(1 + u.y - r.x - b.z) * 2; q.w = (b.x - r.z) / s; q.x = (u.x + r.y) / s; q.y = 0.25f * s; q.z = (b.y + u.z) / s; }
    else { float s = sqrtf(1 + b.z - r.x - u.y) * 2; q.w = (r.y - u.x) / s; q.x = (b.x + r.z) / s; q.y = (b.y + u.z) / s; q.z = 0.25f * s; }
    return q_norm(q);
}
static Quat q_conj(Quat q) { Quat r = { q.w, -q.x, -q.y, -q.z }; return r; }
static V3 q_logv(Quat q) {                                 // rotation vector (axis * angle) of a unit quaternion, shortest way
    if (q.w < 0) q = (Quat){ -q.w, -q.x, -q.y, -q.z };
    float s = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z);
    if (s < 1e-7f) return v3(0, 0, 0);
    float a = 2.0f * atan2f(s, q.w);
    return v3mul(v3(q.x, q.y, q.z), a / s);
}
static Quat q_expv(V3 r) { float a = v3len(r); return a < 1e-9f ? (Quat){1, 0, 0, 0} : q_axis(v3mul(r, 1.0f / a), a); }
static Quat q_slerp1(Quat a, Quat b, float k) { return q_norm(q_mul(a, q_expv(v3mul(q_logv(q_mul(q_conj(a), b)), k)))); }

// The attitude the line asks for at time t: lean into the acceleration it needs (plus drag), nose along the motion;
// in dives (little thrust) the camera looks down the line. Also returns the velocity and the thrust vector.
static Quat v_target(float t, V3 *pv, V3 *vv, V3 *tv) {
    const float h = 0.2f;                                  // wide enough that the sampled curve gives a clean 2nd derivative
    V3 pm = v_pos(t - h), p = v_pos(t), pp = v_pos(t + h);
    V3 vel = v3mul(v3sub(pp, pm), 0.5f / h);
    V3 acc = v3mul(v3add(v3sub(pp, v3mul(p, 2)), pm), 1.0f / (h * h));
    float sp = v3len(vel);
    V3 thr = v3add(v3add(acc, v3(0, 9.81f, 0)), v3mul(vel, sp * 0.0105f));   // thrust needed: accel + gravity + drag
    float T = v3len(thr);
    if (thr.y < 3.0f) thr.y = 3.0f;                       // never hang upside down pushing over a crest (only flips invert)
    V3 up = v3norm(thr);
    V3 fw = v3sub(vel, v3mul(up, v3dot(vel, up)));
    if (v3len(fw) < 0.5f) fw = q_rot(sim.q, v3(0, 0, -1)), fw = v3sub(fw, v3mul(up, v3dot(fw, up)));
    fw = v3norm(fw);
    float wd = v_custom && sp > 3 ? clampf((1.15f - T / 9.81f) / 0.5f, 0, 1) : 0;
    if (wd > 0) {                                          // little thrust (dives, falling over the top): the pilot
        V3 c = v3mul(vel, 1.0f / sp), k = v3sub(v_upprev, v3mul(c, v3dot(v_upprev, c)));   // points the camera down the line
        if (v3len(k) < 1e-3f) k = v3sub(up, v3mul(c, v3dot(up, c)));
        if (v3len(k) > 1e-3f) {
            k = v3norm(k);
            float ti = cfg[C_TILT] * DEG;
            V3 ud = v3add(v3mul(c, sinf(ti)), v3mul(k, cosf(ti))), fd = v3sub(v3mul(c, cosf(ti)), v3mul(k, sinf(ti)));
            up = v3norm(v3add(v3mul(up, 1 - wd), v3mul(ud, wd)));
            fw = v3add(v3mul(fw, 1 - wd), v3mul(fd, wd));
            fw = v3norm(v3sub(fw, v3mul(up, v3dot(fw, up))));
        }
    }
    v_upprev = up;
    if (pv) *pv = p;
    if (vv) *vv = vel;
    if (tv) *tv = thr;
    V3 b = v3mul(fw, -1), r = v3cross(up, b);
    return q_from_basis(r, up, b);
}
// Flips: a real flip is one steady spin about the pitch (or roll) axis. It starts from the attitude the camera has and
// ends on the attitude the line wants after it, so the spin also does the turn-around at the top of a climb:
// the angle is the pitch (roll) change that takes, plus one full turn, at about 700 deg/s with short ramps.
#define V_FLIP_T 0.9f
static Quat v_fq0, v_fsw; static float v_fang; static V3 v_fax; static int v_factive = -1;
static Quat v_q; static V3 v_w;                            // camera attitude and its rate (world): a damped spring
static float v_ease(float s) {                             // 0..1 with 15 % ramps: steady spin in the middle
    const float r = 0.15f, vmax = 1.0f / (1.0f - r);
    if (s <= 0) return 0;
    if (s >= 1) return 1;
    if (s < r) return 0.5f * vmax * s * s / r;
    if (s > 1 - r) { float u = 1 - s; return 1 - 0.5f * vmax * u * u / r; }
    return 0.5f * vmax * r + vmax * (s - r);
}
static void v_pose(float t) {                              // sets the drone's position, velocity, attitude and motors
    V3 p, vel, thr;
    Quat qt = v_target(t, &p, &vel, &thr);
    float boost = 1;
    int fi = -1;
    for (int i = 0; i < v_nflip; i++)
        if (t >= v_flip[i] - V_FLIP_T * 0.5f && t <= v_flip[i] + V_FLIP_T * 0.5f) fi = i;
    if (v_first) { v_q = qt; v_w = v3(0, 0, 0); v_factive = -1; }
    else if (fi >= 0) {
        float s = (t - (v_flip[fi] - V_FLIP_T * 0.5f)) / V_FLIP_T;
        if (v_factive != fi) {                             // plan it: from here to where the line wants the camera after it
            v_factive = fi;
            V3 up0 = v_upprev;
            Quat q1 = v_target(v_flip[fi] + V_FLIP_T * 0.5f, 0, 0, 0);
            v_upprev = up0;
            v_fq0 = v_q;
            Quat R = q_mul(q_conj(v_q), q1);               // body frame: twist about the flip axis, then the rest
            v_fax = v_fkind[fi] == 'r' ? v3(0, 0, 1) : v3(1, 0, 0);
            float tw = 2.0f * atan2f(v3dot(v3(R.x, R.y, R.z), v_fax), R.w);
            if (tw > 3.14159f) tw -= 6.28319f;
            if (tw < -3.14159f) tw += 6.28319f;
            float dir = fabsf(tw) > 0.35f ? (tw > 0 ? 1.0f : -1.0f) : -1.0f;   // no turn to make: front flip, roll right
            v_fang = tw + dir * 6.28319f;
            v_fsw = q_mul(q_conj(q_axis(v_fax, tw)), R);
        }
        float e = v_ease(s);
        Quat q = q_mul(v_fq0, q_mul(q_axis(v_fax, v_fang * e), q_slerp1((Quat){1, 0, 0, 0}, v_fsw, e)));
        v_w = v3mul(q_logv(q_mul(q, q_conj(v_q))), 1.0f / v_dt);
        v_q = q;
        boost = s < 0.75f ? 0.25f : 1.7f;                  // props cut while it spins, then a punch to catch the dive
    } else {                                               // follow the line's attitude like a quad's rate loop would:
        v_factive = -1;                                    // a critically damped spring, no snapping
        const float wn = 13.0f;
        for (int k = 0; k < 8; k++) {
            float hh = v_dt / 8;
            V3 e = q_logv(q_mul(qt, q_conj(v_q)));
            v_w = v3add(v_w, v3mul(v3sub(v3mul(e, wn * wn), v3mul(v_w, 2 * wn)), hh));
            float wl = v3len(v_w);
            if (wl > 18.0f) v_w = v3mul(v_w, 18.0f / wl);
            v_q = q_norm(q_mul(q_expv(v3mul(v_w, hh)), v_q));
        }
    }
    Quat q = v_q;
    sim.pos = p; sim.vel = vel; sim.q = q;
    float tf = v3len(thr) * sim.P.mass * boost / (4 * sim.P.thrust_max);
    float n = sqrtf(clampf(tf, 0.03f, 1.0f));
    for (int m = 0; m < 4; m++) sim.n[m] = n * (1.0f + 0.02f * m - 0.03f);
    float c = powf(n * n, 1.0f / sim.P.thr_exp);
    sim.rc.thr = clampf((c - sim.P.idle) / (1 - sim.P.idle), 0, 1);
    sim.amps = sim.P.i_max * n * n * n + 1;
    sim.volt = sim.P.cells * 4.12f - sim.amps * sim.P.r_int;
    sim.mah += sim.amps * v_dt / 3.6f;
    float fl = fmaxf(world_floor(&W, p.x, p.y, p.z), world_ground(&W, p.x, p.z, 0));
    sim.agl = p.y - (fl <= p.y ? fl : world_ground(&W, p.x, p.z, 0));
    if (!v_first) {                                        // sticks on the HUD follow the turn rates (body axes)
        V3 w = q_irot(q, v_w);
        stick_disp[0] = clampf(-w.y / 4.0f, -1, 1); stick_disp[1] = sim.rc.thr * 2 - 1;
        stick_disp[2] = clampf(-w.z / 6.0f, -1, 1); stick_disp[3] = clampf(-w.x / 6.0f, -1, 1);
    }
    v_qprev = q; v_first = 0;
}
static void video_update(float dt) {
    game_t += dt;
    if (msg_t > 0) msg_t -= dt;
    V3 p0 = sim.pos;
    v_t += dt;
    v_pose(v_t);
    if (phase == PH_FLY && gate_i < gate_total && gate_passed(seq_gate(gate_i), p0, sim.pos)) gate_event();
    if (phase == PH_FLY) race_t += dt;
    fly_t += dt;
    sig_noise = 0;
    for (int m = 0; m < 4; m++) au_in.n[m] = sim.n[m];
    au_in.hiss = 0;
    au_in.speed = v3len(sim.vel);
}
static void video_run(const char *script, const char *out) {
    FILE *sf = fopen(script, "r");
    if (!sf) { fprintf(stderr, "video: no %s\n", script); return; }
    char cmd[600], line[256];
    snprintf(cmd, sizeof cmd, "ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgba -s %dx%d -r 30 -i - -vf vflip,crop=trunc(iw/2)*2:trunc(ih/2)*2 "
             "-c:v libx264 -preset veryfast -crf 14 -pix_fmt yuv420p %s.mp4", RW, RH, out);
    FILE *vf = popen(cmd, "w");
    snprintf(line, sizeof line, "%s.raw", out);
    FILE *af = fopen(line, "wb");
    if (!vf || !af) { fprintf(stderr, "video: cannot start ffmpeg / open %s\n", line); return; }
    unsigned char *px = malloc(RW * RH * 4);
    Uint8 abuf[1470 * 4];
    int total = 0;
    while (fgets(line, sizeof line, sf)) {
        int lv, g0, cm, tilt; float secs, spd;
        char *p = line;
        while (*p == ' ') p++;
        if (*p == '#' || *p == '\n' || !*p) continue;
        if (*p == 'P') {                                   // a free line
            int mp, n0 = 0; float sec; int tl;
            char *colon = strchr(p, ':');
            if (!colon || sscanf(p + 1, "%d %f %d%n", &mp, &sec, &tl, &n0) < 3) continue;
            load_map(mp); start_flight(-1);
            cfg[C_TILT] = tl; cam_mode = 0; hide_gates = 1; v_custom = 1; v_ramp = 0; v_s0 = 0;
            vctln = 0;
            for (char *q = colon + 1; *q && vctln < 120; ) {
                char *e; float x = strtof(q, &e); if (e == q) break; q = e;
                float y = strtof(q, &e); q = e; int rel = *q == 'g'; if (rel) q++;
                float z = strtof(q, &e); q = e; float v = strtof(q, &e); q = e;
                if (rel) y += gy(&W, x, z);
                vcsp[vctln] = v; vctl[vctln++] = v3(x, y, z);
                while (*q == ' ' || *q == ';' || *q == '\n') q++;
            }
            vpath_sample();
            v_nflip = 0;
            for (char *q = p + 1 + n0; q < colon && v_nflip < 8; q++)
                if ((*q == 'r' || *q == 'p') && q[1] == '@') { int k = atoi(q + 2); if (k < vctln) { v_fkind[v_nflip] = *q; v_flip[v_nflip++] = vtim[k * 32 < vsn ? k * 32 : vsn - 1]; } }
            sim_reset(&sim, vctl[0], 0);
            phase = PH_FLY; sim.armed = 1; thr_latch = 1; msg_t = 0; fly_t = 0; gate_total = 0;
            v_t = 0; v_first = 1; v_upprev = v3(0, 1, 0); v_pose(0); v_first = 1; v_pose(0);
            int nf = (int)(sec * 30 + 0.5f);
            for (int f = 0; f < nf; f++) {
                frame(v_dt); glFinish();
                glReadPixels(0, 0, RW, RH, GL_RGBA, GL_UNSIGNED_BYTE, px);
                fwrite(px, 1, RW * RH * 4, vf);
                audio_cb(0, abuf, sizeof abuf); fwrite(abuf, 1, sizeof abuf, af);
                present(); total++;
            }
            fprintf(stderr, "free line on map %d: %.1f s, %d waypoints, %.0f m, %.1f s of path\n", mp, sec, vctln, vlen[vsn - 1], vtim[vsn - 1]);
            continue;
        }
        v_custom = 0;
        int nr = 0;
        if (sscanf(p, "%d %d %f %f %d %d%n", &lv, &g0, &secs, &spd, &cm, &tilt, &nr) < 6) continue;
        start_level(lv - 1);
        cfg[C_TILT] = tilt; cam_mode = cm;
        v_nflip = 0;
        vpath_build();
        v_speed = spd; v_ramp = g0 < 0; v_s0 = 0;
        if (g0 > 0 && 1 + 2 * g0 < vctln) v_s0 = fmaxf(0, vlen[(1 + 2 * g0) * 32] - spd * 1.2f);
        for (char *q = p + nr; *q && v_nflip < 8; q++) {
            if (*q != 'r' && *q != 'p') continue;
            if (q[1] >= '0' && q[1] <= '9') { v_fkind[v_nflip] = *q; v_flip[v_nflip++] = (float)atof(q + 1); }
            else if (q[1] == '@') {                        // centred on the gate: find when the curve passes its centre
                int k = atoi(q + 2), si = (1 + 2 * k) * 32 + 16;
                if (si >= vsn) continue;
                float s = vlen[si], t;
                if (!v_ramp) t = (s - v_s0) / spd;
                else t = s < spd * 0.65f ? sqrtf(2 * 1.3f * s / spd) : s / spd + 0.65f;
                v_fkind[v_nflip] = *q; v_flip[v_nflip++] = t;
            }
        }
        gate_i = 0; race_t = v_s0 / spd;
        for (float s = 0; s < v_s0; s += 0.5f)              // gates already behind the shot's start
            if (gate_i < gate_total && gate_passed(seq_gate(gate_i), v_at(s), v_at(s + 0.5f))) { last_gate = gate_i; gate_i++; }
        hide_gates = strstr(p + nr, "free") != 0;
        if (hide_gates) { cur_track = -1; gate_total = 0; fly_t = race_t; }
        phase = PH_FLY; sim.armed = 1; thr_latch = 1; msg_t = 0;
        v_t = 0; v_first = 1; v_pose(0); v_first = 1; v_pose(0);
        chase_pos = v3add(sim.pos, v3add(v3mul(q_rot(sim.q, v3(0, 0, 1)), 3), v3(0, 1.2f, 0)));
        int nf = (int)(secs * 30 + 0.5f);
        for (int f = 0; f < nf; f++) {
            frame(v_dt);
            glFinish();
            glReadPixels(0, 0, RW, RH, GL_RGBA, GL_UNSIGNED_BYTE, px);
            fwrite(px, 1, RW * RH * 4, vf);
            audio_cb(0, abuf, sizeof abuf);
            fwrite(abuf, 1, sizeof abuf, af);
            present();
            total++;
        }
        fprintf(stderr, "shot level %d from gate %d: %.1f s\n", lv, g0, secs);
    }
    fclose(sf); fclose(af); pclose(vf); free(px);
    fprintf(stderr, "video: %d frames -> %s.mp4 + %s.raw\n", total, out, out);
}
