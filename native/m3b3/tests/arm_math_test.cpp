/* Host test of the VR hands: the module's own sense.inc and ik.inc, built against a stand-in for the parts of vr.inc
 * they use and a stand-in game (its memory, a player skeleton, a gun). Run by run_arm_math_test.sh. */
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <malloc.h>
extern "C" __declspec(dllimport) void *__stdcall VirtualAlloc(void *, size_t, unsigned long, unsigned long);
static void *big(size_t n) { return VirtualAlloc((void *)0x200000000ull, n, 0x3000, 0x40); }
static int mprotect(void *, size_t, int) { return 0; }
#else
#include <sys/mman.h>
static void *big(size_t n)
{
    void *p = mmap((void *)0x200000000ull, n, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    return p == MAP_FAILED ? nullptr : p;
}
#endif

/* ---- what vr.inc, menu.inc and the console give them ---- */
static uint64_t g_now = 1000000000ull; /* tsc = ns here */
static uint64_t tsc() { return g_now; }
#define TSC_NS(a, b) ((b) - (a))
#define NS_TO_TSC(x) (x)
#define VIVR_DIR "/data/vivr/"
#define VR_LOG "vr"
static void flog(const char *, const char *f, ...) { if (getenv("V")) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); } }
#define dlog flog
static bool sw_on(const char *) { return false; }
static uintptr_t GAME_BASE = 0;
#define VR_VA_PLAYER_PED 0x0dbf8000ull
#define VR_CAM_TIME_MS (GAME_BASE + 0x0e6b5d30ull)
#define VR_RENDER_AHEAD_US 20000ull
#define VR_HANDS_SLOT_WORDS 32u
#define VR_SAY_DIST_M 1.0f
#define VR_PANEL_HALF_W 0.4f
#define VR_PANEL_Y 0.0f
#define VR_PANEL_H 700
#define VR_PANEL_W 900
#define VR_AIM_SENSE 8
struct vr_pose { float pos[3], quat[4]; };
struct sense_aim_snap
{
    uint64_t t; bool ok[2]; bool two_handed;
    float c[2][3], hf[2][3], aim_dir[3], vel[2][3], head_vy, pt[2][3], qt[2][4], aim_trk[3];
    bool menu_hit; float menu_v, menu_dist;
};
static vr_pose g_head = {{0, 1.6f, 0}, {0, 0, 0, 1}};
static bool vr_head_published(vr_pose *o) { *o = g_head; return true; }
static void vr_quat_matrix(const float q[4], float m[9])
{
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    m[0] = 1 - 2 * (y * y + z * z), m[1] = 2 * (x * y - w * z), m[2] = 2 * (x * z + w * y);
    m[3] = 2 * (x * y + w * z), m[4] = 1 - 2 * (x * x + z * z), m[5] = 2 * (y * z - w * x);
    m[6] = 2 * (x * z - w * y), m[7] = 2 * (y * z + w * x), m[8] = 1 - 2 * (x * x + y * y);
}
static bool g_seated = false;
static int g_kind = -1;
static bool vr_seated() { return g_seated; }
static uint64_t vr_vehicle() { return 1; }
static int hotas_kind(uint64_t) { return g_kind; }
static bool vr_active() { return true; }
static volatile bool g_vr_head_on = true, g_vr_head_direct = false, g_vr_paused = false, g_vr_cf_flying = false,
                     g_vr_view_fp = true, g_vr_pos_reref = false, g_vr_ik_on = true, g_vr_ik_active = false, g_vr_ik_seat = true;
static volatile uint32_t g_sense_wheel_hands = 0;
static volatile int g_vr_aim_mode = VR_AIM_SENSE;
static float g_vr_ipd_mm = 63, g_vr_snap_deg = 30, g_vr_6dof_ref[3] = {0, 1.6f, 0}, g_vr_head_y = 1.6f;
static uint64_t g_vr_aim_until = 0, g_vr_snap_req_tsc = 0, g_vr_ik_applied = 0, g_vr_ik_skel_miss = 0, g_vr_ik_slot_miss = 0,
                g_vr_ik_dh_calls = 0, g_vr_ik_dh2_calls = 0, g_vr_ik_ped_hits = 0, g_vr_ik_wpn_hits = 0;
static int g_vr_snap_req = 0;
static volatile uint32_t g_hap_sense_milli = 0;
static volatile bool g_hap_audio_hooked = true;
extern "C" {
int32_t sceUserServiceGetForegroundUser(int32_t *u) { *u = 1; return 0; }
int32_t scePadOpen(int32_t, int32_t t, int32_t, const void *) { return t; }
int32_t scePadGetHandle(int32_t, int32_t t, int32_t) { return t; }
int32_t scePadSetVibration(int32_t, const void *) { return 0; }
uint64_t sceKernelGetProcessTime() { return g_now / 1000; }
}
static uint8_t g_pad[2][0x68];
extern "C" int32_t scePadVrControllerReadState(int32_t h, void *d) { memcpy(d, g_pad[h == 4], 0x68); return 0; }
struct vr_pose2 { float pos[3], quat[4]; };
static vr_pose g_hand[2];
static int trk_reg(int, int) { return 0; }
static int trk_res(void *p, uint8_t *r)
{
    int32_t h;
    memcpy(&h, (uint8_t *)p + 4, 4);
    const uint32_t one = 1;
    memcpy(r + 4, &one, 4);
    memcpy(r + 0x60, g_hand[h == 4].pos, 12);
    memcpy(r + 0x70, g_hand[h == 4].quat, 16);
    return 0;
}
static struct { int (*trk_register)(int, int); int (*trk_result)(void *, uint8_t *); } g_vr = {trk_reg, trk_res};

#include "../sense.inc"
#include "../ik.inc"

static int g_fail = 0;
#define CHECK(c, ...) do { if (!(c)) { g_fail++; printf("FAIL %d: %s | ", __LINE__, #c); printf(__VA_ARGS__); puts(""); } } while (0)
static void yaw(float a, float q[4]) { q[0] = q[2] = 0, q[1] = sinf(a / 2), q[3] = cosf(a / 2); }
static float dist(const float *a, const float *b) { float d = 0; for (int i = 0; i < 3; i++) d += (a[i] - b[i]) * (a[i] - b[i]); return sqrtf(d); }
static float g_c[2][3]; /* the hands in the head's axes */
static void place()
{ for (int k = 0; k < 2; k++) { float w[3]; sense_qrot(g_head.quat, g_c[k], w); for (int i = 0; i < 3; i++) g_hand[k].pos[i] = g_head.pos[i] + w[i]; } }
struct press { uint32_t seen, last; int l2r1; };
/* one refresh: the VR thread's tick and eye pair, the game's pad read */
static uint32_t step(press *p = nullptr)
{
    g_now += 11111111ull;
    uint32_t w[32];
    sense_tick();
    sense_hands_fill(w, g_head, sceKernelGetProcessTime() + VR_RENDER_AHEAD_US);
    uint8_t d[0x80] = {};
    d[4] = d[5] = d[6] = d[7] = 128;
    sense_apply(0, d, false);
    uint32_t b;
    memcpy(&b, d, 4);
    if (p)
        p->seen |= b, p->last = b, p->l2r1 += (b & SB_L2) && (b & SB_R1) && d[8] == 255;
    return b;
}
static void rest()
{
    memset(g_pad, 0, sizeof(g_pad));
    for (int k = 0; k < 2; k++)
        g_pad[k][4] = g_pad[k][5] = 128, g_pad[k][0x40] = 1, yaw(0, g_hand[k].quat);
    g_head = {{0, 1.6f, 0}, {0, 0, 0, 1}};
    g_vr_head_y = 1.6f;
    g_seated = false, g_kind = -1;
    const float r[2][3] = {{-0.2f, -0.35f, -0.25f}, {0.2f, -0.35f, -0.25f}};
    memcpy(g_c, r, sizeof(r));
    place();
    for (int i = 0; i < 600; i++) step();
}
static void btn(int k, uint32_t b) { memcpy(g_pad[k], &b, 4); }
/* hand k from where it is by (x, y, z) in n refreshes */
static void sweep(int k, float x, float y, float z, int n, press *p)
{
    const float a[3] = {g_c[k][0], g_c[k][1], g_c[k][2]};
    for (int i = 1; i <= n; i++)
        g_c[k][0] = a[0] + x * i / n, g_c[k][1] = a[1] + y * i / n, g_c[k][2] = a[2] + z * i / n, place(), step(p);
}

static void gestures()
{
    rest();
    press p = {};
    for (int i = 0; i < 90; i++) step(&p);
    CHECK(p.seen == 0, "at rest pressed %#x", p.seen);
    sweep(1, 0, 0.1f, -0.40f, 14, &p); /* 2.6 m/s */
    for (int i = 0; i < 30; i++) step(&p);
    CHECK(p.seen == SB_SQUARE, "a straight right pressed %#x", p.seen);
    rest(), p = {};
    int held = 0;
    sweep(0, 0, 0.1f, -0.42f, 8, &p); /* 4.9 m/s */
    for (int i = 0; i < 60; i++) held += (step(&p) & SB_SQUARE) != 0;
    CHECK(p.seen == SB_SQUARE && held > 28, "a hard left: %#x, held %d more refreshes", p.seen, held);
    /* the head snaps 100 degrees aside in 0.17 s, the hands still */
    rest(), p = {};
    float at[2][3];
    memcpy(at[0], g_hand[0].pos, 12), memcpy(at[1], g_hand[1].pos, 12);
    for (int i = 1; i <= 15; i++) yaw(1.75f * i / 15, g_head.quat), step(&p);
    for (int i = 0; i < 20; i++) step(&p);
    CHECK(dist(at[0], g_hand[0].pos) == 0, "hands moved");
    CHECK(p.seen == 0, "a look aside pressed %#x", p.seen);
    /* the whole body steps forward at 2.5 m/s */
    rest(), p = {};
    for (int i = 0; i < 20; i++) g_head.pos[2] -= 0.028f, place(), step(&p);
    CHECK(p.seen == 0, "a lunge of the body pressed %#x", p.seen);
    /* running: arms pumped, stick forward */
    rest(), p = {};
    sweep(0, 0, 0, -0.05f, 20, &p), sweep(1, 0, 0, -0.05f, 20, &p);
    g_pad[0][5] = 0;
    for (int i = 0; i < 90; i++)
    {
        const float a = sinf(i * 0.21f) * 0.12f;
        g_c[0][2] = -0.3f + a, g_c[1][2] = -0.3f - a, g_c[0][1] = -0.35f - a, g_c[1][1] = -0.35f + a, place(), step(&p);
    }
    CHECK(p.seen == SB_L3, "running pressed %#x", p.seen);
    /* both hands thrown up */
    rest(), p = {};
    for (int i = 0; i < 12; i++) g_c[0][1] += 0.03f, g_c[1][1] += 0.03f, place(), step(&p);
    for (int i = 0; i < 20; i++) step(&p);
    CHECK((p.seen & SB_CROSS) && !(p.seen & SB_CIRCLE), "a jump pressed %#x", p.seen);
    /* crouching for real */
    rest(), p = {};
    for (int i = 0; i < 60; i++) g_head.pos[1] = 1.6f - 0.4f * i / 60, g_vr_head_y = g_head.pos[1], place(), step(&p);
    CHECK(p.seen == SB_CIRCLE, "a crouch pressed %#x", p.seen);
    /* the magazine from the belt to the gun: R1 with L2 held, never a crouch, and let go after */
    rest(), p = {};
    g_c[0][0] = -0.2f, g_c[0][1] = -0.5f, g_c[0][2] = -0.05f, place();
    for (int i = 0; i < 20; i++) step(&p);
    btn(0, SB_L1), step(&p), btn(0, 0);
    p = {};
    for (int i = 0; i < 40; i++)
        for (int c = 0; c < 3; c++) { g_c[0][c] += (g_c[1][c] - g_c[0][c]) * 0.08f; if (c == 2) place(), step(&p); }
    for (int i = 0; i < 60; i++) step(&p);
    CHECK(p.l2r1 > 5 && !(p.seen & SB_CIRCLE) && p.last == 0, "a reload: %#x, L2 + R1 %d, then %#x", p.seen, p.l2r1, p.last);
    /* car: head down = duck, not the handbrake */
    rest(), p = {};
    g_seated = true, g_kind = 0, g_head.pos[1] = 1.3f, g_vr_head_y = 1.3f, place();
    for (int i = 0; i < 30; i++) step(&p);
    CHECK(p.seen == SB_CIRCLE, "a duck in a car pressed %#x", p.seen);
}

/* ---- the skeleton: ped at the origin, facing +y; T pose-ish arms, GTA-like bones, a mirrored left hand ---- */
enum { ROOT, LUA, LFA, LH, LPH, LK1, LK2, LK4, RUA, RFA, RH, RPH, RK1, RK2, RK4, RTW, NB };
static const int16_t PAR[NB] = {-1, 0, LUA, LFA, LH, LH, LH, LH, 0, RUA, RFA, RH, RH, RH, RH, RFA};
static const uint32_t HASH[NB] = {1, IK_BONE_L_UPPERARM, IK_BONE_L_FOREARM, IK_BONE_L_HAND, IK_BONE_L_PH, IK_BONE_L_INDEX,
                                  IK_BONE_L_MIDDLE, IK_BONE_L_PINKY, IK_BONE_R_UPPERARM, IK_BONE_R_FOREARM, IK_BONE_R_HAND,
                                  IK_BONE_R_PH, IK_BONE_R_INDEX, IK_BONE_R_MIDDLE, IK_BONE_R_PINKY, 2};
static uint8_t fake_find(uintptr_t, uint32_t h, int32_t *o) { for (int i = 0; i < NB; i++) if (HASH[i] == h) return *o = i, 1; return 0; }
static uint8_t *g_mem;
static ik_xform *g_loc, *g_obj, g_loc0[NB];
static uintptr_t g_ped, g_gun;
static float g_drawn2[16];
static uint64_t dh_orig(void *, void *, uint64_t, void *, uint64_t, uint64_t) { return 7; }
static float g_drawn[16];
static uint64_t gun_orig(void *, void *e, uint64_t, void *, uint64_t, uint64_t) { memcpy((uintptr_t)e == g_gun ? g_drawn : g_drawn2, (uint8_t *)e + 0x40, 64); return 9; }
static void animate()
{
    memcpy(g_loc, g_loc0, sizeof(g_loc0));
    for (int b = 0; b < NB; b++)
    {
        if (PAR[b] < 0) { g_obj[b] = g_loc[b]; continue; }
        const ik_xform &p = g_obj[PAR[b]];
        ik_qmul(p.quat, g_loc[b].quat, g_obj[b].quat);
        float r[3];
        ik_qrot(p.quat, g_loc[b].pos, r);
        for (int i = 0; i < 3; i++) g_obj[b].pos[i] = p.pos[i] + r[i], g_obj[b].scale[i] = 1;
    }
    /* the fingers' object poses are not there yet when the arms are solved (v34 on the console: "knuckles 0") */
    static const int KN[6] = {LK1, LK2, LK4, RK1, RK2, RK4};
    for (int b : KN) for (float &v : g_obj[b].pos) v = 0;
    /* the gun: glued to the palm, its barrel (+x) 12 degrees off the fingers */
    float q[4], m[3][3], ax[4] = {0, 0, sinf(0.1f), cosf(0.1f)};
    ik_qmul(g_obj[RPH].quat, ax, q);
    for (int a = 0; a < 3; a++) { const float e[3] = {(float)(a == 0), (float)(a == 1), (float)(a == 2)}; ik_qrot(q, e, m[a]); }
    float *g = (float *)(g_gun + 0x40), *pm = (float *)(g_ped + 0x40), at[3];
    for (int a = 0; a < 3; a++)
        for (int c = 0; c < 3; c++) g[a * 4 + c] = m[a][0] * pm[c] + m[a][1] * pm[4 + c] + m[a][2] * pm[8 + c];
    ik_obj_to_world(pm, g_obj[RPH].pos, at);
    memcpy(g + 12, at, 12);
}
static void set(int b, float x, float y, float z, const float *q = nullptr)
{ const float I[4] = {0, 0, 0, 1}; g_loc0[b] = {}; g_loc0[b].pos[0] = x, g_loc0[b].pos[1] = y, g_loc0[b].pos[2] = z;
  memcpy(g_loc0[b].quat, q ? q : I, 16); for (int i = 0; i < 3; i++) g_loc0[b].scale[i] = 1; }
static bool g_flat = false; /* the knuckles as the console has them when the arms are solved: on one point along x */
static void world(float w)
{
    if (!g_mem)
        g_mem = (uint8_t *)big(0xf000000);
    if (!g_mem) { puts("no memory at a game-like address"); exit(2); }
    GAME_BASE = (uintptr_t)g_mem;
    uint8_t *j = g_mem + 0x015ed4b0; /* the game's bone lookup: jmp fake_find */
    const uint64_t f = (uint64_t)(uintptr_t)&fake_find;
    j[0] = 0x48, j[1] = 0xb8, memcpy(j + 2, &f, 8), j[10] = 0xff, j[11] = 0xe0;
    g_ped = GAME_BASE + 0x1000, g_gun = GAME_BASE + 0x2000;
    const uintptr_t ext = GAME_BASE + 0x3000, skel = GAME_BASE + 0x4000, buf = GAME_BASE + 0x8000;
    *(uint64_t *)(GAME_BASE + VR_VA_PLAYER_PED) = g_ped;
    *(uint64_t *)(g_ped + 0xf0) = ext, *(uint64_t *)(ext + 0x10) = skel;
    *(uint64_t *)skel = buf, *(uint64_t *)(skel + 8) = g_ped + 0x40;
    *(int32_t *)(skel + 0x14) = 1, *(uint32_t *)(skel + 0x1d4) = NB, *(uint32_t *)(skel + 0x1d8) = NB;
    *(uint8_t *)(g_gun + 0x30) = 4;
    g_loc = (ik_xform *)(buf + 0x30), g_obj = g_loc + NB;
    int16_t *b2s = (int16_t *)(g_obj + NB);
    for (int i = 0; i < NB; i++) b2s[i] = i, b2s[NB + i] = PAR[i];
    float *m = (float *)(g_ped + 0x40);
    const float M[16] = {cosf(w), sinf(w), 0, 0, -sinf(w), cosf(w), 0, 0, 0, 0, 1, 0, 1200, -800, 30, 1};
    memcpy(m, M, 64);
    /* arms hang forward: bones' own x runs down the arm; the hands carry an arbitrary twist */
    float fwd[4] = {0, 0, sinf(0.6f), cosf(0.6f)}, bend[4] = {0, 0, sinf(0.3f), cosf(0.3f)}, tw[4] = {sinf(0.7f), 0, 0, cosf(0.7f)},
          lt[4] = {sinf(-0.5f), 0, 0, cosf(-0.5f)};
    set(ROOT, 0, 0, 0);
    for (int s = 0; s < 2; s++)
    {
        const int o = s ? RUA : LUA;
        set(o, s ? 0.18f : -0.18f, 0, 0.5f, fwd), set(o + 1, 0.29f, 0, 0, bend), set(o + 2, 0.26f, 0, 0, s ? tw : lt);
        set(o + 3, 0.09f, 0, -0.02f); /* toward the palm on both */
        set(o + 4, 0.09f, 0.03f, 0), set(o + 5, 0.095f, 0.005f, 0), set(o + 6, 0.08f, -0.04f, 0);
        if (!s) for (int k = 4; k < 7; k++) g_loc0[o + k].pos[1] *= -1; /* mirrored */
        if (g_flat) set(o + 4, 0.061f, 0, 0), set(o + 5, 0.06f, 0, 0), set(o + 6, 0.059f, 0, 0);
    }
    set(RTW, 0.13f, 0, 0);
}
static void camera(const vr_pose &h, float f[16])
{ /* the eyes 22 cm over the shoulders, turned as the head in the ped's frame */
    const float *m = (const float *)(g_ped + 0x40), eye[3] = {0, 0.04f, 0.72f};
    const float ax[3][3] = {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}};
    memset(f, 0, 64);
    for (int a = 0; a < 3; a++)
    {
        float t[3];
        ik_qrot(h.quat, ax[a], t);
        const float o[3] = {t[0], -t[2], t[1]};
        for (int c = 0; c < 3; c++) f[a * 4 + c] = o[0] * m[c] + o[1] * m[4 + c] + o[2] * m[8 + c];
    }
    ik_obj_to_world(m, eye, f + 12);
}
static void arms(float body)
{
    rest();
    world(body);
    memset(&g_ik_c, 0, sizeof(g_ik_c));
    g_ik_dh_orig = (uint64_t)(uintptr_t)&dh_orig;
    for (uint64_t &o : g_ik_obj_orig) o = (uint64_t)(uintptr_t)&gun_orig;
    float worst_pos = 0, worst_gun = 1, worst_up = 1, worst_len = 0, worst_loc = 0, worst_knuck = 1, worst_thumb = 1;
    for (int n = 0; n < 200; n++)
    {
        const float a = n * 0.13f;
        g_head = {{0.1f, 1.62f, -0.05f}, {}};
        yaw(0.5f * sinf(a), g_head.quat);
        const float c[2][3] = {{-0.18f + 0.05f * sinf(a), -0.28f, -0.32f + 0.06f * cosf(a)},
                               {0.16f + 0.06f * cosf(a), -0.24f + 0.05f * sinf(2 * a), -0.34f}};
        memcpy(g_c, c, sizeof(c));
        place();
        for (int k = 0; k < 2; k++)
        { /* pitched, yawed and rolled up to 40 degrees */
            float r[4] = {0, 0, sinf(0.35f * sinf(a)), cosf(0.35f * sinf(a))}, y[4], t[4], x[4] = {sinf(0.2f * cosf(a)), 0, 0, cosf(0.2f * cosf(a))};
            yaw(0.4f * sinf(1.7f * a), y);
            ik_qmul(y, x, t), ik_qmul(t, r, g_hand[k].quat);
        }
        for (int i = 0; i < 20; i++) step(); /* the ray settles (0.22 s: under IK_GRIP_NS) */
        *(uint32_t *)(uintptr_t)VR_CAM_TIME_MS += 22;
        animate();
        float f[16];
        camera(g_head, f);
        ik_cam_publish(f, g_head);
        /* gun first, ped second on odd frames: the order must not matter */
        if (n & 1) ik_obj_dh_hook<7>(nullptr, (void *)g_gun, 0, nullptr, 0, 0);
        const uint64_t rc = ik_ped_dh_hook(nullptr, (void *)g_ped, 0, nullptr, 0, 0);
        const ik_xform once = g_obj[RH];
        ik_ped_dh_hook(nullptr, (void *)g_ped, 0, nullptr, 0, 0); /* a second pass of the same frame */
        CHECK(rc == 7 && !memcmp(&once, &g_obj[RH], sizeof(once)), "frame %d: a second pass moved the arm", n);
        ik_obj_dh_hook<7>(nullptr, (void *)g_gun, 0, nullptr, 0, 0);
        { /* a silencer on it, its own object 40 cm down the barrel: still on the barrel once drawn */
            const uintptr_t sil = g_gun + 0x400;
            float *s = (float *)(sil + 0x40), *g = (float *)(g_gun + 0x40);
            *(uint8_t *)(sil + 0x30) = 4, memcpy(s, g, 64);
            for (int i = 0; i < 3; i++) s[12 + i] += 0.4f * g[i];
            ik_obj_dh_hook<7>(nullptr, (void *)sil, 0, nullptr, 0, 0);
            float want[3];
            for (int i = 0; i < 3; i++) want[i] = g_drawn[12 + i] + 0.4f * g_drawn[i];
            CHECK(dist(want, g_drawn2 + 12) < 0.002f, "frame %d: the silencer left the gun by %.1f mm", n, dist(want, g_drawn2 + 12) * 1000);
        }
        if (n < 2) continue; /* the grip is measured on the first */
        const float *m = (const float *)(g_ped + 0x40);
        for (int k = 0; k < 2; k++)
        {
            float palm[3], want[3];
            ik_obj_to_world(m, g_obj[k ? RPH : LPH].pos, palm);
            for (int i = 0; i < 3; i++) want[i] = f[12 + i] + c[k][0] * f[i] - c[k][2] * f[4 + i] + c[k][1] * f[8 + i];
            worst_pos = fmaxf(worst_pos, dist(palm, want));
            const int o = k ? RUA : LUA;
            worst_len = fmaxf(worst_len, fabsf(dist(g_obj[o].pos, g_obj[o + 1].pos) - 0.29f) + fabsf(dist(g_obj[o + 1].pos, g_obj[o + 2].pos) - 0.26f));
            float kn[3] = {g_obj[o + 5].pos[0] - g_obj[o + 2].pos[0], g_obj[o + 5].pos[1] - g_obj[o + 2].pos[1], g_obj[o + 5].pos[2] - g_obj[o + 2].pos[2]};
            ik_norm3(kn);
            if (!k)
            { /* the left fist along its own controller */
                float hc[4], hq[4], v[3], fw[3];
                const float F[3] = {0, -0.25881905f, -0.96592583f};
                ik_qconj(g_head.quat, hc), ik_qmul(hc, g_hand[0].quat, hq), ik_qrot(hq, F, v);
                for (int i = 0; i < 3; i++) fw[i] = v[0] * f[i] - v[2] * f[4 + i] + v[1] * f[8 + i];
                const float ob[3] = {ik_dot3(fw, m), ik_dot3(fw, m + 4), ik_dot3(fw, m + 8)};
                worst_knuck = fminf(worst_knuck, ik_dot3(ob, kn));
                /* and its thumb (-y of this left hand) toward the controller's top */
                const float U[3] = {0, 0.96592583f, -0.25881905f}, Y[3] = {0, -1, 0};
                float uw[3], th[3];
                ik_qrot(hq, U, v), ik_qrot(g_obj[LH].quat, Y, th);
                for (int i = 0; i < 3; i++) uw[i] = v[0] * f[i] - v[2] * f[4 + i] + v[1] * f[8 + i];
                const float uo[3] = {ik_dot3(uw, m), ik_dot3(uw, m + 4), ik_dot3(uw, m + 8)};
                worst_thumb = fminf(worst_thumb, ik_dot3(uo, th));
            }
        }
        for (int b = 1; b < NB; b++)
        { /* locals agree with the object transforms: the next reader sees one arm */
            float r[3], w[3];
            ik_qrot(g_obj[PAR[b]].quat, g_loc[b].pos, r);
            for (int i = 0; i < 3; i++) w[i] = g_obj[PAR[b]].pos[i] + r[i];
            worst_loc = fmaxf(worst_loc, dist(w, g_obj[b].pos));
        }
        sense_aim_snap sa;
        CHECK(sense_aim_get(&sa), "no aim");
        float hc[4], v[3], ray[3], up[3], u[3], hq[4];
        ik_qconj(g_head.quat, hc), ik_qrot(hc, sa.aim_trk, v);
        const float U[3] = {0, 0.96592583f, -0.25881905f};
        ik_qmul(hc, g_hand[1].quat, hq), ik_qrot(hq, U, u);
        for (int i = 0; i < 3; i++) ray[i] = v[0] * f[i] - v[2] * f[4 + i] + v[1] * f[8 + i], up[i] = u[0] * f[i] - u[2] * f[4 + i] + u[1] * f[8 + i];
        worst_gun = fminf(worst_gun, ik_dot3(ray, g_drawn));
        float top = 0;
        for (int r = 1; r < 3; r++) top = fmaxf(top, fabsf(ik_dot3(up, g_drawn + 4 * r)));
        worst_up = fminf(worst_up, top);
        float now[16];
        memcpy(now, (void *)(g_gun + 0x40), 64);
        animate();
        CHECK(!memcmp(now, (void *)(g_gun + 0x40), 64), "frame %d: the gun's own matrix was not put back", n);
    }
    CHECK(worst_pos < 0.004f, "palm off the controller by %.1f mm", worst_pos * 1000);
    CHECK(worst_gun > 0.9998f, "barrel off the ray by %.2f degrees", acosf(worst_gun) * 57.2958f);
    CHECK(worst_up > 0.999f, "gun rolled off the controller by %.2f degrees", acosf(worst_up) * 57.2958f);
    CHECK(worst_knuck > 0.999f, "left fist off its controller by %.2f degrees", acosf(worst_knuck) * 57.2958f);
    CHECK(worst_thumb > 0.99f, "left thumb off the controller's top by %.1f degrees", acosf(worst_thumb) * 57.2958f);
    CHECK(worst_len < 0.002f, "bones stretched %.1f mm", worst_len * 1000);
    CHECK(worst_loc < 0.001f, "locals and objects differ by %.1f mm", worst_loc * 1000);
    printf("arms, body turned %.0f: palm %.2f mm, barrel %.3f deg, roll %.2f deg, left fist %.2f deg, bones %.2f mm\n", body * 57.2958f, worst_pos * 1000,
           acosf(fminf(1, worst_gun)) * 57.2958f, acosf(fminf(1, worst_up)) * 57.2958f, acosf(fminf(1, worst_knuck)) * 57.2958f, worst_len * 1000);
}
static void solver()
{ /* any target at all: finite, bones whole, the shoulder within its reach, no jump between neighbours */
    ik_arm_pose in = {{0.18f, 0, 0.5f}, {0.2f, 0.1f, 0.23f}, {0.2f, 0.33f, 0.15f}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}};
    const float q[4] = {0, 0, 0, 1};
    srand(1);
    for (int i = 0; i < 200000; i++)
    {
        float t[3];
        for (float &x : t) x = (rand() / (float)RAND_MAX - 0.5f) * 3;
        ik_arm_pose o;
        if (!ik_arm_solve(in, i & 1, t, q, &o)) continue;
        const float l1 = dist(in.s, in.e), l2 = dist(in.e, in.w);
        CHECK(fabsf(dist(o.s, o.e) - l1) < 1e-3f && fabsf(dist(o.e, o.w) - l2) < 1e-3f && dist(o.s, in.s) <= IK_CLAV_REACH + 1e-4f,
              "target %.2f %.2f %.2f", t[0], t[1], t[2]);
        if (g_fail > 5) return;
    }
}
static void seat()
{ /* a car: a hand on the wheel is the game's, the other one the player's; the pedals do not aim, a grip off the wheel does */
    rest(), world(0), memset(&g_ik_c, 0, sizeof(g_ik_c));
    g_seated = true, g_kind = 0;
    const float c[2][3] = {{-0.15f, -0.25f, -0.35f}, {0.2f, -0.2f, -0.3f}};
    memcpy(g_c, c, sizeof(c)), place();
    g_vr_aim_until = 0;
    btn(0, SB_L1);
    for (int i = 0; i < 20; i++) step();
    CHECK(g_sense_wheel_hands == 1 && !g_vr_aim_until, "one hand on the wheel: %u, aim %d", (unsigned)g_sense_wheel_hands, g_vr_aim_until != 0);
    *(uint32_t *)(uintptr_t)VR_CAM_TIME_MS += 22;
    animate();
    const ik_xform l = g_obj[LH], r = g_obj[RH];
    float f[16];
    camera(g_head, f), ik_cam_publish(f, g_head);
    ik_ped_dh_hook(nullptr, (void *)g_ped, 0, nullptr, 0, 0);
    CHECK(!memcmp(&l, &g_obj[LH], sizeof(l)) && memcmp(&r, &g_obj[RH], sizeof(r)), "in a car: left kept %d, right moved %d",
          !memcmp(&l, &g_obj[LH], sizeof(l)), memcmp(&r, &g_obj[RH], sizeof(r)) != 0);
    btn(0, 0), btn(1, SB_R1), step();
    CHECK(g_sense_wheel_hands == 0 && g_vr_aim_until, "a shot from the car: wheel %u, aim %d", (unsigned)g_sense_wheel_hands, g_vr_aim_until != 0);
    btn(1, 0), g_seated = false, g_kind = -1;
}
int main()
{
    solver();
    gestures();
    arms(0), arms(2.1f);
    g_flat = true, puts("knuckles as on the console:"), arms(0), arms(2.1f);
    seat();
    puts(g_fail ? "hands: FAILED" : "hands: ok");
    return g_fail != 0;
}
