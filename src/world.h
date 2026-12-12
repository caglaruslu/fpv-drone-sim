// world.h - the map engine: height-field terrain, chunked static geometry (indexed, baked light), ground decals
// clipped onto the terrain, collision boxes, race gates, and the prop library the map files build with.
// x = east, z = south (north is -z), y = up. Units: metres. A map is a MapDef in its own file (map_*.c).
#ifndef WORLD_H
#define WORLD_H
#include "sim.h"
#include "textures.h"

typedef struct { float x, y, z; unsigned char r, g, b, a; float u, v; unsigned char t, pad[3]; } Vtx;   // 28 bytes; t = texture layer
typedef struct { Vtx *v; int n, cap; unsigned *idx; int ni, icap; } Mesh;      // indexed triangles

#define HF_N 256                    // terrain cells per side
#define CHUNK_CELLS 16              // terrain cells per chunk side
#define CHUNKS (HF_N / CHUNK_CELLS) // chunks per side
#define SUPER 4                     // chunks per super-chunk side (far terrain is drawn per super-chunk)
#define LOD1_STRIDE 4               // far terrain: every 4th height
// What a chunk holds. MAIN: structures, drawn at any distance. DETAIL: small props, only near the camera.
// CUTOUT: alpha-tested textures (fences, grass), near only. DECAL / SHADOW: ground paint and ground shadows;
// FAR = visible at any distance (two versions, one per terrain LOD, so it always lies exactly in the terrain's
// triangles), NEAR = small, only near the camera.
enum { S_MAIN, S_DETAIL, S_CUTOUT, S_DECAL_FAR, S_DECAL_FAR1, S_DECAL_NEAR, S_SHADOW_FAR, S_SHADOW_FAR1, S_SHADOW_NEAR,
       S_TERRAIN, S_TERRAIN1, S_WATER, SLOTS };

typedef struct { int first, count; } Range;          // index range in World.all
typedef struct {
    float min[3], max[3];           // bounding box of everything in the chunk
    float err1;                     // m: how far the far-terrain version departs from the full one (0 = flat chunk)
    Range r[SLOTS];
} Chunk;

// Far away a whole super-chunk (SUPER x SUPER chunks) is drawn with one call per layer: these ranges cover the
// far terrain, the far ground paint, the far shadows and the structures of all its chunks.
typedef struct { Range terrain, decal, shadow, main; } Super;

typedef struct {
    float fog[3], fog_density;      // fog colour = horizon colour; density per metre (exp fog)
    float sky_mid[3], sky_zenith[3];
    float sun[3];                   // unit vector towards the sun (or moon)
    float sun_rgb[3];               // colour of the sun disc
    float ambient, diffuse;         // baked light = ambient + diffuse * max(0, n.sun)
    float shadow;                   // 0..1 darkness of ground shadows
    int clouds, stars, night;       // night: unlit world, the drone's headlight lights it
    float detail_range;             // m: DETAIL / CUTOUT layers and small decals are drawn within this distance
    float headlight[4];             // night: ambient light, headlight power, its fall-off with distance, cone narrowness (0 = default 0.10, 2.4, 0.0012, 1.5)
    unsigned mountain[2];           // colours of the two distant mountain rings (0 = none)
} Env;

// FRAME: gate on two posts standing on the ground. WINDOW: a bare opening in a structure (not drawn). DIVE: a bare
// horizontal hole in a structure (not drawn), flown downwards. HOOP: a floating frame with no posts. PAD: a drawn
// horizontal frame to dive down through (w across, h along the yaw direction), on four thin legs (floating when
// over 14 m up).
enum { GATE_FRAME, GATE_WINDOW, GATE_DIVE, GATE_HOOP, GATE_PAD };
// cy: centre height above the ground at (x, z) - or, if ref is set, above the ground at (rx, rz): use that for
// gates in a structure, with (rx, rz) = the point the structure was placed at with world_at().
// yaw in degrees (0 = fly north / -z).
typedef struct { float x, z, yaw, cy, w, h; int type, ref; float rx, rz; } Gate;
static inline int gate_down(const Gate *g) { return g->type == GATE_DIVE || g->type == GATE_PAD; }   // flown downwards
typedef struct {
    const char *name, *desc;
    int laps, loop;                                  // loop: the race ends on gate 1 after the last lap
    float sx, sz, syaw;                              // start position and heading
    int n;
    Gate g[24];
    float sy;                                        // start height above the ground at (sx, sz): 0 = on the ground; e.g. 40 =
                                                     // on the roof found just below 40 m (rooftops, towers, bridge decks)
} Track;
// y: rough height above the ground at (x, z) (or at (rx, rz) if ref); the drone is set on the surface just below
typedef struct { const char *name; float x, y, z, yaw; int ref; float rx, rz; } Spawn;
// A levelled building plot: the terrain inside the rectangle takes the height the map's height() gives at its
// centre, and blends back to the natural ground over `margin` metres around it.
typedef struct { float x, z, hx, hz, yaw, margin; } Pad;

typedef struct World World;
typedef struct {
    const char *name;
    Env env;
    float cell;                                      // terrain cell size in metres (map is HF_N * cell square)
    float (*height)(float x, float z);               // terrain height; NULL = flat
    void (*ground_rgb)(float x, float z, float h, float ny, float *rgb);   // terrain colour 0..1 before light; NULL = default grass
    void (*build)(World *w);                         // place everything
    const Track *tracks; int ntracks;
    const Spawn *spawns; int nspawns;
    const Track *levels; int nlevels;                // this map's part of the 30-level campaign, in order (laps 1, loop 0)
    const Pad *pads; int npads;
    int water_alpha;                                 // > 0: the map has water wherever the ground is below water_y
    float water_y;
    unsigned water_rgb;
} MapDef;

struct World {
    const MapDef *map;
    Env env;
    float cell, half, edge_h;       // cell size, half map size, constant height outside the map
    float *hf;                      // (HF_N + 1)^2 heights
    Mesh all;                       // every static vertex and index of the map (one GL buffer pair)
    Chunk chunk[CHUNKS * CHUNKS];
    Super super[(CHUNKS / SUPER) * (CHUNKS / SUPER)];
    Range ring;                     // flat ground outside the map
    Mesh sky;                       // sky dome (drawn around the camera at the far plane)
    Mesh gates;                     // gates of the active track(s), TEX_CHECK
    Box *box; float *boxr;          // collision boxes and their bounding radius
    int nbox, nstatic, boxcap;      // boxes [nstatic, nbox) are the gates of the active track(s)
    const Track *track;             // active track or NULL (free flight: the race tracks' gates are placed)
    Gate gate[24];                  // the active track's gates with cy made absolute
    // build state
    Mesh *bucket;                   // [chunk][SLOTS] while building
    struct { float x, y, z, cs, sn, yaw; } org;      // group origin for the add_* calls
    float ring_rgb[3];              // ground colour outside the map (the terrain blends to it at the rim)
    int tris;                       // static triangles (statistics)
};

extern const MapDef *const MAPS[];
extern const int MAP_COUNT;

// ---- engine
void world_build(World *w, const MapDef *map);       // frees the previous map
void world_set_track(World *w, const Track *t);      // NULL = free flight
float terrain_h(const World *w, float x, float z, V3 *n);     // exactly the rendered triangles
float world_ground(void *world, float x, float z, V3 *n);     // terrain or water surface: the Sim.ground callback
int world_wet(const World *w, float x, float z);              // is there water at (x, z)?
void gate_axes(const Gate *g, V3 *c, V3 *right, V3 *fwd);     // g->cy must be absolute (use World.gate[])
int gate_passed(const Gate *g, V3 p0, V3 p1);        // did the move p0 -> p1 go through the gate the right way?
void mesh_reset(Mesh *m);
void mesh_free(Mesh *m);
void mesh_tri(Mesh *m, V3 a, V3 b, V3 c, unsigned rgb, int alpha);
void mesh_box(Mesh *m, float cx, float cy, float cz, float hx, float hy, float hz, float yawdeg,
              unsigned rgb, int tex, float us, float vs, const Env *env, float ao, int bottom);

// ---- prop library for map files. Positions are relative to the group origin set with world_at().
#define F_COL 1          // collides
#define F_SHADOW 2       // casts a ground shadow
#define F_DETAIL 8       // small prop (under about 8 m tall): DETAIL layer
#define F_NOAO 16        // no darkening towards the base
#define F_GLOW 32        // lights itself: at night it is not darkened (windows, lamps, neon, lanterns)
#define F_EVEN 64        // two-sided quad: both sides get the sunlit side's light (water curtains, see-through things)
#define SOLID (F_COL | F_SHADOW)
void world_at(World *w, float x, float z, float yawdeg);             // origin on the ground at (x, z), group rotated by yaw
void world_at_y(World *w, float x, float y, float z, float yawdeg);  // origin at an absolute height
void world_at_reset(World *w);                                       // origin (0, 0, 0): absolute coordinates
float gy(const World *w, float x, float z);                          // ground height (world x, z); ignores water
float world_floor(const World *w, float x, float y, float z);        // highest surface (ground or box top) at (x, z) not above y
// us / vs: metres per texture repeat across / up. 0 = the texture's natural size (TEX_METRES).
// A box standing on the ground is extended downwards so it never floats over a slope.
void add_box(World *w, float x, float y, float z, float hx, float hy, float hz, float yawdeg,
             unsigned rgb, int tex, float us, float vs, int flags);
void add_col(World *w, float x, float y, float z, float hx, float hy, float hz, float yawdeg);   // collision only
// collision only, pitched: the box's top face tilts by pitchdeg about its own x axis (+ = the +z side goes up)
void add_colp(World *w, float x, float y, float z, float hx, float hy, float hz, float yawdeg, float pitchdeg);
// gabled roof: ridge along local x, base centre (x, y, z), half length hx, half width hz, ridge height h
void add_roof(World *w, float x, float y, float z, float hx, float hz, float h, float yawdeg, unsigned rgb, int tex, int flags);
// vertical n-sided frustum from y0 (radius r0) to y1 (radius r1); r1 = 0 makes a cone. Collides as a box if F_COL.
void add_cyl(World *w, float x, float y0, float z, float r0, float y1, float r1, int sides, unsigned rgb, int tex, int flags);
// free quad a-b-c-d (counter-clockwise seen from the front), drawn two-sided if `twoside`; uv 0..ur across, 0..vr up
void add_quad(World *w, V3 a, V3 b, V3 c, V3 d, unsigned rgb, int tex, float ur, float vr, int twoside, int flags);
// upright card from (x0, z0) to (x1, z1), bottom at y, height h, two-sided: fences, railings, grass (cut-out textures)
void add_card(World *w, float x0, float z0, float x1, float z1, float y, float h, unsigned rgb, int tex, int flags);
void add_rock(World *w, float x, float z, float r, float squash, unsigned rgb, int flags);   // irregular boulder sitting in the ground
void add_pine(World *w, float x, float z, float h);
void add_tree(World *w, float x, float z, float h, unsigned leaf);   // broadleaf: trunk + blobby crown
void add_bush(World *w, float x, float z, float r, unsigned rgb);
// fence along a polyline of world (x, z) points following the ground; collides
void add_fence(World *w, const float (*pts)[2], int n, float h, unsigned rgb, int tex);
// ---- decals: flat things painted on the ground (clipped to the terrain). World x, z; `far` = visible at any distance.
void decal_rect(World *w, float cx, float cz, float hx, float hz, float yawdeg, unsigned rgb, int alpha, int far);
void decal_poly(World *w, const float (*p)[2], int n, unsigned rgb, int alpha, int far);   // convex, any winding
void decal_road(World *w, const float (*pts)[2], int n, float width, unsigned rgb, int far);
void decal_disc(World *w, float x, float z, float rx, float rz, unsigned rgb, int alpha, int far);
void shadow_box(World *w, float x, float z, float hx, float hz, float yawdeg, float y0, float y1);   // y above the ground
unsigned shade(unsigned rgb, float s);
void wseed(unsigned seed);                           // restart the map builder's random numbers (a map section can pin its own)
float wrnd(void);                                    // the map builder's own random numbers 0..1 (reset per build)
float wrr(float a, float b);
float vnoise(float x, float y);                      // smooth value noise 0..1
float fbm(float x, float y, int oct);                // 0..1
#endif
