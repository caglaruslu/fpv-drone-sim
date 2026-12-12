// main.c - FPV drone simulator for the R36S: SDL2 + OpenGL ES 3 renderer, HUD, motor sound, input, menus, race logic.
// Physics lives in sim.c, the map in world.c.
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <signal.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <linux/input.h>
#include "sim.h"
#include "world.h"
#include "gl_load.h"

// Any screen size. The HUD and menus are laid out on a canvas 480 units tall (640 wide on screens narrower than
// 4:3) and as wide as the screen's shape, then scaled to the screen; menus sit in a centred 640 x 480 box.
static int SW = 640, SH = 480;           // the HUD canvas
static int RW = 640, RH = 480;           // the screen in pixels
static float HS = 1;                     // screen pixels per HUD unit
#define DEG 0.01745329252f
#define PHYS_DT 0.001f

// ============================================================================ settings
enum { C_QUAD, C_MODE, C_YAW_TURN, C_RP_CENTER, C_RP_MAX, C_RP_EXPO, C_Y_CENTER, C_Y_MAX, C_Y_EXPO, C_TILT, C_FOV,
       C_THR_MODE, C_STICK_MODE, C_INV_PITCH, C_DEADZONE, C_SQUARE, C_BATT, C_CRASH, C_WASH, C_OSD, C_STICKS,
       C_RES, C_VOLUME, C_COUNT };
typedef struct { const char *key, *label; int min, max, step, def; const char *unit; const char *const *opts; } CfgDef;
static const char *const O_MODE[] = {"Acro (rate)", "Angle (self-level)"};
static const char *const O_YAW[] = {"Level (around vertical)", "Body (real acro)"};
static const char *const O_THR[] = {"Centre = hover", "Full range", "Up only"};
static const char *const O_STICK[] = {"Mode 1", "Mode 2", "Mode 3", "Mode 4"};
static const char *const O_ONOFF[] = {"Off", "On"};
static const char *const O_BATT[] = {"Realistic", "Endless"};
static const char *const O_OSD[] = {"Off", "Minimal", "Full"};
static const char *const O_RES[] = {"Auto", "Full", "75%", "50%"};
static const CfgDef CD[C_COUNT] = {
    {"quad", "Drone", 0, 3, 1, 0, 0, 0},
    {"mode", "Flight mode", 0, 1, 1, 0, 0, O_MODE},
    {"yaw_turn", "Yaw turns", 0, 1, 1, 0, 0, O_YAW},
    {"rp_center", "Roll/Pitch centre rate", 30, 400, 10, 70, " deg/s", 0},
    {"rp_max", "Roll/Pitch max rate", 200, 1400, 20, 560, " deg/s", 0},
    {"rp_expo", "Roll/Pitch expo", 0, 100, 5, 50, " %", 0},
    {"y_center", "Yaw centre rate", 30, 400, 10, 90, " deg/s", 0},
    {"y_max", "Yaw max rate", 100, 1200, 20, 450, " deg/s", 0},
    {"y_expo", "Yaw expo", 0, 100, 5, 40, " %", 0},
    {"tilt", "Camera tilt", 0, 60, 5, 20, " deg", 0},
    {"fov", "Field of view", 70, 140, 5, 120, " deg", 0},
    {"thr_mode", "Throttle stick", 0, 2, 1, 0, 0, O_THR},
    {"stick_mode", "Stick layout", 0, 3, 1, 1, 0, O_STICK},
    {"inv_pitch", "Invert pitch", 0, 1, 1, 0, 0, O_ONOFF},
    {"deadzone", "Stick deadzone", 0, 25, 1, 8, " %", 0},
    {"square", "Full stick corners", 0, 1, 1, 1, 0, O_ONOFF},
    {"batt", "Battery", 0, 1, 1, 1, 0, O_BATT},
    {"crash", "Crashes", 0, 1, 1, 1, 0, O_ONOFF},
    {"wash", "Prop wash", 0, 200, 25, 100, " %", 0},
    {"osd", "On-screen display", 0, 2, 1, 2, 0, O_OSD},
    {"sticks", "Show sticks", 0, 1, 1, 1, 0, O_ONOFF},
    {"res", "Render resolution", 0, 3, 1, 0, 0, O_RES},
    {"volume", "Volume", 0, 10, 1, 7, 0, 0},
};
static int cfg[C_COUNT];
#define LEVEL_MAX 40
static float lvbest[LEVEL_MAX];          // best time per campaign level
static float rbest[8][8];               // best time per map and race track
static int unlocked = 1;                // levels open to play
static float ext[4][2];                 // learned stick travel per axis (negative / positive side)
static int cfg_dirty;
static int video_mode, shot_mode, hide_gates;  // hide_gates: the recorder's freestyle shots               // --video: recording a gameplay clip (video.h); --shot: one screenshot
static const char *video_script, *video_out;
static char cfg_path[512];

static void cfg_defaults(void) { for (int i = 0; i < C_COUNT; i++) cfg[i] = CD[i].def; }
static void cfg_load(void) {
    cfg_defaults();
    for (int a = 0; a < 4; a++) ext[a][0] = ext[a][1] = 0.85f;
    const char *home = getenv("HOME"), *xdg = getenv("XDG_DATA_HOME");
    char dir[400];
    if (xdg && *xdg) snprintf(dir, sizeof dir, "%s/fpv", xdg);
    else snprintf(dir, sizeof dir, "%s/.local/share/fpv", home ? home : "/tmp");
    for (char *p = dir + 1; *p; p++) if (*p == '/') { *p = 0; mkdir(dir, 0755); *p = '/'; }   // mkdir -p
    mkdir(dir, 0755);
    snprintf(cfg_path, sizeof cfg_path, "%s/config.txt", dir);
    FILE *f = fopen(cfg_path, "r");
    if (!f) return;
    char k[64]; float v;
    while (fscanf(f, " %63[^=]=%f", k, &v) == 2) {
        for (int i = 0; i < C_COUNT; i++)
            if (!strcmp(k, CD[i].key)) cfg[i] = (int)clampf(v, (float)CD[i].min, (float)CD[i].max);
        int a, b;
        if (!strncmp(k, "best", 4) && k[4] >= '0' && k[4] < '8') rbest[0][k[4] - '0'] = v;    // older saves: map 0
        if (sscanf(k, "rb%d_%d", &a, &b) == 2 && a >= 0 && a < 8 && b >= 0 && b < 8) rbest[a][b] = v;
        if (sscanf(k, "lv%d", &a) == 1 && a >= 0 && a < LEVEL_MAX) lvbest[a] = v;
        if (!strcmp(k, "unlocked")) unlocked = (int)v;
        if (!strncmp(k, "ext", 3) && k[3] >= '0' && k[3] < '4' && (k[4] == 'n' || k[4] == 'p')) ext[k[3] - '0'][k[4] == 'p'] = clampf(v, 0.5f, 1.0f);
    }
    fclose(f);
}
static void cfg_save(void) {
    if (video_mode || shot_mode) return;        // test runs never touch the player's settings and times
    FILE *f = fopen(cfg_path, "w");
    if (!f) return;
    for (int i = 0; i < C_COUNT; i++) fprintf(f, "%s=%d\n", CD[i].key, cfg[i]);
    for (int a = 0; a < 8; a++) for (int b = 0; b < 8; b++) if (rbest[a][b] > 0) fprintf(f, "rb%d_%d=%.3f\n", a, b, rbest[a][b]);
    for (int a = 0; a < LEVEL_MAX; a++) if (lvbest[a] > 0) fprintf(f, "lv%d=%.3f\n", a, lvbest[a]);
    fprintf(f, "unlocked=%d\n", unlocked);
    for (int a = 0; a < 4; a++) fprintf(f, "ext%dn=%.3f\next%dp=%.3f\n", a, ext[a][0], a, ext[a][1]);
    fclose(f);
    cfg_dirty = 0;
}
static const char *cfg_text(int i) {
    static char b[48];
    if (i == C_QUAD) return QUAD_PRESETS[cfg[i]].name;
    if (CD[i].opts) return CD[i].opts[cfg[i]];
    snprintf(b, sizeof b, "%d%s", cfg[i], CD[i].unit ? CD[i].unit : "");
    return b;
}

// ============================================================================ matrices
static void m4_mul(float *o, const float *a, const float *b) {
    float r[16];
    for (int c = 0; c < 4; c++)
        for (int k = 0; k < 4; k++)
            r[c * 4 + k] = a[k] * b[c * 4] + a[4 + k] * b[c * 4 + 1] + a[8 + k] * b[c * 4 + 2] + a[12 + k] * b[c * 4 + 3];
    memcpy(o, r, sizeof r);
}
static void m4_persp(float *m, float fovy, float asp, float n, float f) {
    float t = 1.0f / tanf(fovy * 0.5f);
    memset(m, 0, 64);
    m[0] = t / asp; m[5] = t; m[10] = (f + n) / (n - f); m[11] = -1; m[14] = 2 * f * n / (n - f);
}
typedef struct { V3 pos, r, u, b; float fovh; } Camera;      // right, up, back
static void m4_view(float *m, const Camera *c, int rot_only) {
    V3 p = rot_only ? v3(0, 0, 0) : c->pos;
    m[0] = c->r.x; m[4] = c->r.y; m[8] = c->r.z; m[12] = -v3dot(c->r, p);
    m[1] = c->u.x; m[5] = c->u.y; m[9] = c->u.z; m[13] = -v3dot(c->u, p);
    m[2] = c->b.x; m[6] = c->b.y; m[10] = c->b.z; m[14] = -v3dot(c->b, p);
    m[3] = m[7] = m[11] = 0; m[15] = 1;
}
static void m4_model(float *m, V3 pos, Quat q) {
    V3 r = q_rot(q, v3(1, 0, 0)), u = q_rot(q, v3(0, 1, 0)), b = q_rot(q, v3(0, 0, 1));
    m[0] = r.x; m[1] = r.y; m[2] = r.z; m[3] = 0;
    m[4] = u.x; m[5] = u.y; m[6] = u.z; m[7] = 0;
    m[8] = b.x; m[9] = b.y; m[10] = b.z; m[11] = 0;
    m[12] = pos.x; m[13] = pos.y; m[14] = pos.z; m[15] = 1;
}
static void cam_look(Camera *c, V3 eye, V3 target) {
    c->pos = eye;
    c->b = v3norm(v3sub(eye, target));
    c->r = v3norm(v3cross(v3(0, 1, 0), c->b));
    c->u = v3cross(c->b, c->r);
}

// ============================================================================ GL
typedef struct { GLuint vao, vbo, ibo; int n; } GMesh;
typedef struct { GLuint p; GLint mvp, fog, tex, light, sink, spot; } Prog;
// world shaders: day / night (the drone's headlight lights the scene), opaque / cut-out (alpha-tested),
// and at night a variant for blended ground paint and water (no self-glowing surfaces)
enum { P_DAY, P_DAY_CUT, P_NIGHT, P_NIGHT_CUT, P_NIGHT_FLAT, P_COUNT };
static SDL_Window *win;
static Prog pr[P_COUNT];
static GLuint p2, texarr, texfont, cur_vao;
static GLint u2_tex, u2_half;
static GMesh g_all, g_sky, g_gates, g_drone, g_dyn;
static World W;
#define TRACKS (W.map->tracks)
#define TRACK_COUNT (W.map->ntracks)
#define SPAWNS (W.map->spawns)
#define SPAWN_COUNT (W.map->nspawns)
static Mesh dyn, dmesh;
static Camera cam;
static int st_tris, st_calls;           // submitted this frame
static float st_ms, st_ms_max;          // CPU + GPU time of the last frame / worst of the last half second
static int perf_on;

static GLuint compile(GLenum type, const char *ver, const char *pre, const char *src) {
    GLuint s = glCreateShader(type);
    const char *parts[3] = { ver, pre, src };
    glShaderSource(s, 3, parts, 0);
    glCompileShader(s);
    GLint ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char b[512]; glGetShaderInfoLog(s, 512, 0, b); fprintf(stderr, "shader: %s\n", b); }
    return s;
}
static GLuint program(const char *ver, const char *pre, const char *vs, const char *fs) {
    GLuint p = glCreateProgram();
    glAttachShader(p, compile(GL_VERTEX_SHADER, ver, "", vs));
    glAttachShader(p, compile(GL_FRAGMENT_SHADER, ver, pre, fs));
    glBindAttribLocation(p, 0, "aPos"); glBindAttribLocation(p, 1, "aCol"); glBindAttribLocation(p, 2, "aUV"); glBindAttribLocation(p, 3, "aLayer");
    glLinkProgram(p);
    GLint ok;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char b[512]; glGetProgramInfoLog(p, 512, 0, b); fprintf(stderr, "link: %s\n", b); }
    return p;
}
static void bind(const GMesh *g) { if (cur_vao != g->vao) { glBindVertexArray(g->vao); cur_vao = g->vao; } }
static void upload(GMesh *g, const Mesh *m, GLenum usage) {
    if (!g->vao) {
        glGenVertexArrays(1, &g->vao); glGenBuffers(1, &g->vbo); glGenBuffers(1, &g->ibo);
        bind(g);
        glBindBuffer(GL_ARRAY_BUFFER, g->vbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g->ibo);
        for (int i = 0; i < 4; i++) glEnableVertexAttribArray(i);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (const void *)0);
        glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vtx), (const void *)12);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vtx), (const void *)16);
        glVertexAttribPointer(3, 1, GL_UNSIGNED_BYTE, GL_FALSE, sizeof(Vtx), (const void *)24);   // texture layer
    }
    bind(g);
    glBindBuffer(GL_ARRAY_BUFFER, g->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(Vtx) * m->n), m->v, usage);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(sizeof(unsigned) * m->ni), m->idx, usage);
    g->n = m->ni;
}
static void draw_range(Range r) {                                // a range of the bound mesh
    if (r.count <= 0) return;
    glDrawElements(GL_TRIANGLES, r.count, GL_UNSIGNED_INT, (const void *)(size_t)(r.first * sizeof(unsigned)));
    st_tris += r.count / 3; st_calls++;
}
static void draw_mesh(const GMesh *g) {
    if (!g->n) return;
    bind(g);
    draw_range((Range){0, g->n});
}
static void draw_dyn(const Mesh *m) {                            // small per-frame meshes (markers, shadow, props)
    if (!m->ni) return;
    upload(&g_dyn, m, GL_STREAM_DRAW);
    draw_range((Range){0, g_dyn.n});
}

// uSink: camera position and the range of the small props; towards the edge of that range they sink into the
// ground instead of popping in and out.
static const char *VS3 =
    "in vec3 aPos; in vec4 aCol; in vec2 aUV; in float aLayer; uniform mat4 uMVP; uniform vec4 uSink; uniform vec2 uSpot;\n"
    "out vec4 vCol; out vec3 vUV; out vec3 vC;\n"
    "void main(){ vec3 p = aPos;\n"
    " float k = clamp((distance(p, uSink.xyz) - uSink.w) * 0.025 + 1.0, 0.0, 1.0); p.y -= k * k * 10.0;\n"
    " gl_Position = uMVP * vec4(p, 1.0); vCol = aCol; vUV = vec3(aUV, aLayer); vC = vec3(gl_Position.xy * uSpot, gl_Position.w); }";
// CUT: alpha-tested (fences, foliage); far away the test becomes a dither so thin meshes fade instead of vanishing.
// NIGHT: the world is dark and lit by a headlight along the view axis. GLOW: vertex alpha < 1 marks surfaces
// that light themselves.
static const char *FS3 =
    "precision highp float; precision mediump sampler2DArray;\n"
    "uniform sampler2DArray uTex; uniform vec4 uFog; uniform vec4 uLight; in vec4 vCol; in vec3 vUV; in vec3 vC; out vec4 oCol;\n"
    "void main(){ vec4 t = texture(uTex, vUV);\n"
    "#ifdef CUT\n float b = fract(dot(floor(gl_FragCoord.xy), vec2(0.5, 0.75))) + 0.125;\n"
    " if (t.a < mix(0.4, b, clamp((vC.z - 6.0) * 0.1, 0.0, 1.0))) discard;\n#endif\n"
    " vec3 c = vCol.rgb * t.rgb;\n"
    "#ifdef NIGHT\n vec2 s = vC.xy / vC.z; float sp = clamp(1.0 - dot(s, s) * uLight.w, 0.0, 1.0);\n"
    " float l = uLight.x + sp * sp * uLight.y / (1.0 + uLight.z * vC.z * vC.z);\n"
    "#ifdef GLOW\n l = mix(1.0, l, vCol.a);\n#endif\n"
    " c *= l;\n#endif\n"
    " float f = 1.0 - exp(-vC.z * uFog.a);\n"
    " oCol = vec4(mix(c, uFog.rgb, f), vCol.a * t.a); }";
static const char *VS2 =
    "attribute vec2 aPos; attribute vec4 aCol; attribute vec2 aUV; varying vec4 vCol; varying vec2 vUV;"
    "uniform vec2 uHalf; void main(){ gl_Position = vec4(aPos.x / uHalf.x - 1.0, 1.0 - aPos.y / uHalf.y, 0.0, 1.0); vCol = aCol; vUV = aUV; }";
static const char *FS2 =
    "precision mediump float; uniform sampler2D uTex; varying vec4 vCol; varying vec2 vUV;"
    "void main(){ gl_FragColor = vec4(vCol.rgb, vCol.a * texture2D(uTex, vUV).a); }";

static int gl_init(void) {
    static const char *pre[P_COUNT] = { "", "#define CUT\n", "#define NIGHT\n#define GLOW\n", "#define CUT\n#define NIGHT\n", "#define NIGHT\n" };
    for (int i = 0; i < P_COUNT; i++) {
        pr[i].p = program("#version 300 es\n", pre[i], VS3, FS3);
        pr[i].mvp = glGetUniformLocation(pr[i].p, "uMVP"); pr[i].fog = glGetUniformLocation(pr[i].p, "uFog");
        pr[i].tex = glGetUniformLocation(pr[i].p, "uTex"); pr[i].light = glGetUniformLocation(pr[i].p, "uLight");
        pr[i].sink = glGetUniformLocation(pr[i].p, "uSink"); pr[i].spot = glGetUniformLocation(pr[i].p, "uSpot");
    }
    p2 = program("", "", VS2, FS2);
    u2_tex = glGetUniformLocation(p2, "uTex"); u2_half = glGetUniformLocation(p2, "uHalf");
    // every world texture is a layer of one array texture: no texture switches while drawing
    unsigned char *px = malloc(TEX_SIZE * TEX_SIZE * 4);
    glGenTextures(1, &texarr);
    glBindTexture(GL_TEXTURE_2D_ARRAY, texarr);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, TEX_SIZE, TEX_SIZE, TEX_COUNT, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    for (int i = 0; i < TEX_COUNT; i++) {
        tex_generate(i, px);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, i, TEX_SIZE, TEX_SIZE, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
    }
    free(px);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
    {                                           // sharper ground at grazing angles, if the driver offers it
        const char *ext = (const char *)glGetString(GL_EXTENSIONS), *want = getenv("FPV_ANISO");
        float a = want ? (float)atof(want) : 2.0f;
        if (a > 1.0f && ext && strstr(ext, "texture_filter_anisotropic")) glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE, a);
    }
    unsigned char *fb = malloc(512 * 512);
    FILE *f = fopen("font.bin", "rb");
    if (!f || fread(fb, 1, 512 * 512, f) != 512 * 512) { fprintf(stderr, "font.bin missing\n"); return 0; }
    fclose(f);
    glGenTextures(1, &texfont);
    glBindTexture(GL_TEXTURE_2D, texfont);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, 512, 512, 0, GL_ALPHA, GL_UNSIGNED_BYTE, fb);
    if (HS < 0.95f) glGenerateMipmap(GL_TEXTURE_2D);       // small screens draw the text smaller than the atlas
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, HS < 0.95f ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    free(fb);
    glBindVertexArray(0);                       // the HUD uses plain client arrays
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glViewport(0, 0, RW, RH);
    return 1;
}

// ============================================================================ render targets
// The settings' field of view is the horizontal one on a 4:3 screen. Wider screens see more to the sides
// (same vertical view), narrower ones more above and below (same horizontal view).
static float fov_h(float deg43) {
    float tx = tanf(deg43 * DEG * 0.5f);
    if (SW * 3 > SH * 4) tx *= 0.75f * SW / SH;
    return 2.0f * atanf(tx);
}
static GLuint fb_scr, fb_3d, rb_scr[2], rb_3d[2];   // fb_scr: the test screen of --res (0 = the real screen)
static int W3 = 640, H3 = 480;                     // the size the world is drawn at
static void fb_make(GLuint *fb, GLuint *rb, int w, int h) {
    if (*fb) { glDeleteFramebuffers(1, fb); glDeleteRenderbuffers(2, rb); *fb = 0; }
    if (w <= 0) return;
    glGenFramebuffers(1, fb); glGenRenderbuffers(2, rb);
    glBindFramebuffer(GL_FRAMEBUFFER, *fb);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[0]);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[0]);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[1]);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rb[1]);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        fprintf(stderr, "framebuffer %dx%d incomplete\n", w, h);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, fb); glDeleteRenderbuffers(2, rb); *fb = 0;
    }
}
static void screen_setup(int w, int h) {         // the HUD canvas for a w x h screen
    RW = w; RH = h;
    if (w * 3 >= h * 4) { SH = 480; SW = (int)(480.0f * w / h + 0.5f); }
    else { SW = 640; SH = (int)(640.0f * h / w + 0.5f); }
    HS = (float)RW / SW;
}
// Render resolution: Auto draws the world with at most about 520k pixels (a 720x720 screen in full; 1280x720 at 75%),
// so big screens on slow chips keep their frame rate. The HUD is always drawn at the full resolution.
static void res_update(void) {
    float k = cfg[C_RES] == 1 ? 1.0f : cfg[C_RES] == 2 ? 0.75f : cfg[C_RES] == 3 ? 0.5f : sqrtf(520000.0f / ((float)RW * RH));
    if (k > 0.92f) k = 1;
    int w = k < 1 ? (int)(RW * k + 0.5f) : RW, h = k < 1 ? (int)(RH * k + 0.5f) : RH;
    if (w == W3 && h == H3 && (k < 1) == (fb_3d != 0)) return;
    W3 = w; H3 = h;
    fb_make(&fb_3d, rb_3d, k < 1 ? w : 0, h);
    if (!fb_3d) { W3 = RW; H3 = RH; }
}
static int win_w = 640, win_h = 480;               // the real window
static void present(void) {
    if (fb_scr) {
        float k = fminf((float)win_w / RW, (float)win_h / RH);
        int w = (int)(RW * k), h = (int)(RH * k), x = (win_w - w) / 2, y = (win_h - h) / 2;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, fb_scr); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glViewport(0, 0, win_w, win_h);
        glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
        glBlitFramebuffer(0, 0, RW, RH, x, y, x + w, y + h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    }
    SDL_GL_SwapWindow(win);
}
static void target_3d(void) { glBindFramebuffer(GL_FRAMEBUFFER, fb_3d ? fb_3d : fb_scr); glViewport(0, 0, W3, H3); }
static void target_screen(void) {                 // the world, scaled up if it was drawn smaller; then the HUD on top
    if (fb_3d) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, fb_3d); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb_scr);
        glBlitFramebuffer(0, 0, W3, H3, 0, 0, RW, RH, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        static const GLenum ds = GL_DEPTH_STENCIL_ATTACHMENT;
        glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 1, &ds);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, fb_scr);
    glViewport(0, 0, RW, RH);
}

// ============================================================================ HUD (2D batch, font atlas)
typedef struct { float x, y; unsigned char r, g, b, a; float u, v; } HV;
#define HMAX 16384
static HV hv[HMAX];
static int hn;
static float h_ox, h_oy;                 // added to every HUD vertex (the centred menu box)
static int box_sw, box_sh;
static void box_begin(void) {            // lay out in a 640 x 480 box in the middle of the canvas
    box_sw = SW; box_sh = SH;
    h_ox = (float)((SW - 640) / 2); h_oy = (float)((SH - 480) / 2);
    SW = 640; SH = 480;
}
static void box_end(void) { SW = box_sw; SH = box_sh; h_ox = h_oy = 0; }
#define RGBA(r, g, b, a) ((unsigned)(r) << 24 | (unsigned)(g) << 16 | (unsigned)(b) << 8 | (unsigned)(a))
#define WHITE RGBA(255, 255, 255, 255)
#define BLACK RGBA(0, 0, 0, 255)
#define YELLOW RGBA(255, 210, 60, 255)
#define GREEN RGBA(90, 235, 120, 255)
#define RED RGBA(255, 80, 70, 255)
#define CYAN RGBA(120, 210, 255, 255)
#define GREY RGBA(170, 175, 185, 255)
static const float SOLID_U = 138.0f / 512, SOLID_V = 108.0f / 512;

static void h_v(float x, float y, float u, float v, unsigned c) {
    if (hn >= HMAX) return;
    HV *p = &hv[hn++];
    p->x = x + h_ox; p->y = y + h_oy; p->u = u; p->v = v; p->r = c >> 24; p->g = c >> 16 & 255; p->b = c >> 8 & 255; p->a = c & 255;
}
static void h_quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, unsigned c) {
    h_v(x0, y0, u0, v0, c); h_v(x1, y0, u1, v0, c); h_v(x1, y1, u1, v1, c);
    h_v(x0, y0, u0, v0, c); h_v(x1, y1, u1, v1, c); h_v(x0, y1, u0, v1, c);
}
static void h_rect(float x, float y, float w, float h, unsigned c) { h_quad(x, y, x + w, y + h, SOLID_U, SOLID_V, SOLID_U, SOLID_V, c); }
static void h_tri(float x0, float y0, float x1, float y1, float x2, float y2, unsigned c) {
    h_v(x0, y0, SOLID_U, SOLID_V, c); h_v(x1, y1, SOLID_U, SOLID_V, c); h_v(x2, y2, SOLID_U, SOLID_V, c);
}
static void h_line(float x0, float y0, float x1, float y1, float t, unsigned c) {
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) return;
    float nx = -dy / l * t * 0.5f, ny = dx / l * t * 0.5f;
    h_tri(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, c);
    h_tri(x0 + nx, y0 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c);
}
static void h_frame(float x, float y, float w, float h, float t, unsigned c) {
    h_rect(x, y, w, t, c); h_rect(x, y + h - t, w, t, c); h_rect(x, y + t, t, h - 2 * t, c); h_rect(x + w - t, y + t, t, h - 2 * t, c);
}
// font: 0 = small 8x16, 1 = big 12x24, 2 = huge 24x48 (big text at 2x or more uses it), 3 = giant digits 48x96;
// scale multiplies the cell. All in one 512x512 atlas (tools/mkfont.py).
static const struct { int cw, ch, cols, ox, oy; } FONTS[4] = { {8, 16, 32, 0, 128}, {12, 24, 21, 0, 0}, {24, 48, 21, 0, 256}, {48, 96, 5, 256, 0} };
static float text_w(const char *s, int font, float sc) { return strlen(s) * FONTS[font].cw * sc; }
static void h_text_raw(float x, float y, int font, float sc, unsigned c, const char *s) {
    // a big screen scales the HUD up: draw from the next bigger glyphs (same width per character), so it stays sharp
    if (font == 0 && sc * HS >= 1.4f) { font = 1; sc *= 8.0f / 12.0f; }
    if (font == 1 && sc * HS >= 1.7f) { font = 2; sc *= 0.5f; }
    int cw = FONTS[font].cw, ch = FONTS[font].ch, cols = FONTS[font].cols, ox = FONTS[font].ox, oy = FONTS[font].oy;
    for (; *s; s++, x += cw * sc) {
        int g = (unsigned char)*s - (font == 3 ? '0' : 32);
        if (font == 3) { if (g < 0 || g > 9) continue; }
        else if (g <= 0 || g > 94) { if (g != 0) g = '?' - 32; else continue; }
        float u0 = ox + (g % cols) * cw, v0 = oy + (g / cols) * ch;
        h_quad(x, y, x + cw * sc, y + ch * sc, (u0 + 0.02f) / 512, (v0 + 0.02f) / 512, (u0 + cw - 0.02f) / 512, (v0 + ch - 0.02f) / 512, c);
    }
}
// align: 0 left, 1 centre, 2 right. Drawn with a dark outline so it reads over any background.
static void h_text(float x, float y, int font, float sc, unsigned c, int align, const char *s) {
    float o = sc >= 2 || font >= 2 ? 2 : 1;
    if (font == 1 && sc >= 2) { font = 2; sc *= 0.5f; }     // drawn from the huge glyphs: sharp, not stretched
    float w = text_w(s, font, sc);
    x = floorf(align == 1 ? x - w * 0.5f : align == 2 ? x - w : x);
    unsigned sh = RGBA(0, 0, 0, (c & 255) * 200 / 255);
    h_text_raw(x + o, y + o, font, sc, sh, s); h_text_raw(x - o, y, font, sc, sh, s); h_text_raw(x, y - o, font, sc, sh, s);
    h_text_raw(x, y, font, sc, c, s);
}
static void h_textf(float x, float y, int font, float sc, unsigned c, int align, const char *fmt, ...) {
    char b[160];
    va_list ap;
    va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    h_text(x, y, font, sc, c, align, b);
}
static void h_flush(void) {
    if (!hn) return;
    glUseProgram(p2);
    glDisable(GL_DEPTH_TEST); glEnable(GL_BLEND); glDisable(GL_CULL_FACE);
    glBindVertexArray(0); cur_vao = 0;
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(HV), &hv[0].x);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(HV), &hv[0].r);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(HV), &hv[0].u);
    glBindTexture(GL_TEXTURE_2D, texfont);
    glUniform1i(u2_tex, 0);
    glUniform2f(u2_half, SW * 0.5f, SH * 0.5f);
    glDrawArrays(GL_TRIANGLES, 0, hn);
    hn = 0;
}

// ============================================================================ audio (motor synth + beeps)
static struct { float n[4]; float speed, vol, f_shaft, hiss; int blades; } au_in;
static struct {
    float ph[4], n[4], lp1, lp2, lp3, speed; unsigned rng;
    struct { float f, f2, t, dur, vol; } beep[6];
    float burst_t, burst_dur, burst_vol;
} au;
static float sintab[1024];
static SDL_AudioDeviceID adev;
#define SIN(x) sintab[(int)((x) * 1024.0f) & 1023]

static void audio_cb(void *ud, Uint8 *stream, int len) {
    (void)ud;
    Sint16 *o = (Sint16 *)stream;
    int frames = len / 4;
    static const float det[4] = {1.000f, 1.017f, 0.985f, 1.031f};
    const float SR = 44100.0f, B = (float)au_in.blades;
    for (int i = 0; i < frames; i++) {
        float s = 0, n3 = 0;
        for (int m = 0; m < 4; m++) {
            au.n[m] += (au_in.n[m] - au.n[m]) * 0.004f;
            float n = au.n[m];
            if (n < 0.02f) continue;
            au.ph[m] += n * au_in.f_shaft * det[m] / SR;
            if (au.ph[m] >= 1.0f) au.ph[m] -= 1.0f;
            float p = au.ph[m];
            // shaft imbalance, blade-pass frequency and its harmonics, a little motor whine
            float w = 0.10f * SIN(p) + 1.00f * SIN(p * B) + 0.55f * SIN(p * 2 * B + 0.31f) + 0.30f * SIN(p * 3 * B + 0.67f)
                    + 0.16f * SIN(p * 4 * B + 0.12f) + 0.08f * SIN(p * 5 * B + 0.45f) + 0.07f * SIN(p * 7);
            s += w * n * sqrtf(n);
            n3 += n * n * n;
        }
        au.rng = au.rng * 1664525u + 1013904223u;
        float white = (float)(au.rng >> 8 & 0xFFFF) / 32768.0f - 1.0f;
        au.lp1 += (white - au.lp1) * 0.35f;                 // prop hiss: band 1.5 - 6 kHz
        au.lp2 += (au.lp1 - au.lp2) * 0.20f;
        au.lp3 += (white - au.lp3) * 0.045f;                // wind rush: below ~350 Hz
        au.speed += (au_in.speed - au.speed) * 0.0005f;
        float sp = au.speed / 40.0f; if (sp > 1.2f) sp = 1.2f;
        float mix = s * 0.085f + (au.lp1 - au.lp2) * 0.22f * n3 + au.lp3 * 1.6f * sp * sp;
        for (int b = 0; b < 6; b++) {
            if (au.beep[b].dur <= 0) continue;
            if (au.beep[b].t < 0) { au.beep[b].t += 1.0f / SR; continue; }      // delayed start
            float t = au.beep[b].t, d = au.beep[b].dur, k = t / d;
            float f = au.beep[b].f + (au.beep[b].f2 - au.beep[b].f) * k;
            float env = k < 0.05f ? k / 0.05f : (1.0f - k) * 1.05f;
            mix += SIN(t * f) * au.beep[b].vol * (env > 1 ? 1 : env);
            au.beep[b].t += 1.0f / SR;
            if (au.beep[b].t >= d) au.beep[b].dur = 0;
        }
        if (au.burst_dur > 0) {
            float k = au.burst_t / au.burst_dur;
            mix += (white * 0.6f + au.lp3 * 3.0f) * au.burst_vol * (1.0f - k) * (1.0f - k);
            au.burst_t += 1.0f / SR;
            if (au.burst_t >= au.burst_dur) au.burst_dur = 0;
        }
        mix += white * 0.30f * au_in.hiss * au_in.hiss;      // radio static far out
        mix *= au_in.vol;
        mix = mix / (1.0f + fabsf(mix));                    // soft clip
        Sint16 v = (Sint16)(mix * 30000.0f);
        o[i * 2] = v; o[i * 2 + 1] = v;
    }
}
static void beep(float f, float f2, float dur, float vol, float delay) {
    if (!adev && !video_mode) return;
    if (adev) SDL_LockAudioDevice(adev);
    for (int b = 0; b < 6; b++)
        if (au.beep[b].dur <= 0) { au.beep[b].f = f; au.beep[b].f2 = f2; au.beep[b].t = -delay; au.beep[b].dur = dur; au.beep[b].vol = vol; break; }
    if (adev) SDL_UnlockAudioDevice(adev);
}
static void burst(float vol, float dur) {
    if (!adev && !video_mode) return;
    if (adev) SDL_LockAudioDevice(adev);
    au.burst_t = 0; au.burst_dur = dur; au.burst_vol = vol;
    if (adev) SDL_UnlockAudioDevice(adev);
}
static void audio_init(void) {
    for (int i = 0; i < 1024; i++) sintab[i] = sinf(i * 6.2831853f / 1024.0f);
    au.rng = 99; au_in.blades = 3; au_in.f_shaft = 480;
    if (video_mode) return;                     // the recorder renders the sound itself, frame by frame
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = 44100; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 512; want.callback = audio_cb;
    adev = SDL_OpenAudioDevice(0, 0, &want, &have, 0);
    if (adev) SDL_PauseAudioDevice(adev, 0); else fprintf(stderr, "audio: %s\n", SDL_GetError());
}

// ============================================================================ input
enum { B_B, B_A, B_X, B_Y, B_L1, B_R1, B_L2, B_R2, B_UP, B_DOWN, B_LEFT, B_RIGHT, B_SELECT, B_START, B_L3, B_R3, B_N };
static SDL_Joystick *joy;
static SDL_GameController *pad;          // when SDL knows the pad's layout: buttons by name, not by number
static int held[B_N];
static float axis[4];
static int fuzz_fd = -1;
static struct input_absinfo fuzz_old[4];
static const int fuzz_code[4] = {ABS_X, ABS_Y, ABS_RX, ABS_RY};

// The pad's driver filters stick changes smaller than 32 of 1800 counts ("fuzz"). Turn that off while we run
// so small stick movements arrive; restored on exit.
static void fuzz_set(int on) {
    if (on) {
        for (int i = 0; i < 8 && fuzz_fd < 0; i++) {
            char p[64], name[128] = "";
            snprintf(p, sizeof p, "/dev/input/event%d", i);
            int fd = open(p, O_RDWR | O_NONBLOCK);
            if (fd < 0) continue;
            ioctl(fd, EVIOCGNAME(sizeof name), name);
            if (strstr(name, "Gamepad")) fuzz_fd = fd; else close(fd);
        }
        if (fuzz_fd < 0) return;
        for (int a = 0; a < 4; a++) {
            if (ioctl(fuzz_fd, EVIOCGABS(fuzz_code[a]), &fuzz_old[a]) < 0) { close(fuzz_fd); fuzz_fd = -1; return; }
            struct input_absinfo n = fuzz_old[a];
            n.fuzz = 0; n.flat = 0;
            ioctl(fuzz_fd, EVIOCSABS(fuzz_code[a]), &n);
        }
    } else if (fuzz_fd >= 0) {
        for (int a = 0; a < 4; a++) {
            struct input_absinfo cur;
            if (ioctl(fuzz_fd, EVIOCGABS(fuzz_code[a]), &cur) == 0) { cur.fuzz = fuzz_old[a].fuzz; cur.flat = fuzz_old[a].flat; ioctl(fuzz_fd, EVIOCSABS(fuzz_code[a]), &cur); }
        }
        close(fuzz_fd); fuzz_fd = -1;
    }
}
static void read_axes(void) {
    for (int a = 0; a < 4; a++) {
        static const SDL_GameControllerAxis PA[4] = { SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY, SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_RIGHTY };
        float v = pad ? SDL_GameControllerGetAxis(pad, PA[a]) / 32767.0f
                : joy && SDL_JoystickNumAxes(joy) > a ? SDL_JoystickGetAxis(joy, a) / 32767.0f : 0;
        int side = v > 0;
        float av = fabsf(v);
        if (av > 1) av = 1;
        if (av > ext[a][side] + 0.005f) { ext[a][side] = av; cfg_dirty = 1; }     // learn the real stick travel
        axis[a] = clampf(v / ext[a][side], -1, 1);
    }
}
// A game controller mapping is used when the launcher hands one over (SDL_GAMECONTROLLERCONFIG, as PortMaster
// does) or FPV_PAD=1; otherwise the joystick's own button numbers, which are the R36S layout.
static void pad_open(int i) {
    const char *map = getenv("SDL_GAMECONTROLLERCONFIG"), *want = getenv("FPV_PAD");
    int use = (map && *map) || (want && *want == '1');
    if (use && SDL_IsGameController(i) && (pad = SDL_GameControllerOpen(i))) { joy = SDL_GameControllerGetJoystick(pad); fprintf(stderr, "pad: %s (mapped)\n", SDL_GameControllerName(pad)); return; }
    joy = SDL_JoystickOpen(i);
    if (joy) fprintf(stderr, "pad: %s (raw buttons)\n", SDL_JoystickName(joy));
}
static int pad_button(int b) {                    // SDL controller button -> our button, -1 = not used
    switch (b) {
    case SDL_CONTROLLER_BUTTON_A: return B_A;  case SDL_CONTROLLER_BUTTON_B: return B_B;
    case SDL_CONTROLLER_BUTTON_X: return B_X;  case SDL_CONTROLLER_BUTTON_Y: return B_Y;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return B_L1; case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return B_R1;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return B_UP; case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return B_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return B_LEFT; case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return B_RIGHT;
    case SDL_CONTROLLER_BUTTON_BACK: return B_SELECT; case SDL_CONTROLLER_BUTTON_START: return B_START;
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return B_L3; case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return B_R3;
    default: return -1;
    }
}
static float dz(float v, float d) { float a = fabsf(v); return a <= d ? 0 : (a - d) / (1 - d) * (v > 0 ? 1 : -1); }
static void square(float *x, float *y) {       // circular stick gate -> full square range
    float r = sqrtf(*x * *x + *y * *y), m = fmaxf(fabsf(*x), fabsf(*y));
    if (m < 1e-5f) return;
    float k = r / m;
    *x = clampf(*x * k, -1, 1); *y = clampf(*y * k, -1, 1);
}
static Sim sim;
static float stick_disp[4];                    // processed left x/y, right x/y for the on-screen sticks
static int thr_latch;                          // centre=hover mode: props idle on the ground until the stick is pushed up once
static void get_sticks(Sticks *out) {
    float lx = axis[0], ly = -axis[1], rx = axis[2], ry = -axis[3];
    if (cfg[C_SQUARE]) {                       // only the stick without the throttle, so yaw never changes the throttle
        if (cfg[C_STICK_MODE] == 0 || cfg[C_STICK_MODE] == 2) square(&lx, &ly); else square(&rx, &ry);
    }
    float thr, yaw, pitch, roll;
    switch (cfg[C_STICK_MODE]) {
    case 0: pitch = ly; yaw = lx; thr = ry; roll = rx; break;
    case 2: pitch = ly; roll = lx; thr = ry; yaw = rx; break;
    case 3: thr = ly; roll = lx; pitch = ry; yaw = rx; break;
    default: thr = ly; yaw = lx; pitch = ry; roll = rx; break;
    }
    float d = cfg[C_DEADZONE] / 100.0f;
    int same = cfg[C_STICK_MODE] == 1 || cfg[C_STICK_MODE] == 2;      // roll and pitch on one stick: radial deadzone
    if (same) {
        float r = sqrtf(roll * roll + pitch * pitch);
        if (r <= d) roll = pitch = 0;
        else { float k = fminf((r - d) / (1 - d), 1.42f) / r; roll = clampf(roll * k, -1, 1); pitch = clampf(pitch * k, -1, 1); }
    } else { roll = dz(roll, d); pitch = dz(pitch, d); }
    yaw = dz(yaw, d * 1.3f);
    float t;
    if (cfg[C_THR_MODE] == 0) {                // centre = hover at the present pack voltage, finer control around it
        float vf = sim.volt / sim.vref, y = sim.P.mass * 9.81f / (4.0f * sim.P.thrust_max * vf * vf);
        float tc = clampf((powf(clampf(y, 0, 1), 1.0f / sim.P.thr_exp) - sim.P.idle) / (1.0f - sim.P.idle), 0.02f, 0.95f);
        float s = dz(thr, 0.05f);
        t = s < 0 ? tc * (1 + s) : tc + (1 - tc) * (0.7f * s + 0.3f * s * s);
        if (!thr_latch) { if (s > 0.12f && sim.armed) thr_latch = 1; else t = 0; }
    } else if (cfg[C_THR_MODE] == 1) {         // like a radio; a flight controller will not spin up with the throttle raised
        t = (thr + 1) * 0.5f;
        if (!thr_latch) { if (t < 0.08f && sim.armed) thr_latch = 1; else t = 0; }
    }
    else t = dz(thr, 0.04f) > 0 ? dz(thr, 0.04f) : 0;
    out->thr = clampf(t, 0, 1);
    out->roll = roll; out->yaw = yaw;
    out->pitch = cfg[C_INV_PITCH] ? -pitch : pitch;
    stick_disp[0] = lx; stick_disp[1] = ly; stick_disp[2] = rx; stick_disp[3] = ry;
}

// ============================================================================ game state
enum { S_MENU, S_SETTINGS, S_HELP, S_FLY };
enum { PH_READY, PH_COUNT, PH_FLY, PH_CRASH, PH_DONE };
static int state = S_MENU, running = 1;
static int menu_sel, set_sel, set_top, pause_sel, paused, settings_from_pause;
static int race_sel, free_map, level_sel; // menu choices
static int cur_track = -1;              // -1 = free flight, else the race track (or level) index on the map
static int cur_level = -1;              // >= 0: playing this campaign level
static int cur_map = -1;
static const Track *act;                // the active race track or level
static struct { int map, idx; } LV[LEVEL_MAX], RC[64];   // the campaign and the race list, over all maps
static int nlv, nrc;
static void lists(void) {
    nlv = nrc = 0;
    for (int m = 0; m < MAP_COUNT; m++) {
        for (int i = 0; i < MAPS[m]->nlevels && nlv < LEVEL_MAX; i++) { LV[nlv].map = m; LV[nlv].idx = i; nlv++; }
        for (int i = 0; i < MAPS[m]->ntracks && nrc < 64 && i < 8; i++) { RC[nrc].map = m; RC[nrc].idx = i; nrc++; }
    }
    if (unlocked < 1) unlocked = 1;
}
static float *best_slot(void) { return cur_level >= 0 ? &lvbest[cur_level] : &rbest[cur_map & 7][cur_track & 7]; }
#define BEST (*best_slot())
static int phase, cam_mode, spawn_i;
static int gate_i, gate_total, last_gate = -1;
static float race_t, count_t, fly_t, msg_t, new_best_t;
static char msg[64];
static Sticks sticks;
static float game_t;
static V3 chase_pos;
#define NEAR_MAX 256
static Box near_box[NEAR_MAX];
static int near_n, near_peak, near_lost;        // collision candidates; the most ever needed; how many did not fit
static int shot_mode, shot_frames;
static const char *shot_path, *shot_scene = "";
static float fps_now;
static float sig_noise, sig_lost_t;              // video interference far from the middle (the map's boundary)

static void apply_cfg(void) {
    sim.rate[0] = sim.rate[1] = (RateCurve){ (float)cfg[C_RP_CENTER], (float)cfg[C_RP_MAX], cfg[C_RP_EXPO] / 100.0f };
    sim.rate[2] = (RateCurve){ (float)cfg[C_Y_CENTER], (float)cfg[C_Y_MAX], cfg[C_Y_EXPO] / 100.0f };
    sim.angle_mode = cfg[C_MODE];
    sim.yaw_level = !cfg[C_YAW_TURN];
    sim.infinite_batt = cfg[C_BATT];
    sim.crash_speed = cfg[C_CRASH] ? 6.5f : 0;
    sim.P.wash = QUAD_PRESETS[cfg[C_QUAD]].wash * cfg[C_WASH] / 100.0f;
    au_in.vol = cfg[C_VOLUME] / 10.0f * 1.6f;
    au_in.f_shaft = sim.P.rpm_max / 60.0f;
    au_in.blades = sim.P.blades;
}
static void build_drone(void) {
    const QuadParams *P = &sim.P;
    float k = P->arm / 0.0795f, a = P->arm;
    mesh_reset(&dmesh);
    mesh_box(&dmesh, 0, 0, 0, a * 1.45f, 0.004f * k, 0.011f * k, 45, 0x2a2c30, TEX_WHITE, 1, 1, &W.env, 0, 1);
    mesh_box(&dmesh, 0, 0, 0, a * 1.45f, 0.004f * k, 0.011f * k, -45, 0x2a2c30, TEX_WHITE, 1, 1, &W.env, 0, 1);
    mesh_box(&dmesh, 0, 0.008f * k, 0, 0.022f * k, 0.008f * k, 0.070f * k, 0, 0x3a3d44, TEX_WHITE, 1, 1, &W.env, 0, 1);
    mesh_box(&dmesh, 0, 0.030f * k, 0.008f * k, 0.018f * k, 0.014f * k, 0.040f * k, 0, 0xd8a020, TEX_WHITE, 1, 1, &W.env, 0, 1);
    mesh_box(&dmesh, 0, 0.022f * k, -0.072f * k, 0.014f * k, 0.014f * k, 0.012f * k, 0, 0xe04030, TEX_WHITE, 1, 1, &W.env, 0, 1);
    mesh_box(&dmesh, 0, 0.010f * k, 0.074f * k, 0.020f * k, 0.004f * k, 0.004f * k, 0, 0x30ff60, TEX_WHITE, 1, 1, &W.env, 0, 1);
    for (int i = 0; i < 4; i++)
        mesh_box(&dmesh, (i & 1 ? -a : a), 0.012f * k, (i & 2 ? a : -a), 0.013f * k, 0.011f * k, 0.013f * k, 0, 0x7a2fd0, TEX_WHITE, 1, 1, &W.env, 0, 1);
    upload(&g_drone, &dmesh, GL_STATIC_DRAW);
}
static void set_quad(void) {
    sim_init(&sim, &QUAD_PRESETS[cfg[C_QUAD]]);
    sim.ground = world_ground; sim.ground_ud = &W;
    apply_cfg();
    build_drone();
}
static void say(const char *s, float secs) { snprintf(msg, sizeof msg, "%s", s); msg_t = secs; }

static void spawn_at(float x, float y, float z, float yawdeg) {
    // y = rough absolute height; the drone is put on the surface (ground, water, roof, deck) found just below it
    float fl = fmaxf(world_floor(&W, x, y + 0.6f, z), world_ground(&W, x, z, 0));
    sim.has_deck = 0;
    sim_reset(&sim, v3(x, fl + sim.P.radius + 0.005f, z), yawdeg * DEG);
    thr_latch = 0;
    apply_cfg();
    chase_pos = v3add(sim.pos, v3(sinf(yawdeg * DEG) * 3, 1.2f, cosf(yawdeg * DEG) * 3));
}
static const Gate *seq_gate(int i) { return &W.gate[i % act->n]; }   // heights made absolute
static void spawn_point(void) {
    const Spawn *s = &SPAWNS[spawn_i];
    spawn_at(s->x, (s->ref ? gy(&W, s->rx, s->rz) : gy(&W, s->x, s->z)) + s->y, s->z, s->yaw);
}
static void restart(void) {
    phase = PH_READY; race_t = 0; fly_t = 0; gate_i = 0; last_gate = -1; new_best_t = 0; msg_t = 0;
    if (cur_track >= 0) {
        const Track *t = act;
        gate_total = t->n * t->laps + (t->loop ? 1 : 0);
        spawn_at(t->sx, gy(&W, t->sx, t->sz) + t->sy, t->sz, t->syaw);
    } else spawn_point();
}
static void respawn(void) {              // after a crash: back to the last gate (race) or the spawn point
    if (cur_track >= 0 && last_gate >= 0 && phase != PH_DONE) {
        const Gate *g = seq_gate(last_gate);
        V3 c, r, f;
        gate_axes(g, &c, &r, &f);
        float back = g->type == GATE_FRAME || g->type == GATE_HOOP ? 6 : gate_down(g) ? 6 : 5;
        float gx = c.x - f.x * back, gz = c.z - f.z * back, gr = gy(&W, gx, gz);
        float y = g->type == GATE_WINDOW ? g->cy - g->h * 0.5f - 1.0f : g->type == GATE_DIVE ? g->cy : g->type == GATE_HOOP ? g->cy - g->h * 0.5f : gr;
        spawn_at(gx, y, gz, g->yaw);
        sim.armed = 1; phase = PH_FLY;
    } else if (cur_track >= 0) restart();
    else { spawn_point(); phase = PH_READY; }
}
static void build_drone(void);
static void load_map(int m) {                    // build the map's world and hand it to the GPU
    if (m == cur_map) return;
    world_build(&W, MAPS[m]);
    upload(&g_all, &W.all, GL_STATIC_DRAW); upload(&g_sky, &W.sky, GL_STATIC_DRAW);
    cur_map = m; spawn_i = 0;
    build_drone();                               // its baked light depends on the map
}
static void start_flight(int track) {            // on the current map: -1 free flight, else a race track
    cur_track = track; cur_level = -1;
    act = track >= 0 ? &TRACKS[track] : 0;
    world_set_track(&W, act);
    upload(&g_gates, &W.gates, GL_STATIC_DRAW);
    state = S_FLY; paused = 0; cam_mode = 0;
    restart();
}
static void start_level(int l) {
    if (l < 0 || l >= nlv) return;
    load_map(LV[l].map);
    cur_level = l; cur_track = LV[l].idx;
    act = &W.map->levels[LV[l].idx];
    world_set_track(&W, act);
    upload(&g_gates, &W.gates, GL_STATIC_DRAW);
    state = S_FLY; paused = 0; cam_mode = 0;
    restart();
}
static void gate_event(void) {
    const Track *t = act;
    last_gate = gate_i;
    gate_i++;
    if (gate_i >= gate_total) {
        phase = PH_DONE;
        beep(660, 660, 0.12f, 0.35f, 0); beep(880, 880, 0.12f, 0.35f, 0.13f); beep(1320, 1320, 0.30f, 0.35f, 0.26f);
        if (BEST <= 0 || race_t < BEST) { BEST = race_t; new_best_t = 1; }
        if (cur_level >= 0 && unlocked < cur_level + 2) unlocked = cur_level + 2 < nlv ? cur_level + 2 : nlv;
        cfg_save();
    } else {
        beep(990, 1480, 0.09f, 0.30f, 0);
        if (t->laps > 1 && gate_i % t->n == 1 && gate_i > 1) { char b[32]; snprintf(b, sizeof b, "LAP %d/%d", gate_i / t->n + 1, t->laps); say(b, 1.5f); }
    }
}

static void update_fly(float dt) {
    game_t += dt;
    if (msg_t > 0) msg_t -= dt;
    Sticks in;
    get_sticks(&in);
    if (shot_mode) { in = (Sticks){ sim.hover_thr * (game_t < 1.0f ? 1.6f : 1.05f), game_t > 0.9f && game_t < 1.15f ? 0.3f : 0, game_t > 0.6f && game_t < 0.8f ? 0.35f : 0, 0 }; }
    sticks = in;
    if (paused) return;
    if (phase == PH_COUNT) {
        float before = count_t;
        count_t -= dt;
        if (floorf(before) != floorf(count_t) && count_t > 0) beep(440, 440, 0.12f, 0.35f, 0);
        if (count_t <= 0) { phase = PH_FLY; sim.armed = 1; beep(880, 880, 0.35f, 0.4f, 0); say("GO!", 0.8f); }
    }
    if (phase == PH_FLY) { fly_t += dt; if (cur_track >= 0) race_t += dt; }
    // collision candidates near the drone
    near_n = 0;
    float reach = 1.5f + v3len(sim.vel) * 0.08f;
    for (int pass = 0; pass < 2; pass++) {       // the gates first, so they can never be the ones that do not fit
        int i0 = pass ? 0 : W.nstatic, i1 = pass ? W.nstatic : W.nbox;
        for (int i = i0; i < i1; i++) {
            float dx = W.box[i].cx - sim.pos.x, dy = W.box[i].cy - sim.pos.y, dzz = W.box[i].cz - sim.pos.z, r = W.boxr[i] + reach;
            if (dx * dx + dy * dy + dzz * dzz >= r * r || box_dist(&W.box[i], sim.pos) >= reach) continue;
            if (near_n < NEAR_MAX) near_box[near_n++] = W.box[i]; else near_lost++;
        }
    }
    if (near_n > near_peak) near_peak = near_n;
    {                                            // a roof or deck under the drone counts as ground for the ground effect
        float fl = world_floor(&W, sim.pos.x, sim.pos.y - sim.P.radius + 0.05f, sim.pos.z);
        sim.has_deck = fl > gy(&W, sim.pos.x, sim.pos.z) + 0.01f;
        sim.deck = fl;
    }
    static float acc;
    acc += dt;
    int steps = 0;
    sim.impact = 0;
    int was_crashed = sim.crashed;
    while (acc >= PHYS_DT && steps < 64) {
        V3 p0 = sim.pos;
        sim_step(&sim, &in, PHYS_DT, near_box, near_n);
        if (cur_track >= 0 && phase == PH_FLY && gate_i < gate_total && gate_passed(seq_gate(gate_i), p0, sim.pos)) gate_event();
        acc -= PHYS_DT; steps++;
    }
    if (acc > 0.05f) acc = 0;
    if (sim.impact > 1.2f) burst(clampf(sim.impact / 12.0f, 0.1f, 0.9f), 0.25f + clampf(sim.impact / 30.0f, 0, 0.4f));
    if (!sim.crashed && sim.contact && !sim.has_deck && sim.agl < sim.P.arm * 1.5f + sim.P.radius && world_wet(&W, sim.pos.x, sim.pos.z)) {
        sim.crashed = 1; sim.armed = 0;          // water: the flight is over
        burst(0.5f, 0.5f); say("SPLASH", 1.5f);
    }
    if (sim.crashed && !was_crashed && (phase == PH_FLY || phase == PH_DONE)) { if (phase == PH_FLY) phase = PH_CRASH; }
    {   // analog video: the further from the middle, the more static; past the edge the signal is lost
        float d = fmaxf(fabsf(sim.pos.x), fabsf(sim.pos.z)) - (W.half - 280);
        sig_noise = clampf(d / 330.0f, 0, 1.2f);
        sig_lost_t = sig_noise >= 1.0f ? sig_lost_t + dt : 0;
        if (sig_lost_t > 1.2f) { sig_lost_t = 0; sig_noise = 0; say("SIGNAL LOST", 1.5f); respawn(); }
    }
    if (sim.agl < -5) respawn();
    for (int m = 0; m < 4; m++) au_in.n[m] = sim.n[m];
    au_in.hiss = sig_noise;
    au_in.speed = v3len(sim.vel);
}

// ============================================================================ rendering the 3D scene
static void highlight(const Gate *g, unsigned rgb, int fill, int edge) {
    V3 c, r, f;
    gate_axes(g, &c, &r, &f);
    V3 up = gate_down(g) ? f : v3(0, 1, 0);
    V3 a = v3mul(r, g->w * 0.5f), b = v3mul(up, g->h * 0.5f);
    V3 p0 = v3sub(v3sub(c, a), b), p1 = v3sub(v3add(c, a), b), p2 = v3add(v3add(c, a), b), p3 = v3add(v3sub(c, a), b);
    mesh_tri(&dyn, p0, p1, p2, rgb, fill); mesh_tri(&dyn, p0, p2, p3, rgb, fill);
    V3 q[4] = {p0, p1, p2, p3};
    for (int i = 0; i < 4; i++) {               // border bars
        V3 s = q[i], e = q[(i + 1) & 3], in = v3mul(v3norm(v3sub(c, v3mul(v3add(s, e), 0.5f))), 0.22f);
        mesh_tri(&dyn, s, e, v3add(e, in), rgb, edge); mesh_tri(&dyn, s, v3add(e, in), v3add(s, in), rgb, edge);
    }
}
static int vis[CHUNKS * CHUNKS], nvis;          // visible chunks, near to far
static float visd[CHUNKS * CHUNKS];             // their distances
static unsigned char clod[CHUNKS * CHUNKS], cvis[CHUNKS * CHUNKS];   // per chunk: far-terrain version? visible?
// Which chunks can the camera see? Sorted near to far (helps the GPU reject hidden pixels early).
// A chunk shows its full terrain within lod_near, or further out if the far version would be visibly wrong.
static void cull(float far_draw, float lod_near) {
    float tx = tanf(cam.fovh * 0.5f), ty = tx * SH / SW;
    V3 f = v3mul(cam.b, -1);
    V3 pl[4] = { v3add(cam.r, v3mul(f, tx)), v3sub(v3mul(f, tx), cam.r), v3add(cam.u, v3mul(f, ty)), v3sub(v3mul(f, ty), cam.u) };
    nvis = 0;
    for (int c = 0; c < CHUNKS * CHUNKS; c++) {
        const Chunk *C = &W.chunk[c];
        V3 ctr = v3((C->min[0] + C->max[0]) * 0.5f, (C->min[1] + C->max[1]) * 0.5f, (C->min[2] + C->max[2]) * 0.5f);
        V3 e = v3((C->max[0] - C->min[0]) * 0.5f, (C->max[1] - C->min[1]) * 0.5f, (C->max[2] - C->min[2]) * 0.5f);
        V3 d = v3sub(ctr, cam.pos);
        float qx = fmaxf(fabsf(d.x) - e.x, 0), qy = fmaxf(fabsf(d.y) - e.y, 0), qz = fmaxf(fabsf(d.z) - e.z, 0);
        float dist = sqrtf(qx * qx + qy * qy + qz * qz);
        clod[c] = dist >= fmaxf(lod_near, 70.0f * C->err1);
        cvis[c] = 0;
        if (dist > far_draw) continue;
        int out = 0;
        for (int k = 0; k < 4 && !out; k++)
            if (v3dot(pl[k], d) + fabsf(pl[k].x) * e.x + fabsf(pl[k].y) * e.y + fabsf(pl[k].z) * e.z < 0) out = 1;
        if (out) continue;
        cvis[c] = 1;
        int i = nvis++;
        while (i > 0 && visd[i - 1] > dist) { vis[i] = vis[i - 1]; visd[i] = visd[i - 1]; i--; }
        vis[i] = c; visd[i] = dist;
    }
}
static void use(const Prog *p, const float *mvp, float fogd, float sink) {
    glUseProgram(p->p);
    glUniform1i(p->tex, 0);
    glUniformMatrix4fv(p->mvp, 1, GL_FALSE, mvp);
    glUniform4f(p->fog, W.env.fog[0], W.env.fog[1], W.env.fog[2], fogd);
    glUniform4f(p->sink, cam.pos.x, cam.pos.y, cam.pos.z, sink);
    glUniform2f(p->spot, fmaxf(1.0f, 0.75f * SW / SH), fmaxf(1.0f, 4.0f * SH / (3.0f * SW)));
    const float *hl = W.env.headlight;              // ambient, headlight power, falloff, cone
    if (p->light >= 0) { if (hl[1] > 0) glUniform4f(p->light, hl[0], hl[1], hl[2], hl[3]); else glUniform4f(p->light, 0.10f, 2.4f, 0.0012f, 1.5f); }
}
static float cam_clearance(void) {          // distance from the camera to the nearest thing it could clip into
    V3 n;
    float c = (cam.pos.y - world_ground(&W, cam.pos.x, cam.pos.z, &n)) * n.y;
    for (int i = 0; i < near_n; i++) {
        float d = box_dist(&near_box[i], cam.pos);
        if (d < c) c = d;
    }
    return c;
}
// The surface a shadow falls on under (x, z), seen from height y: ground, water, or the top of a box.
static float shadow_surface(float x, float y, float z, V3 *n) {
    float g = world_ground(&W, x, z, n), fl = world_floor(&W, x, y, z);
    if (fl > g + 0.01f) { *n = v3(0, 1, 0); return fl; }
    return g;
}
#define NO_SINK 1e9f
static void render_world(int show_drone) {
    float P[16], Pd[16], V[16], VP[16], VPd[16], VPs[16], M[16], MVP[16];
    float tx = tanf(cam.fovh * 0.5f), ty = tx * SH / SW, fovy = 2.0f * atanf(ty);
    // Near plane: as far out as the surroundings allow (depth precision), but in FPV its corners always stay
    // inside the collision hull, so walls never clip open.
    float zn = 0.3f;
    if (state == S_FLY && !perf_on) {
        float zmin = clampf(0.6f * (sim.P.radius - 0.025f * sim.P.arm / 0.0795f), 0.01f, 0.05f);
        zn = show_drone ? 0.05f : clampf(0.8f * cam_clearance() / sqrtf(1.0f + tx * tx + ty * ty), zmin, 0.2f);
    }
    const float fogd = W.env.fog_density, range = W.env.detail_range, nearr = range * 1.3f;
    const int night = W.env.night, NS = CHUNKS / SUPER;
    const Prog *po = &pr[night ? P_NIGHT : P_DAY], *pc = &pr[night ? P_NIGHT_CUT : P_DAY_CUT], *pf = &pr[night ? P_NIGHT_FLAT : P_DAY];
    m4_persp(P, fovy, (float)SW / SH, zn, 12000.0f);
    memcpy(Pd, P, sizeof P);
    Pd[14] *= 1.006f;                            // ground paint: pulled 0.6 % of its distance towards the camera
    m4_view(V, &cam, 0); m4_mul(VP, P, V); m4_mul(VPd, Pd, V);
    m4_view(V, &cam, 1); m4_mul(VPs, P, V);
    st_tris = st_calls = 0;
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    cull(fminf(6000.0f, 4.6f / fogd), nearr);

    // ---- 1. everything solid, near chunks first: structures, terrain, gates, small props
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glEnable(GL_CULL_FACE); glDisable(GL_BLEND);
    use(po, VP, fogd, NO_SINK);
    bind(&g_all);
    // A super-chunk whose chunks all show their far version is drawn whole: one call per layer.
    unsigned char whole[(CHUNKS / SUPER) * (CHUNKS / SUPER)], cwhole[CHUNKS * CHUNKS];
    for (int s = 0; s < NS * NS; s++) {
        int any = 0, all1 = 1;
        for (int j = 0; j < SUPER; j++)
            for (int i = 0; i < SUPER; i++) {
                int c = ((s / NS) * SUPER + j) * CHUNKS + (s % NS) * SUPER + i;
                any |= cvis[c]; all1 &= clod[c];
            }
        whole[s] = any && all1;
        for (int j = 0; j < SUPER; j++)
            for (int i = 0; i < SUPER; i++) cwhole[((s / NS) * SUPER + j) * CHUNKS + (s % NS) * SUPER + i] = (unsigned char)all1;
    }
    for (int i = 0; i < nvis; i++)
        if (!cwhole[vis[i]]) draw_range(W.chunk[vis[i]].r[S_MAIN]);
    for (int s = 0; s < NS * NS; s++)
        if (whole[s]) draw_range(W.super[s].main);
    for (int i = 0; i < nvis; i++)
        if (!cwhole[vis[i]]) draw_range(W.chunk[vis[i]].r[clod[vis[i]] ? S_TERRAIN1 : S_TERRAIN]);
    for (int s = 0; s < NS * NS; s++)
        if (whole[s]) draw_range(W.super[s].terrain);
    draw_range(W.ring);
    if (!hide_gates) draw_mesh(&g_gates);
    if (show_drone) {
        m4_model(M, sim.pos, sim.q);
        m4_mul(MVP, VP, M);
        glUniformMatrix4fv(po->mvp, 1, GL_FALSE, MVP);
        draw_mesh(&g_drone);
        glUniformMatrix4fv(po->mvp, 1, GL_FALSE, VP);
    }
    glUniform4f(po->sink, cam.pos.x, cam.pos.y, cam.pos.z, range);
    bind(&g_all);
    for (int i = 0; i < nvis && visd[i] < range; i++) draw_range(W.chunk[vis[i]].r[S_DETAIL]);

    // ---- 2. ground paint, then shadows. Both lie exactly in the terrain's triangles; a small depth bias
    // settles the tie. The stencil makes overlapping shadows darken a pixel only once.
    glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(0.0f, -8.0f);
    use(pf, VPd, fogd, NO_SINK);
    for (int pass = 0; pass < 2; pass++) {
        int b = pass ? S_SHADOW_FAR : S_DECAL_FAR;
        if (pass) {
            if (W.env.shadow <= 0) break;
            glEnable(GL_STENCIL_TEST); glStencilFunc(GL_NOTEQUAL, 1, 1); glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        }
        for (int i = 0; i < nvis; i++) {
            const Chunk *C = &W.chunk[vis[i]];
            if (!cwhole[vis[i]]) draw_range(C->r[b + clod[vis[i]]]);
            if (visd[i] < nearr) draw_range(C->r[b + 2]);
        }
        for (int s = 0; s < NS * NS; s++)
            if (whole[s]) draw_range(pass ? W.super[s].shadow : W.super[s].decal);
    }
    if (state == S_FLY && !perf_on && W.env.shadow > 0) {   // drone shadow: strong height cue close to a surface
        const float *sun = W.env.sun;
        V3 n;
        float h = sim.pos.y - shadow_surface(sim.pos.x, sim.pos.y, sim.pos.z, &n);
        float sx = sim.pos.x - sun[0] / sun[1] * h, sz = sim.pos.z - sun[2] / sun[1] * h;
        float sy = shadow_surface(sx, sim.pos.y, sz, &n);
        if (fabsf(sim.pos.y - sy - h) > 0.05f) {            // the shadow lands on another level: once more from there
            h = sim.pos.y - sy;
            sx = sim.pos.x - sun[0] / sun[1] * h; sz = sim.pos.z - sun[2] / sun[1] * h;
            sy = shadow_surface(sx, sim.pos.y, sz, &n);
        }
        float r = sim.P.arm * 2.2f + h * 0.01f;
        V3 t1 = v3norm(v3cross(n, v3(0, 0, 1))), t2 = v3cross(n, t1), c = v3(sx, sy, sz);
        int al = (int)(130 * clampf(1.0f - h / 40.0f, 0, 1));
        mesh_reset(&dyn);
        for (int i = 0; i < 10 && al > 0; i++) {
            float a0 = 0.62832f * i, a1 = 0.62832f * (i + 1);
            mesh_tri(&dyn, c, v3add(c, v3add(v3mul(t1, cosf(a0) * r), v3mul(t2, sinf(a0) * r))), v3add(c, v3add(v3mul(t1, cosf(a1) * r), v3mul(t2, sinf(a1) * r))), 0x101418, al);
        }
        draw_dyn(&dyn);
    }
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_POLYGON_OFFSET_FILL);

    // ---- 3. the sky, at the far plane: only where nothing was drawn
    glDepthRangef(1.0f, 1.0f); glDepthFunc(GL_LEQUAL);
    use(&pr[P_DAY], VPs, 0, NO_SINK);
    draw_mesh(&g_sky);                           // (blending is on: the sun's glow is translucent)
    glDepthRangef(0.0f, 1.0f); glDepthFunc(GL_LESS);

    // ---- 4. cut-outs near the camera (fences, foliage cards)
    glDisable(GL_BLEND); glDepthMask(GL_TRUE);
    use(pc, VP, fogd, range);
    bind(&g_all);
    for (int i = 0; i < nvis && visd[i] < range; i++) draw_range(W.chunk[vis[i]].r[S_CUTOUT]);

    // ---- 5. water, then the other translucent things
    glEnable(GL_BLEND); glDepthMask(GL_FALSE);
    use(pf, VP, fogd, NO_SINK);
    for (int i = nvis - 1; i >= 0; i--) draw_range(W.chunk[vis[i]].r[S_WATER]);
    if (show_drone) {
        mesh_reset(&dyn);
        for (int m = 0; m < 4; m++) {            // prop discs
            float cx = (m & 1 ? -1 : 1) * sim.P.arm, cz = (m & 2 ? 1 : -1) * sim.P.arm, y = 0.028f * sim.P.arm / 0.0795f, r = sim.P.prop_r;
            int al = sim.n[m] > 0.02f ? 70 + (int)(60 * clampf(sim.n[m], 0, 1)) : 0;
            for (int i = 0; i < 12 && al; i++) {
                float a0 = 0.5236f * i, a1 = 0.5236f * (i + 1);
                mesh_tri(&dyn, v3(cx, y, cz), v3(cx + cosf(a0) * r, y, cz + sinf(a0) * r), v3(cx + cosf(a1) * r, y, cz + sinf(a1) * r), 0xd8dde4, al);
            }
        }
        glUniformMatrix4fv(pf->mvp, 1, GL_FALSE, MVP);
        draw_dyn(&dyn);
    }
    if (state == S_FLY && cur_track >= 0 && gate_i < gate_total && phase != PH_DONE) {
        mesh_reset(&dyn);
        float pulse = 0.5f + 0.5f * sinf(game_t * 7.0f);
        if (gate_i + 1 < gate_total) highlight(seq_gate(gate_i + 1), 0xffd040, 22, 90);
        highlight(seq_gate(gate_i), 0x40ff80, 45 + (int)(40 * pulse), 230);
        use(&pr[P_DAY], VP, fogd, NO_SINK);      // the markers glow: never darkened by the night shader
        draw_dyn(&dyn);
    }
    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
}

// Performance sweep (--perf): looks around from a grid of points over the whole map and reports the most
// expensive views. Times are render + glFinish, without the screen swap.
static void perf_run(void) {
    typedef struct { float ms; int tris, calls; float x, y, z, yaw, pitch; } PV;
    PV worst[5];
    memset(worst, 0, sizeof worst);
    PV maxt = {0}, maxc = {0};
    double sum = 0;
    int n = 0, over = 0;
    Uint64 freq = SDL_GetPerformanceFrequency();
    perf_on = 1;
    state = S_MENU;
    for (int hi = 0; hi < 3; hi++)
        for (int zi = 0; zi < 9; zi++)
            for (int xi = 0; xi < 9; xi++)
                for (int yi = 0; yi < 8; yi++) {
                    float x = (xi - 4) * W.half * 0.235f, z = (zi - 4) * W.half * 0.235f;
                    float y = world_ground(&W, x, z, 0) + (hi == 0 ? 2.5f : hi == 1 ? 25.0f : 120.0f);
                    float yaw = yi * 45.0f, pitch = hi == 0 ? 2.0f : hi == 1 ? -8.0f : -25.0f;
                    Quat q = q_mul(q_axis(v3(0, 1, 0), yaw * DEG), q_axis(v3(1, 0, 0), pitch * DEG));
                    cam.pos = v3(x, y, z);
                    cam.r = q_rot(q, v3(1, 0, 0)); cam.u = q_rot(q, v3(0, 1, 0)); cam.b = q_rot(q, v3(0, 0, 1));
                    cam.fovh = fov_h(140);
                    float best_ms = 1e9f;
                    for (int k = 0; k < 3; k++) {
                        Uint64 t0 = SDL_GetPerformanceCounter();
                        target_3d();
                        render_world(0);
                        target_screen();
                        glFinish();
                        float ms = (float)(SDL_GetPerformanceCounter() - t0) * 1000.0f / (float)freq;
                        if (ms < best_ms) best_ms = ms;
                    }
                    PV v = { best_ms, st_tris, st_calls, x, y, z, yaw, pitch };
                    sum += best_ms; n++;
                    if (best_ms > 11.0f) over++;
                    if (v.tris > maxt.tris) maxt = v;
                    if (v.calls > maxc.calls) maxc = v;
                    for (int k = 0; k < 5; k++)
                        if (v.ms > worst[k].ms) { memmove(&worst[k + 1], &worst[k], sizeof(PV) * (4 - k)); worst[k] = v; break; }
                    if ((n & 63) == 0) present();
                }
    fprintf(stderr, "perf %s: %d views at 140 deg, average %.2f ms, %d over 11 ms\n", W.map->name, n, sum / n, over);
    for (int k = 0; k < 5; k++)
        fprintf(stderr, "  slowest %d: %.2f ms, %d triangles, %d calls at cam:%.0f,%.0f,%.0f,%.0f,%.0f\n", k + 1, worst[k].ms, worst[k].tris, worst[k].calls,
                worst[k].x, worst[k].y, worst[k].z, worst[k].yaw, worst[k].pitch);
    fprintf(stderr, "  most triangles: %d (%.2f ms, %d calls) at cam:%.0f,%.0f,%.0f,%.0f,%.0f\n", maxt.tris, maxt.ms, maxt.calls, maxt.x, maxt.y, maxt.z, maxt.yaw, maxt.pitch);
    fprintf(stderr, "  most draw calls: %d (%.2f ms, %d triangles) at cam:%.0f,%.0f,%.0f,%.0f,%.0f\n", maxc.calls, maxc.ms, maxc.tris, maxc.x, maxc.y, maxc.z, maxc.yaw, maxc.pitch);
}

// ============================================================================ HUD while flying
static void fmt_time(char *b, int n, float t) { snprintf(b, n, "%d:%05.2f", (int)(t / 60), fmodf(t, 60)); }
static void stick_box(float x, float y, float sx, float sy) {
    const float S = 44;
    h_rect(x, y, S, S, RGBA(0, 0, 0, 90));
    h_frame(x, y, S, S, 1, RGBA(255, 255, 255, 150));
    h_rect(x + S / 2, y + 4, 1, S - 8, RGBA(255, 255, 255, 60)); h_rect(x + 4, y + S / 2, S - 8, 1, RGBA(255, 255, 255, 60));
    float px = x + S / 2 + sx * (S / 2 - 4), py = y + S / 2 - sy * (S / 2 - 4);
    h_rect(px - 3, py - 3, 6, 6, YELLOW);
}
static void video_noise(void) {                  // analog FPV static: snow, dropped lines, a grey wash
    float k = sig_noise * sig_noise;
    if (k <= 0.004f || cam_mode != 0) return;
    if (k > 0.5f) h_rect(0, 0, SW, SH, RGBA(120, 120, 125, (int)(clampf((k - 0.5f) * 2, 0, 1) * 235)));
    int n = (int)(k * 260);
    for (int i = 0; i < n; i++) {
        float y = (float)(rand() % SH), h = 1 + rand() % 3, x = (float)(rand() % SW), wd = 20 + rand() % (int)(60 + 520 * k);
        int g = 140 + rand() % 116;
        h_rect(x - wd * 0.5f, y, wd, h, RGBA(g, g, g, 60 + (int)(150 * k)));
    }
    if (k > 0.2f && rand() % 4 == 0) { float y = (float)(rand() % SH); h_rect(0, y, SW, 6 + rand() % 30, RGBA(0, 0, 0, 120)); }   // a torn band
}
static void hud_fly(void) {
    int osd = cfg[C_OSD];
    video_noise();
    char b[64];
    float spd = v3len(sim.vel) * 3.6f;
    float roll, pitch;
    sim_euler(&sim, &roll, &pitch, 0);
    if (osd >= 1 && cam_mode == 0) {             // crosshair
        h_rect(SW / 2 - 9, SH / 2 - 1, 6, 2, RGBA(255, 255, 255, 190)); h_rect(SW / 2 + 3, SH / 2 - 1, 6, 2, RGBA(255, 255, 255, 190));
        h_rect(SW / 2 - 1, SH / 2 - 1, 2, 2, RGBA(255, 255, 255, 220));
    }
    if (osd >= 2 && cam_mode == 0) {             // artificial horizon = the real horizon as the camera sees it
        float nx = cam.r.y, ny = cam.u.y, nl = sqrtf(nx * nx + ny * ny);
        if (nl > 0.36f) {
            float fpx = (SW * 0.5f) / tanf(cam.fovh * 0.5f), d = cam.b.y / nl * fpx;
            nx /= nl; ny /= nl;
            float cx = SW / 2 + nx * d, cy = SH / 2 - ny * d;
            for (int s = -1; s <= 1; s += 2)
                h_line(cx + s * ny * 40, cy + s * nx * 40, cx + s * ny * 120, cy + s * nx * 120, 2, RGBA(255, 255, 255, 150));
        }
    }
    if (osd >= 1) {
        float vc = sim.volt / sim.P.cells;
        unsigned bc = vc < 3.4f ? RED : vc < 3.6f ? YELLOW : WHITE;
        h_textf(10, 8, 1, 1, bc, 0, "%4.1fV", sim.volt);
        if (osd >= 2) {
            h_textf(10, 32, 0, 1, bc, 0, "%.2fV/cell", vc);
            h_textf(10, 48, 0, 1, WHITE, 0, "%4.0fmAh %3.0fA", sim.mah, sim.amps);
            if (!sim.infinite_batt && sim.soc < 0.15f && fmodf(game_t, 1.0f) < 0.6f) h_text(SW / 2, 96, 1, 1, RED, 1, "LAND NOW");
        }
        h_textf(SW - 10, SH - 62, 1, 1, WHITE, 2, "%3.0f km/h", spd);
        h_textf(SW - 10, SH - 36, 1, 1, WHITE, 2, "%5.1f m", sim.agl - sim.P.radius);
        // throttle bar
        h_rect(12, SH - 132, 12, 104, RGBA(0, 0, 0, 100));
        h_frame(12, SH - 132, 12, 104, 1, RGBA(255, 255, 255, 170));
        h_rect(14, SH - 30 - 100 * sim.rc.thr, 8, 100 * sim.rc.thr, sim.armed ? GREEN : GREY);
        h_textf(30, SH - 46, 0, 1, WHITE, 0, "THR %3.0f%%", sim.rc.thr * 100);
        if (osd >= 2) {
            h_textf(30, SH - 30, 0, 1, GREY, 0, "%s  %s", sim.angle_mode ? "ANGLE" : "ACRO", sim.armed ? "ARMED" : "DISARMED");
            if (!video_mode) h_textf(SW - 10, SH - 84, 0, 1, GREY, 2, "tilt %d  %.0f fps %.1f ms", cfg[C_TILT], fps_now, st_ms_max);
        }
    }
    if (cfg[C_STICKS] && osd >= 1) {
        stick_box(SW / 2 - 52, SH - 56, stick_disp[0], stick_disp[1]);
        stick_box(SW / 2 + 8, SH - 56, stick_disp[2], stick_disp[3]);
    }
    if (cur_track >= 0) {
        const Track *t = act;
        fmt_time(b, sizeof b, race_t);
        h_text(SW / 2, 8, 1, 1, phase == PH_DONE ? GREEN : WHITE, 1, b);
        int done = gate_i < gate_total ? gate_i : gate_total;
        h_textf(SW - 10, 8, 1, 1, WHITE, 2, "GATE %d/%d", done, gate_total);
        if (t->laps > 1) { int lap = (gate_i - t->loop) / t->n + 1; if (lap < 1) lap = 1; if (lap > t->laps) lap = t->laps; h_textf(SW - 10, 32, 0, 1, WHITE, 2, "LAP %d/%d", lap, t->laps); }
        if (BEST > 0) { fmt_time(b, sizeof b, BEST); h_textf(SW - 10, 48, 0, 1, GREY, 2, "BEST %s", b); }
        // pointer to the next gate
        if (gate_i < gate_total && phase != PH_DONE) {
            V3 c;
            gate_axes(seq_gate(gate_i), &c, 0, 0);
            V3 d = v3sub(c, cam.pos);
            float x = v3dot(d, cam.r), y = v3dot(d, cam.u), z = -v3dot(d, cam.b), fpx = (SW * 0.5f) / tanf(cam.fovh * 0.5f);
            float sx = SW / 2 + x / (z > 0.1f ? z : 0.1f) * fpx, sy = SH / 2 - y / (z > 0.1f ? z : 0.1f) * fpx;
            if (z > 0.5f && sx > 30 && sx < SW - 30 && sy > 30 && sy < SH - 30) {
                if (v3len(d) > 12) h_textf(sx, sy - 34, 0, 1, GREEN, 1, "%.0fm", v3len(d));
            } else {
                float l = sqrtf(x * x + y * y);
                float ux = l > 1e-3f ? x / l : 1, uy = l > 1e-3f ? -y / l : 0;
                float px = SW / 2 + ux * 190, py = SH / 2 + uy * 150;
                h_tri(px + ux * 18, py + uy * 18, px - uy * 11 - ux * 6, py + ux * 11 - uy * 6, px + uy * 11 - ux * 6, py - ux * 11 - uy * 6, GREEN);
            }
        }
    } else if (osd >= 2) {
        fmt_time(b, sizeof b, fly_t);
        h_text(SW / 2, 8, 0, 1, WHITE, 1, b);
    }
    // centre messages
    box_begin();
    if (phase == PH_READY) {
        h_text(SW / 2, 150, 1, 2, YELLOW, 1, cur_track >= 0 ? "A: START" : "A: ARM");
        if (cur_level >= 0) { h_textf(SW / 2, 204, 1, 1, WHITE, 1, "LEVEL %d  %s", cur_level + 1, act->name); h_text(SW / 2, 234, 0, 1, CYAN, 1, act->desc); }
        else if (cur_track >= 0) h_text(SW / 2, 204, 1, 1, WHITE, 1, act->name);
        else h_textf(SW / 2, 204, 0, 1, WHITE, 1, "%s  -  %s", SPAWNS[spawn_i].name, sim.P.name);
        h_text(SW / 2, SH - 108, 0, 1, WHITE, 1, "X camera   Y reset   L2 disarm   START menu");
    } else if (phase == PH_COUNT) {
        h_textf(SW / 2, 138, 3, 1, YELLOW, 1, "%d", (int)ceilf(count_t));
    } else if (phase == PH_CRASH) {
        h_text(SW / 2, 150, 1, 2, RED, 1, "CRASHED");
        h_text(SW / 2, 204, 1, 1, WHITE, 1, cur_track >= 0 && last_gate >= 0 ? "A: back to last gate   Y: restart" : "A: reset");
    } else if (phase == PH_DONE) {
        fmt_time(b, sizeof b, race_t);
        h_text(SW / 2, 120, 1, 2, GREEN, 1, "FINISH");
        h_text(SW / 2, 172, 1, 2, WHITE, 1, b);
        if (new_best_t > 0) h_text(SW / 2, 226, 1, 1, YELLOW, 1, "NEW BEST TIME!");
        else if (BEST > 0) { fmt_time(b, sizeof b, BEST); h_textf(SW / 2, 226, 1, 1, GREY, 1, "best %s", b); }
        if (cur_level >= 0 && cur_level + 1 < nlv) h_text(SW / 2, 258, 1, 1, WHITE, 1, "A: next level   Y: again   START: menu");
        else if (cur_level >= 0) h_text(SW / 2, 258, 1, 1, YELLOW, 1, "ALL LEVELS DONE!   Y: again   START: menu");
        else h_text(SW / 2, 258, 1, 1, WHITE, 1, "Y: again   START: menu");
    } else if (!sim.armed && phase == PH_FLY) {
        h_text(SW / 2, 150, 1, 1, YELLOW, 1, "DISARMED  -  A: arm");
    } else if (phase == PH_FLY && cfg[C_THR_MODE] == 0 && !thr_latch && !shot_mode) {
        h_text(SW / 2, 150, 1, 1, YELLOW, 1, "ARMED  -  push the throttle up to take off");
    } else if (phase == PH_FLY && cfg[C_THR_MODE] == 1 && !thr_latch && !shot_mode) {
        h_text(SW / 2, 150, 1, 1, YELLOW, 1, "ARMED  -  pull the throttle down, then fly");
    }
    if (msg_t > 0) h_text(SW / 2, 96, 1, 2, YELLOW, 1, msg);
    box_end();
}

// ============================================================================ menus
static void panel(float x, float y, float w, float h) {
    h_rect(x, y, w, h, RGBA(10, 14, 24, 205));
    h_frame(x, y, w, h, 2, RGBA(120, 210, 255, 160));
}
static void menu_row(float x, float y, float w, int sel, const char *left, const char *right) {
    if (sel) h_rect(x, y - 3, w, 30, RGBA(255, 200, 60, 235));
    unsigned c = sel ? RGBA(20, 20, 30, 255) : WHITE;
    h_text_raw(x + 12, y, 1, 1, c, left);
    if (right) h_text_raw(x + w - 12 - text_w(right, 1, 1), y, 1, 1, c, right);
}
static const char *PAUSE_ITEMS[] = {"Resume", "Restart", "Spawn point", "Settings", "Main menu"};
static void draw_menu(void) {
    char b[96];
    h_text(SW / 2, 22, 1, 3, WHITE, 1, "FPV SIM");
    h_text(SW / 2, 96, 0, 1, CYAN, 1, "real quad physics  -  acro flying for handhelds");
    panel(70, 122, 500, 250);
    const float x = 80, w = 480;
    const Track *lt = nlv ? &MAPS[LV[level_sel].map]->levels[LV[level_sel].idx] : 0;
    if (lt) snprintf(b, sizeof b, "< %d. %s >", level_sel + 1, lt->name); else snprintf(b, sizeof b, "-");
    menu_row(x, 134, w, menu_sel == 0, "Levels", b);
    snprintf(b, sizeof b, "< %s >", MAPS[free_map]->name);
    menu_row(x, 168, w, menu_sel == 1, "Free flight", b);
    if (nrc) snprintf(b, sizeof b, "< %s: %s >", MAPS[RC[race_sel].map]->name, MAPS[RC[race_sel].map]->tracks[RC[race_sel].idx].name);
    menu_row(x, 202, w, menu_sel == 2, "Race", nrc ? b : "-");
    snprintf(b, sizeof b, "< %s >", QUAD_PRESETS[cfg[C_QUAD]].name);
    menu_row(x, 236, w, menu_sel == 3, "Drone", b);
    menu_row(x, 270, w, menu_sel == 4, "Settings", 0);
    menu_row(x, 304, w, menu_sel == 5, "Controls", 0);
    menu_row(x, 338, w, menu_sel == 6, "Quit", 0);
    if (menu_sel == 0 && lt) {
        // the level's description: on two lines when it is wider than the screen
        char d[300];
        snprintf(d, sizeof d, "%s  -  %s", MAPS[LV[level_sel].map]->name, lt->desc);
        int ys = 404, n = (int)strlen(d), cut = -1;
        if (text_w(d, 0, 1) > box_sw - 16)
            for (int i = 0; i < n; i++) if (d[i] == ' ' && (cut < 0 || abs(i - n / 2) < abs(cut - n / 2))) cut = i;
        if (cut > 0) {
            d[cut] = 0;
            h_text(SW / 2, 378, 0, 1, WHITE, 1, d); h_text(SW / 2, 396, 0, 1, WHITE, 1, d + cut + 1);
            ys = 418;
        } else h_text(SW / 2, 384, 0, 1, WHITE, 1, d);
        if (level_sel >= unlocked) h_textf(SW / 2, ys, 0, 1, RED, 1, "locked: finish level %d first", unlocked);
        else if (lvbest[level_sel] > 0) { fmt_time(b, sizeof b, lvbest[level_sel]); h_textf(SW / 2, ys, 0, 1, YELLOW, 1, "done  -  best time %s   (%d of %d open)", b, unlocked, nlv); }
        else h_textf(SW / 2, ys, 0, 1, GREY, 1, "not done yet   (%d of %d open)", unlocked, nlv);
    } else if (menu_sel == 2 && nrc) {
        h_text(SW / 2, 384, 0, 1, WHITE, 1, MAPS[RC[race_sel].map]->tracks[RC[race_sel].idx].desc);
        float bt = rbest[RC[race_sel].map & 7][RC[race_sel].idx & 7];
        if (bt > 0) { fmt_time(b, sizeof b, bt); h_textf(SW / 2, 404, 0, 1, YELLOW, 1, "best time %s", b); }
        else h_text(SW / 2, 404, 0, 1, GREY, 1, "no time yet");
    } else if (menu_sel == 3) {
        const QuadParams *P = &QUAD_PRESETS[cfg[C_QUAD]];
        h_textf(SW / 2, 384, 0, 1, WHITE, 1, "%.0f g   %dS   thrust/weight %.1f", P->mass * 1000, P->cells, 4 * P->thrust_max / (P->mass * 9.81f));
    } else if (menu_sel == 1) h_text(SW / 2, 384, 0, 1, WHITE, 1, "Fly anywhere. Pause menu: spawn points.");
    h_text(SW / 2, SH - 26, 0, 1, GREY, 1, "D-pad move/change    A select    Select+Start quit");
}
static void draw_settings(void) {
    h_text(SW / 2, 14, 1, 2, WHITE, 1, "SETTINGS");
    panel(40, 70, 560, 352);
    const int rows = 11, n = C_COUNT + 1;
    if (set_sel < set_top) set_top = set_sel;
    if (set_sel >= set_top + rows) set_top = set_sel - rows + 1;
    for (int i = set_top; i < n && i < set_top + rows; i++) {
        float y = 80 + (i - set_top) * 31;
        if (i < C_COUNT) { char b[64]; snprintf(b, sizeof b, "< %s >", cfg_text(i)); menu_row(50, y, 540, i == set_sel, CD[i].label, b); }
        else menu_row(50, y, 540, i == set_sel, "Reset everything to defaults", "A");
    }
    if (set_top > 0) h_text(SW - 52, 74, 0, 1, CYAN, 1, "^");
    if (set_top + rows < n) h_text(SW - 52, 404, 0, 1, CYAN, 1, "v");
    const char *tip = "";
    switch (set_sel) {
    case C_MODE: tip = "Acro is how real FPV quads fly. Angle levels itself (beginner)."; break;
    case C_YAW_TURN: tip = "Level: yaw turns flat around the vertical, even when tilted. Body: real Betaflight acro."; break;
    case C_RP_CENTER: case C_Y_CENTER: tip = "How fast it turns for small stick movements."; break;
    case C_RP_MAX: case C_Y_MAX: tip = "Turn rate at full stick (flips and rolls)."; break;
    case C_RP_EXPO: case C_Y_EXPO: tip = "Higher = softer around the centre (Betaflight 'Actual' rates)."; break;
    case C_TILT: tip = "Camera up-tilt. More tilt = faster cruising, but less climb."; break;
    case C_THR_MODE: tip = "Centre = hover suits spring sticks. Full range: centre is 50%."; break;
    case C_STICK_MODE: tip = "Mode 2: left = throttle/yaw, right = pitch/roll."; break;
    case C_SQUARE: tip = "Round stick reaches full roll + pitch together (not the throttle stick)."; break;
    case C_BATT: tip = "Realistic: the pack sags and drains (about 3-6 minutes)."; break;
    case C_CRASH: tip = "Off: the quad just bounces off things."; break;
    case C_WASH: tip = "Wobble when you drop straight down into your own prop wash."; break;
    case C_RES: tip = "Lower draws the world with fewer pixels: smoother on big screens."; break;
    default: break;
    }
    h_text(SW / 2, 430, 0, 1, CYAN, 1, tip);
    h_text(SW / 2, SH - 26, 0, 1, GREY, 1, "Up/Down choose    Left/Right change    B back");
}
static void draw_help(void) {
    static const char *L[] = {
        "LEFT STICK    throttle (up/down)   yaw (left/right)",
        "RIGHT STICK   pitch (up/down)      roll (left/right)",
        "",
        "A        arm / start / respawn after a crash",
        "Y        reset (in a race: back to the last gate)",
        "X        switch camera (FPV / chase)",
        "Camera tilt: in Settings (more = faster cruising)",
        "L2       disarm (motors off)",
        "START    pause menu          SELECT+START  quit",
        "",
        "Throttle: stick centre holds a hover. Push up to climb,",
        "pull down to drop. Tilt forward with the right stick and",
        "add throttle to fly. Let go of the right stick: in ACRO it",
        "keeps its angle, you level it yourself. New to this? Pick",
        "Flight mode = Angle in Settings first.",
    };
    h_text(SW / 2, 14, 1, 2, WHITE, 1, "CONTROLS");
    panel(10, 70, 620, 360);
    for (unsigned i = 0; i < sizeof(L) / sizeof(L[0]); i++) h_text_raw(26, 84 + i * 22, 0, 1.25f, i < 9 ? WHITE : CYAN, L[i]);
    h_text(SW / 2, SH - 26, 0, 1, GREY, 1, "B back");
}
static void draw_pause(void) {
    h_text(SW / 2, 70, 1, 2, WHITE, 1, "PAUSED");
    panel(140, 140, 360, 190);
    for (int i = 0; i < 5; i++) {
        char b[48] = "";
        if (i == 2) snprintf(b, sizeof b, cur_track < 0 ? "< %s >" : "-", SPAWNS[spawn_i].name);
        menu_row(150, 154 + i * 34, 340, pause_sel == i, PAUSE_ITEMS[i], i == 2 ? b : 0);
    }
    h_text(SW / 2, SH - 26, 0, 1, GREY, 1, "A select    B / START resume");
}

// ============================================================================ buttons
static void cfg_change(int i, int dir) {
    int v = cfg[i] + dir * CD[i].step;
    if (CD[i].opts || i == C_QUAD) { if (v > CD[i].max) v = CD[i].min; if (v < CD[i].min) v = CD[i].max; }
    cfg[i] = (int)clampf((float)v, (float)CD[i].min, (float)CD[i].max);
    cfg_dirty = 1;
    if (i == C_RES) res_update();
    if (i == C_QUAD) { set_quad(); if (state == S_FLY || settings_from_pause) restart(); }
    else apply_cfg();
}
static void tick(void) { beep(1200, 1200, 0.025f, 0.12f, 0); }
static void on_button(int b) {
    if (held[B_SELECT] && held[B_START]) { running = 0; return; }
    if (state == S_MENU) {
        if (b == B_UP) { menu_sel = (menu_sel + 6) % 7; tick(); }
        else if (b == B_DOWN) { menu_sel = (menu_sel + 1) % 7; tick(); }
        else if (b == B_LEFT || b == B_RIGHT) {
            int d = b == B_RIGHT ? 1 : -1;
            if (menu_sel == 0 && nlv) { level_sel = (level_sel + d + nlv) % nlv; tick(); }
            if (menu_sel == 1) { free_map = (free_map + d + MAP_COUNT) % MAP_COUNT; tick(); }
            if (menu_sel == 2 && nrc) { race_sel = (race_sel + d + nrc) % nrc; tick(); }
            if (menu_sel == 3) { cfg_change(C_QUAD, d); tick(); }
        } else if (b == B_A || b == B_START) {
            if (menu_sel == 0) { if (level_sel < unlocked) start_level(level_sel); else beep(220, 180, 0.15f, 0.3f, 0); }
            else if (menu_sel == 1) { load_map(free_map); start_flight(-1); }
            else if (menu_sel == 2 && nrc) { load_map(RC[race_sel].map); start_flight(RC[race_sel].idx); }
            else if (menu_sel == 3) { cfg_change(C_QUAD, 1); tick(); }
            else if (menu_sel == 4) { state = S_SETTINGS; settings_from_pause = 0; }
            else if (menu_sel == 5) state = S_HELP;
            else if (menu_sel == 6) running = 0;
        }
    } else if (state == S_SETTINGS) {
        int n = C_COUNT + 1;
        if (b == B_UP) { set_sel = (set_sel + n - 1) % n; tick(); }
        else if (b == B_DOWN) { set_sel = (set_sel + 1) % n; tick(); }
        else if (b == B_L1) set_sel = set_sel > 5 ? set_sel - 5 : 0;
        else if (b == B_R1) set_sel = set_sel + 5 < n ? set_sel + 5 : n - 1;
        else if ((b == B_LEFT || b == B_RIGHT || b == B_A) && set_sel < C_COUNT) { cfg_change(set_sel, b == B_LEFT ? -1 : 1); tick(); }
        else if (b == B_A && set_sel == C_COUNT) {
            int q = cfg[C_QUAD];
            cfg_defaults();
            res_update();
            for (int a = 0; a < 4; a++) ext[a][0] = ext[a][1] = 0.85f;
            if (q != cfg[C_QUAD]) { set_quad(); if (settings_from_pause) restart(); } else apply_cfg();
            cfg_dirty = 1; tick();
        } else if (b == B_B || b == B_START) { cfg_save(); state = settings_from_pause ? S_FLY : S_MENU; }
    } else if (state == S_HELP) {
        if (b == B_B || b == B_A || b == B_START) state = S_MENU;
    } else if (state == S_FLY && paused) {
        if (b == B_UP) { pause_sel = (pause_sel + 4) % 5; tick(); }
        else if (b == B_DOWN) { pause_sel = (pause_sel + 1) % 5; tick(); }
        else if ((b == B_LEFT || b == B_RIGHT) && pause_sel == 2 && cur_track < 0) {
            spawn_i = (spawn_i + (b == B_RIGHT ? 1 : SPAWN_COUNT - 1)) % SPAWN_COUNT; restart(); tick();
        } else if (b == B_B || b == B_START) paused = 0;
        else if (b == B_A) {
            if (pause_sel == 0) paused = 0;
            else if (pause_sel == 1) { restart(); paused = 0; }
            else if (pause_sel == 2 && cur_track < 0) { spawn_i = (spawn_i + 1) % SPAWN_COUNT; restart(); tick(); }
            else if (pause_sel == 3) { state = S_SETTINGS; settings_from_pause = 1; }
            else if (pause_sel == 4) { state = S_MENU; paused = 0; sim.armed = 0; for (int m = 0; m < 4; m++) au_in.n[m] = 0; if (cfg_dirty) cfg_save(); }
        }
    } else if (state == S_FLY) {
        if (b == B_START) { paused = 1; pause_sel = 0; for (int m = 0; m < 4; m++) au_in.n[m] = 0; au_in.speed = 0; }
        else if (b == B_X) cam_mode = !cam_mode;
        else if (b == B_L2) { if (phase == PH_FLY) sim.armed = 0; }
        else if (b == B_Y) { if (cur_track >= 0 && phase == PH_FLY && last_gate >= 0) respawn(); else restart(); }
        else if (b == B_A) {
            if (phase == PH_READY) {
                if (cur_track >= 0) { phase = PH_COUNT; count_t = 3.0f; }
                else { phase = PH_FLY; sim.armed = 1; beep(700, 1000, 0.1f, 0.25f, 0); }
            } else if (phase == PH_CRASH) respawn();
            else if (phase == PH_DONE && cur_level >= 0 && cur_level + 1 < nlv) { level_sel = cur_level + 1; start_level(cur_level + 1); }
            else if (phase == PH_FLY && !sim.armed && !sim.crashed) { sim.armed = 1; thr_latch = 0; beep(700, 1000, 0.1f, 0.25f, 0); }
        }
    }
}

// ============================================================================ frame
static void on_signal(int sig) { (void)sig; running = 0; }
static void save_bmp(const char *path) {
    const int SW = RW, SH = RH;                  // (the screen in pixels, not the HUD canvas)
    unsigned char *px = malloc(SW * SH * 4);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fb_scr);
    glReadPixels(0, 0, SW, SH, GL_RGBA, GL_UNSIGNED_BYTE, px);
    FILE *f = fopen(path, "wb");
    if (f) {
        unsigned char h[54] = {'B', 'M'};
        int stride = (SW * 3 + 3) & ~3;
        unsigned sz = 54 + stride * SH;
        h[2] = sz; h[3] = sz >> 8; h[4] = sz >> 16; h[5] = sz >> 24; h[10] = 54; h[14] = 40;
        h[18] = SW & 255; h[19] = SW >> 8; h[22] = SH & 255; h[23] = SH >> 8; h[26] = 1; h[28] = 24;
        fwrite(h, 1, 54, f);
        unsigned char *row = calloc(stride, 1);
        for (int y = 0; y < SH; y++) {
            for (int x = 0; x < SW; x++) { const unsigned char *p = px + (y * SW + x) * 4; row[x * 3] = p[2]; row[x * 3 + 1] = p[1]; row[x * 3 + 2] = p[0]; }
            fwrite(row, 1, stride, f);
        }
        free(row);
        fclose(f);
    }
    free(px);
}
static void video_update(float dt);
static void frame(float dt) {
    static float shot_cam[6] = {0, 0, 0, 0, 0, 90}; static int shot_cam_on;      // cam:x,y,z,yaw,pitch[,fov]
    // poster:x,z,h,yaw,pitch,roll,dist,az,el,fov,lead,streaks,title - store art: the drone (h m above the ground, nose
    // pitched down by pitch, banked by roll) seen from dist m away (az: around from behind, el: up), the view aimed
    // lead m ahead of it; streaks = number of wind streaks; title 1 = the game's name on top
    static float pp[13]; static int poster_on;
    if (shot_mode && !poster_on && !strncmp(shot_scene, "poster:", 7)) {
        pp[6] = 1.2f; pp[9] = 60; pp[11] = 60;
        sscanf(shot_scene + 7, "%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f", &pp[0], &pp[1], &pp[2], &pp[3], &pp[4], &pp[5], &pp[6], &pp[7], &pp[8], &pp[9], &pp[10], &pp[11], &pp[12]);
        poster_on = 1;
    }
    if (shot_mode && !shot_cam_on && !strncmp(shot_scene, "cam:", 4)) { sscanf(shot_scene + 4, "%f,%f,%f,%f,%f,%f", &shot_cam[0], &shot_cam[1], &shot_cam[2], &shot_cam[3], &shot_cam[4], &shot_cam[5]); shot_cam_on = 1; }
    cam.fovh = fov_h((float)cfg[C_FOV]);
    int show_drone = 0;
    if (state == S_FLY) {
        if (video_mode) video_update(dt); else update_fly(dt);
        if (cam_mode == 0) {
            Quat qc = q_mul(sim.q, q_axis(v3(1, 0, 0), cfg[C_TILT] * DEG));
            float ck = sim.P.arm / 0.0795f;
            cam.pos = v3add(sim.pos, q_rot(sim.q, v3(0, 0.025f * ck, -0.045f * ck)));
            { float g = world_ground(&W, cam.pos.x, cam.pos.z, 0) + 0.03f; if (cam.pos.y < g) cam.pos.y = g; }
            cam.r = q_rot(qc, v3(1, 0, 0)); cam.u = q_rot(qc, v3(0, 1, 0)); cam.b = q_rot(qc, v3(0, 0, 1));
        } else {
            V3 f = q_rot(sim.q, v3(0, 0, -1));
            float fl = sqrtf(f.x * f.x + f.z * f.z);
            V3 fh = fl > 0.2f ? v3(f.x / fl, 0, f.z / fl) : v3norm(v3sub(v3(sim.pos.x, 0, sim.pos.z), v3(chase_pos.x, 0, chase_pos.z)));
            float dist = 1.2f + sim.P.arm * 14;
            V3 want = v3add(sim.pos, v3(-fh.x * dist, dist * 0.35f, -fh.z * dist));
            float k = 1.0f - expf(-dt * 6.0f);
            chase_pos = v3add(chase_pos, v3mul(v3sub(want, chase_pos), paused ? 0 : k));
            { float g = world_ground(&W, chase_pos.x, chase_pos.z, 0) + 0.15f; if (chase_pos.y < g) chase_pos.y = g; }
            cam_look(&cam, chase_pos, sim.pos);
            cam.fovh = fov_h(70);
            show_drone = 1;
        }
    } else {                                     // menus: slow orbit over the field
        game_t += dt;
        float a = game_t * 0.07f;
        float ox = SPAWNS[0].x + 40, oz = SPAWNS[0].z - 60, oy = gy(&W, ox, oz);
        cam_look(&cam, v3(ox + cosf(a) * 130, oy + 38 + 10 * sinf(a * 1.7f), oz + sinf(a) * 130), v3(ox, oy + 6, oz));
        cam.fovh = fov_h(80);
    }
    if (poster_on && state == S_FLY) {
        Quat qy = q_axis(v3(0, 1, 0), pp[3] * DEG);
        sim.q = q_mul(q_mul(qy, q_axis(v3(1, 0, 0), -pp[4] * DEG)), q_axis(v3(0, 0, 1), -pp[5] * DEG));
        sim.pos = v3(pp[0], gy(&W, pp[0], pp[1]) + pp[2], pp[1]);
        for (int k = 0; k < 4; k++) sim.n[k] = 0.8f;
        V3 fh = q_rot(qy, v3(0, 0, -1)), rh = q_rot(qy, v3(1, 0, 0));
        float az = pp[7] * DEG, el = pp[8] * DEG;
        V3 back = v3add(v3mul(fh, -cosf(az)), v3mul(rh, sinf(az)));
        V3 eye = v3add(sim.pos, v3add(v3mul(back, pp[6] * cosf(el)), v3(0, pp[6] * sinf(el), 0)));
        cam_look(&cam, eye, v3add(sim.pos, v3mul(fh, pp[10])));
        cam.fovh = fov_h(pp[9]);
        show_drone = 1;
    }
    if (shot_cam_on) {
        Quat q = q_mul(q_axis(v3(0, 1, 0), shot_cam[3] * DEG), q_axis(v3(1, 0, 0), shot_cam[4] * DEG));
        cam.pos = v3(shot_cam[0], shot_cam[1], shot_cam[2]);
        cam.r = q_rot(q, v3(1, 0, 0)); cam.u = q_rot(q, v3(0, 1, 0)); cam.b = q_rot(q, v3(0, 0, 1));
        cam.fovh = fov_h(shot_cam[5]);
    }
    target_3d();
    render_world(show_drone);
    target_screen();
    if (poster_on) {                             // wind streaks flowing past the drone, and the title
        float fpx = (SW * 0.5f) / tanf(cam.fovh * 0.5f);
        V3 v = q_rot(q_axis(v3(0, 1, 0), pp[3] * DEG), v3(0, -0.09f, -1));   // the way it flies: level, a little down
        v = v3norm(v);
        unsigned s = 12345;
#define RND() ((s = s * 1103515245u + 12345u) >> 8 & 0xffff) / 65535.0f
        for (int i = 0; i < (int)pp[11]; i++) {
            float rx = RND(), ry = RND(), rz = RND();      // around the drone in its flight frame, mostly ahead of the camera
            V3 vr = v3norm(v3cross(v, v3(0, 1, 0))), vu = v3cross(vr, v);
            V3 a = v3add(sim.pos, v3add(v3mul(v, -1.0f + 7.0f * rz), v3add(v3mul(vr, (rx - 0.5f) * 6), v3mul(vu, (ry - 0.5f) * 4))));
            float len = 2.0f + 4 * RND();
            V3 b = v3sub(a, v3mul(v, len));
            float p[2][3]; V3 e[2] = {a, b};
            for (int k = 0; k < 2; k++) {
                V3 rel = v3sub(e[k], cam.pos);
                float z = -v3dot(rel, cam.b);
                p[k][0] = SW * 0.5f + v3dot(rel, cam.r) / fmaxf(z, 0.05f) * fpx;
                p[k][1] = SH * 0.5f - v3dot(rel, cam.u) / fmaxf(z, 0.05f) * fpx;
                p[k][2] = z;
            }
            if (p[0][2] < 0.3f || p[1][2] < 0.3f) continue;
            float dd = v3len(v3sub(a, sim.pos));
            if (dd < 0.45f) continue;                 // not through the drone itself
            int al = (int)(90 + 110 * RND());
            float w = clampf(5.0f / p[0][2], 1.0f, 4.0f);
            for (int k = 0; k < 6; k++) {          // fading tail
                float t0 = k / 6.0f, t1 = (k + 1) / 6.0f;
                h_line(p[0][0] + (p[1][0] - p[0][0]) * t0, p[0][1] + (p[1][1] - p[0][1]) * t0,
                       p[0][0] + (p[1][0] - p[0][0]) * t1, p[0][1] + (p[1][1] - p[0][1]) * t1, w, RGBA(255, 255, 255, al * (6 - k) / 6));
            }
        }
#undef RND
        if (pp[12] > 0) {
            h_text(SW / 2, 24, 2, 1.3f, WHITE, 1, "FPV DRONE SIM");
        }
    }
    if (!shot_cam_on && !poster_on) {
        if (state == S_FLY) hud_fly();
        if (state == S_FLY && paused) h_rect(0, 0, SW, SH, RGBA(0, 0, 0, 110));
        box_begin();
        if (state == S_FLY) { if (paused) draw_pause(); }
        else if (state == S_MENU) draw_menu();
        else if (state == S_SETTINGS) draw_settings();
        else draw_help();
        box_end();
    }
    h_flush();
}

#include "video.h"

int main(int argc, char **argv) {
    int perf = 0, start_map = 0, test_w = 0, test_h = 0;
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--perf")) perf = 1;
        else if (!strcmp(argv[i], "--map") && i + 1 < argc) start_map = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--video") && i + 2 < argc) { video_mode = 1; video_script = argv[i + 1]; video_out = argv[i + 2]; i += 2; }
        else if (!strcmp(argv[i], "--res") && i + 1 < argc) { if (sscanf(argv[++i], "%dx%d", &test_w, &test_h) != 2) test_w = test_h = 0; }
        else if (!strcmp(argv[i], "--shot") && i + 3 < argc) { shot_mode = 1; shot_path = argv[i + 1]; shot_frames = atoi(argv[i + 2]); shot_scene = argv[i + 3]; i += 3; }
    signal(SIGTERM, on_signal); signal(SIGINT, on_signal);
    cfg_load();
    if (shot_mode || perf || video_mode) { cfg_defaults(); memset(lvbest, 0, sizeof lvbest); memset(rbest, 0, sizeof rbest); }
    fuzz_set(1);
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO) != 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); fuzz_set(0); return 1; }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_DisplayMode dm;
    int dw = 640, dh = 480;
    if (SDL_GetCurrentDisplayMode(0, &dm) == 0 && dm.w > 0 && dm.h > 0) { dw = dm.w; dh = dm.h; }
    // Some firmware has two EGL libraries and SDL's default pick is the one without the GPU driver (dArkOS:
    // libEGL.so.1 is libglvnd, libEGL.so is Mali). If the default fails, try the other names.
    static const char *const GLLIB[][2] = { {0, 0}, {"libEGL.so", "libGLESv2.so"}, {"libmali.so", "libmali.so"}, {"libMali.so", "libMali.so"} };
    SDL_GLContext ctx = 0;
    int fixed = getenv("SDL_VIDEO_EGL_DRIVER") || getenv("SDL_VIDEO_GL_DRIVER");
    for (int t = 0; t < (fixed ? 1 : 4) && !ctx; t++) {
        if (GLLIB[t][0]) { setenv("SDL_VIDEO_EGL_DRIVER", GLLIB[t][0], 1); setenv("SDL_VIDEO_GL_DRIVER", GLLIB[t][1], 1); }
        win = SDL_CreateWindow("FPV Sim", 0, 0, dw, dh, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
        ctx = win ? SDL_GL_CreateContext(win) : 0;
        if (!ctx) {
            fprintf(stderr, "video%s%s: %s\n", GLLIB[t][0] ? " with " : "", GLLIB[t][0] ? GLLIB[t][0] : "", SDL_GetError());
            if (win) SDL_DestroyWindow(win);
            win = 0;
        }
    }
    if (!ctx) { SDL_Quit(); fuzz_set(0); return 1; }
    if (!gl_load()) { SDL_Quit(); fuzz_set(0); return 1; }
    SDL_GL_SetSwapInterval(1);
    SDL_ShowCursor(0);
    SDL_GL_GetDrawableSize(win, &dw, &dh);
    win_w = dw; win_h = dh;
    if (test_w || test_h) {
        test_w &= ~1; test_h &= ~1;              // even sizes (the video encoder needs them)
        if (test_w < 160 || test_h < 120 || test_w > 4096 || test_h > 4096) { fprintf(stderr, "--res %dx%d ignored\n", test_w, test_h); test_w = test_h = 0; }
    }
    if (test_w) screen_setup(test_w, test_h); else screen_setup(dw, dh);
    fprintf(stderr, "screen %dx%d (HUD canvas %dx%d)%s\n", RW, RH, SW, SH, test_w ? ", offscreen test" : "");
    if (!gl_init()) { SDL_Quit(); fuzz_set(0); return 1; }
    if (test_w) { fb_make(&fb_scr, rb_scr, RW, RH); if (!fb_scr) { SDL_Quit(); fuzz_set(0); return 1; } }
    res_update();
    if (fb_3d) fprintf(stderr, "world drawn at %dx%d\n", W3, H3);
    if (SDL_NumJoysticks() > 0) pad_open(0);
    audio_init();

    Uint64 tb = SDL_GetPerformanceCounter();
    lists();
    if (shot_mode && shot_scene[0] == 'm' && shot_scene[1] >= '0' && shot_scene[1] <= '9' && shot_scene[2] == ':') { start_map = shot_scene[1] - '0'; shot_scene += 3; }
    if (start_map < 0 || start_map >= MAP_COUNT) start_map = 0;
    set_quad();
    load_map(start_map);
    free_map = start_map;
    if (unlocked > nlv) unlocked = nlv;
    level_sel = unlocked - 1 < nlv - 1 ? unlocked - 1 : nlv - 1;
    if (level_sel < 0) level_sel = 0;
    upload(&g_gates, &W.gates, GL_STATIC_DRAW);
    fprintf(stderr, "world %s: %d boxes, %d triangles, %d vertices, built in %.2f s\n", W.map->name, W.nbox, W.tris, W.all.n,
            (double)(SDL_GetPerformanceCounter() - tb) / (double)SDL_GetPerformanceFrequency());
    { GLint sb = 0; glGetIntegerv(GL_STENCIL_BITS, &sb); if (!sb) fprintf(stderr, "no stencil buffer: overlapping shadows will look darker\n"); }
    if (perf) { perf_run(); running = 0; }
    if (video_mode) { video_run(video_script, video_out); running = 0; }

    if (shot_mode) {
        if (!strcmp(shot_scene, "settings")) state = S_SETTINGS;
        else if (!strcmp(shot_scene, "help")) state = S_HELP;
        else if (!strcmp(shot_scene, "free")) { start_flight(-1); on_button(B_A); }
        else if (!strcmp(shot_scene, "chase")) { start_flight(-1); on_button(B_A); cam_mode = 1; }
        else if (!strncmp(shot_scene, "poster:", 7)) { start_flight(-1); paused = 1; }
        else if (!strncmp(shot_scene, "race", 4)) { start_flight(atoi(shot_scene + 4) % TRACK_COUNT); on_button(B_A); count_t = 0.05f; }
        else if (!strncmp(shot_scene, "level", 5)) { start_level(atoi(shot_scene + 5) - 1); on_button(B_A); count_t = 0.05f; }
        else if (!strcmp(shot_scene, "pause")) { start_flight(-1); paused = 1; }
    }

    Uint64 freq = SDL_GetPerformanceFrequency(), last = SDL_GetPerformanceCounter();
    float rep_t[4] = {0, 0, 0, 0}, fps_acc = 0;
    int frames = 0, fps_n = 0;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = 0;
            else if (!pad && e.type == SDL_JOYBUTTONDOWN && e.jbutton.button < B_N) { held[e.jbutton.button] = 1; on_button(e.jbutton.button); }
            else if (!pad && e.type == SDL_JOYBUTTONUP && e.jbutton.button < B_N) held[e.jbutton.button] = 0;
            else if (pad && (e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_CONTROLLERBUTTONUP)) {
                int b = pad_button(e.cbutton.button);
                if (b >= 0) { held[b] = e.type == SDL_CONTROLLERBUTTONDOWN; if (held[b]) on_button(b); }
            } else if (pad && e.type == SDL_CONTROLLERAXISMOTION &&
                       (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT)) {
                int b = e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? B_L2 : B_R2;   // analog triggers act as buttons
                if (!held[b] && e.caxis.value > 16000) { held[b] = 1; on_button(b); }
                else if (held[b] && e.caxis.value < 8000) held[b] = 0;
            }
            else if (e.type == SDL_JOYDEVICEREMOVED && joy && e.jdevice.which == SDL_JoystickInstanceID(joy)) {
                if (pad) SDL_GameControllerClose(pad); else SDL_JoystickClose(joy);
                pad = 0; joy = 0;
                memset(held, 0, sizeof held);
                if (SDL_NumJoysticks() > 0) pad_open(0);
            }
            else if (e.type == SDL_JOYDEVICEADDED && !joy) pad_open(e.jdevice.which);
        }
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last) / (float)freq;
        last = now;
        if (dt > 0.05f) dt = 0.05f;
        if (shot_mode) dt = 1.0f / 78.0f;
        fps_acc += dt; fps_n++;
        if (fps_acc >= 0.5f) { fps_now = fps_n / fps_acc; fps_acc = 0; fps_n = 0; }
        if (new_best_t > 0 && phase != PH_DONE) new_best_t = 0;
        // D-pad auto-repeat in menus
        if (state != S_FLY || paused)
            for (int d = 0; d < 4; d++) {
                int b = B_UP + d;
                if (!held[b]) { rep_t[d] = 0; continue; }
                rep_t[d] += dt;
                if (rep_t[d] > 0.38f) { rep_t[d] -= 0.07f; on_button(b); }
            }
        read_axes();
        Uint64 t0 = SDL_GetPerformanceCounter();
        frame(dt);
        glFinish();
        st_ms = (float)(SDL_GetPerformanceCounter() - t0) * 1000.0f / (float)freq;
        static float ms_hold, ms_t;
        if (st_ms > ms_hold) ms_hold = st_ms;
        ms_t += dt;
        if (ms_t >= 0.5f) { st_ms_max = ms_hold; ms_hold = 0; ms_t = 0; }
        if (shot_mode && ++frames >= shot_frames) {
            save_bmp(shot_path); running = 0;
            fprintf(stderr, "shot %s: %d triangles, %d draw calls, %.2f ms\n", shot_scene, st_tris, st_calls, st_ms);
        }
        present();
    }
    if (near_lost) fprintf(stderr, "warning: %d collision boxes did not fit the near list\n", near_lost);
    if (shot_mode) fprintf(stderr, "near boxes: at most %d of %d\n", near_peak, NEAR_MAX);
    if (cfg_dirty && !shot_mode && !perf) cfg_save();
    if (adev) SDL_CloseAudioDevice(adev);
    fuzz_set(0);
    SDL_Quit();
    return 0;
}
