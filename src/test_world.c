// test_world.c - headless checks of every map: spawn points rest, gates are clear and detect a pass.
// Build: gcc -O2 test_world.c world.c sim.c textures.c maps.c map_*.c -lm -o test_world   (not part of the game build)
#include "world.h"
#include <stdio.h>

static World W;
static int fails;

static int inside_any(V3 p, float r, int *which) {
    for (int i = 0; i < W.nbox; i++)
        if (box_dist(&W.box[i], p) < r) { if (which) *which = i; return 1; }
    return 0;
}
static void settle(const char *name, float x, float yabs, float z) {
    Sim s;
    sim_init(&s, &QUAD_PRESETS[0]);
    s.ground = world_ground; s.ground_ud = &W;
    float y = fmaxf(world_floor(&W, x, yabs + 0.6f, z), world_ground(&W, x, z, 0));   // as the game does: onto the surface just below
    sim_reset(&s, v3(x, y + s.P.radius + 0.005f, z), 0);
    Sticks in = {0, 0, 0, 0};
    static Box nb[512];                              // only the boxes around the spot (keeps the test fast on dense maps)
    int nn = 0;
    for (int i = 0; i < W.nbox && nn < 512; i++)
        if (box_dist(&W.box[i], s.pos) < 4.0f) nb[nn++] = W.box[i];
    for (int i = 0; i < 3000; i++) sim_step(&s, &in, 0.001f, nb, nn);
    float d = sqrtf((s.pos.x - x) * (s.pos.x - x) + (s.pos.z - z) * (s.pos.z - z)), dy = s.pos.y - (y + s.P.radius);
    int wet = world_wet(&W, x, z) && y < world_ground(&W, x, z, 0) + 0.01f;      // on the water itself (not on a bridge over it)
    int ok = d < 0.05f && fabsf(dy) < 0.03f && !wet;
    if (!ok) fails++;
    printf("  rest at %-22s y %6.2f  moved %.2f m sideways, %+.2f m vertically%s  %s\n", name, y, d, dy, wet ? "  IN WATER" : "", ok ? "ok" : "FAIL");
}

int main(void) {
  for (int mi = 0; mi < MAP_COUNT; mi++) {
    world_build(&W, MAPS[mi]);
    const MapDef *M = W.map;
    int pitched = 0;
    for (int i = 0; i < W.nstatic; i++) pitched += W.box[i].ps != 0;
    printf("==== map %s: %d boxes (%d pitched), %d triangles, %d vertices\n", M->name, W.nstatic, pitched, W.tris, W.all.n);
    {   // The game hands the physics at most 256 nearby boxes. Find the most crowded spot: around every box,
        // count the boxes a fast drone (25 m/s) there would have to consider.
        int worst = 0, wi = 0;
        const float reach = 3.5f;
        for (int i = 0; i < W.nstatic; i++) {
            const Box *B = &W.box[i];
            for (int k = 0; k < 9; k++) {
                V3 l = k == 8 ? v3(0, 0, 0) : v3((k & 1 ? 1 : -1) * (B->hx + 1), (k & 2 ? 1 : -1) * (B->hy + 1), (k & 4 ? 1 : -1) * (B->hz + 1));
                V3 p = v3add(v3(B->cx, B->cy, B->cz), box_world(B, l));
                int n = 0;
                for (int j = 0; j < W.nstatic; j++) {
                    float dx = W.box[j].cx - p.x, dy = W.box[j].cy - p.y, dz = W.box[j].cz - p.z, r = W.boxr[j] + reach;
                    if (dx * dx + dy * dy + dz * dz < r * r && box_dist(&W.box[j], p) < reach) n++;
                }
                if (n > worst) { worst = n; wi = i; }
            }
        }
        int ok = worst <= 180;
        if (!ok) fails++;
        printf("most crowded spot: %d collision boxes within reach (limit 180 of 256), near (%.0f, %.0f, %.0f)  %s\n", worst, W.box[wi].cx, W.box[wi].cy, W.box[wi].cz, ok ? "ok" : "FAIL");
    }
    printf("== spawn points ==\n");
    for (int i = 0; i < M->nspawns; i++) {
        const Spawn *sp = &M->spawns[i];
        settle(sp->name, sp->x, (sp->ref ? gy(&W, sp->rx, sp->rz) : gy(&W, sp->x, sp->z)) + sp->y, sp->z);
    }
    for (int t = 0; t < M->ntracks + M->nlevels; t++) {
        const Track *T = t < M->ntracks ? &M->tracks[t] : &M->levels[t - M->ntracks];
        world_set_track(&W, T);
        printf("== track %s ==\n", T->name);
        settle("start", T->sx, gy(&W, T->sx, T->sz) + T->sy, T->sz);
        int n = T->n + (T->loop ? 1 : 0);
        V3 prev = v3(T->sx, fmaxf(world_floor(&W, T->sx, gy(&W, T->sx, T->sz) + T->sy + 0.6f, T->sz), gy(&W, T->sx, T->sz)) + 1.0f, T->sz);
        for (int i = 0; i < n; i++) {
            const Gate *g = &W.gate[i % T->n];           // heights made absolute by world_set_track
            V3 c, r, f;
            gate_axes(g, &c, &r, &f);
            // the opening itself must be free (9 points across it), and so must 3 m before and after;
            // and the ground must not rise into it
            int bad = 0, which = -1, buried = 0;
            for (int a = -1; a <= 1; a++)
                for (int b = -1; b <= 1; b++) {
                    V3 up = gate_down(g) ? f : v3(0, 1, 0), thru = gate_down(g) ? v3(0, -1, 0) : f;
                    V3 p = v3add(c, v3add(v3mul(r, a * (g->w * 0.5f - 0.35f)), v3mul(up, b * (g->h * 0.5f - 0.35f))));
                    for (float d = -3; d <= 3.01f; d += 0.5f) {
                        V3 q = v3add(p, v3mul(thru, d));
                        if (inside_any(q, 0.12f, &which)) bad++;
                        if (!gate_down(g) && q.y < world_ground(&W, q.x, q.z, 0) + 0.15f) buried++;
                    }
                }
            // straight line from the previous gate (rough: only reports, curved lines are flown in practice)
            int blocked = 0;
            V3 a0 = prev, a1 = gate_down(g) ? v3add(c, v3(0, 4, 0)) : v3sub(c, v3mul(f, 3));
            float len = v3len(v3sub(a1, a0));
            for (float d = 0; d < len; d += 0.5f)
                if (inside_any(v3add(a0, v3mul(v3sub(a1, a0), d / len)), 0.3f, 0)) blocked++;
            // passing straight through must register
            V3 thru = gate_down(g) ? v3(0, -1, 0) : f;
            int pass = gate_passed(g, v3sub(c, v3mul(thru, 0.5f)), v3add(c, v3mul(thru, 0.5f)));
            int rev = gate_passed(g, v3add(c, v3mul(thru, 0.5f)), v3sub(c, v3mul(thru, 0.5f)));
            if (bad || buried || !pass || rev) fails++;
            printf("  gate %2d (%7.1f,%5.1f,%7.1f) opening %s  approach line %s (%d pts, %.0f m)  detect %s\n", i + 1, c.x, c.y, c.z,
                   bad ? "BLOCKED" : buried ? "IN THE GROUND" : "clear", blocked ? "crosses objects" : "clear", blocked, len, pass && !rev ? "ok" : "FAIL");
            if (bad) printf("      blocked by box %d at (%.1f,%.1f,%.1f) half (%.2f,%.2f,%.2f)\n", which, W.box[which].cx, W.box[which].cy, W.box[which].cz, W.box[which].hx, W.box[which].hy, W.box[which].hz);
            prev = gate_down(g) ? v3(c.x, gy(&W, c.x, c.z) + 1.5f, c.z) : v3add(c, v3mul(f, 3));
        }
    }
  }
    printf("%s (%d)\n", fails ? "MAP CHECKS FAILED" : "MAP CHECKS PASSED", fails);
    return fails != 0;
}
