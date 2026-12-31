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
#define TRUEVR_DIR "/data/truevr/"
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
    float ray_t[3]; bool support; float pk[2][3];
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
static volatile uint32_t g_sense_wheel_hands = 0, g_sense_wheel_drawn = 0;
static volatile bool g_sense_prop = false;
static volatile int g_vr_aim_mode = VR_AIM_SENSE;
static float g_vr_ipd_mm = 63, g_vr_snap_deg = 30, g_vr_6dof_ref[3] = {0, 1.6f, 0}, g_vr_head_y = 1.6f;
static uint64_t g_vr_aim_until = 0, g_vr_snap_req_tsc = 0, g_vr_ik_applied = 0, g_vr_ik_skel_miss = 0, g_vr_ik_slot_miss = 0,
                g_vr_ik_dh_calls = 0, g_vr_ik_dh2_calls = 0, g_vr_ik_ped_hits = 0, g_vr_ik_wpn_hits = 0;
static int g_vr_snap_req = 0;
static volatile float g_vr_aim_dist = 15.0f;
#include "../sense_out.inc"
static uint32_t g_vr_recenter_w = 0, g_hotas_recenter_w = 0, g_vr_seat_fp_w = 0;
static volatile bool g_sense_drawing = false;
static int g_ds_mode = 0, g_vib_rc = 0, g_vib_got[2] = {-1, -1}, g_fx_got[2] = {-1, -1}, g_vib_calls = 0;
extern "C" {
int32_t scePadVrControllerSetVibration(int32_t h, uint8_t v) { g_vib_calls++, g_vib_got[h == 4] = v; return g_vib_rc; }
int32_t scePadVrControllerSetVibrationMode(int32_t, uint32_t) { return 0; }
int32_t scePadSetVibrationMode(int32_t, uint32_t m) { return g_ds_mode = (int)m, 0; }
int32_t scePadVrControllerSetTriggerEffect(int32_t h, const void *e) { memcpy(&g_fx_got[h == 4], e, 4); return g_vib_rc; }
int32_t sceUserServiceGetForegroundUser(int32_t *u) { *u = 1; return 0; }
int32_t scePadOpen(int32_t, int32_t t, int32_t, const void *) { return t; }
int32_t scePadGetHandle(int32_t, int32_t t, int32_t) { return t; }
uint64_t sceKernelGetProcessTime() { return g_now / 1000; }
extern uint8_t *g_mem;
int sceKernelQueryMemoryProtection(void *p, void **a, void **b, uint32_t *prot)
{ /* the stand-in game's memory and nothing else: a read anywhere else is a crash on the console */
    if ((uint8_t *)p < g_mem || (uint8_t *)p >= g_mem + 0xf000000) return -1;
    return *a = g_mem, *b = g_mem + 0xf000000, *prot = 1, 0;
}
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
static uint8_t g_out[0x80]; /* the pad as the game got it */
static uint32_t step(press *p = nullptr)
{
    g_now += 11111111ull;
    uint32_t w[32];
    sense_tick();
    sense_hands_fill(w, g_head, sceKernelGetProcessTime() + VR_RENDER_AHEAD_US);
    uint8_t d[0x80] = {};
    d[4] = d[5] = d[6] = d[7] = 128;
    sense_apply(0, d, false);
    memcpy(g_out, d, sizeof(g_out));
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

static void still(int n, press *p) { for (int i = 0; i < n; i++) step(p); }
static void at(int k, float x, float y, float z) { g_c[k][0] = x, g_c[k][1] = y, g_c[k][2] = z, place(), still(20, nullptr); }
static void gestures()
{
    rest();
    press p = {};
    still(90, &p);
    CHECK(p.seen == 0, "at rest pressed %#x", p.seen);
    /* thrown forward: a punch, the hand closed or not (2.6 m/s); reached out at walking pace, nothing */
    sweep(1, 0, 0.1f, -0.40f, 14, &p), still(30, &p);
    CHECK(p.seen == SB_SQUARE, "an open hand thrown out pressed %#x", p.seen);
    rest(), p = {}, sweep(1, 0, 0.1f, -0.40f, 40, &p), still(30, &p);
    CHECK(p.seen == 0, "a reach pressed %#x", p.seen);
    /* the tracking finds a hand a quarter of a metre further out: not a punch */
    rest(), p = {}, g_c[1][2] -= 0.3f, place(), still(40, &p);
    CHECK(p.seen == 0, "a tracking jump pressed %#x", p.seen);
    /* both controllers unseen: one pose for the two, which is no hand's */
    { float keep[3]; memcpy(keep, g_hand[0].pos, 12); memcpy(g_hand[0].pos, g_hand[1].pos, 12); still(30, nullptr);
      sense_aim_snap u = {}; CHECK(!sense_aim_get_any(&u), "an unseen controller is a hand");
      memcpy(g_hand[0].pos, keep, 12), still(30, nullptr), sense_aim_get(&u); CHECK(u.ok[0] && u.ok[1], "hands seen again are not"); }
    /* with a gun in it an open right hand does not hit */
    rest(), p = {}, g_sense_armed = 1, sweep(1, 0, 0.1f, -0.40f, 14, &p), still(30, &p), g_sense_armed = -1;
    CHECK(!(p.seen & SB_SQUARE), "the gun hand waved pressed %#x", p.seen);
    /* grabbing: either hand reached out and closed, triangle while it is shut; not a hand at ease */
    for (int k = 0; k < 2; k++)
    {
        rest(), at(k, k ? 0.15f : -0.15f, -0.2f, -0.5f), p = {};
        btn(k, k ? SB_R1 : SB_L1), still(40, &p);
        CHECK(p.last == SB_TRIANGLE, "a grab with hand %d pressed %#x", k, p.last);
        btn(k, 0), still(20, &p);
        CHECK(p.seen == SB_TRIANGLE && !p.last, "a grab let go, hand %d: %#x", k, p.seen);
    }
    /* from the floor: triangle, then L1 */
    rest(), at(1, 0.1f, -0.75f, -0.35f), p = {};
    btn(1, SB_R1), still(80, &p), btn(1, 0), still(20, &p);
    CHECK(p.seen == (SB_TRIANGLE | SB_L1) && !p.last, "from the floor: %#x", p.seen);
    rest(), p = {};
    btn(1, SB_R1), still(30, &p);
    CHECK(p.seen == 0, "a fist closed pressed %#x", p.seen);
    sweep(1, 0, 0.1f, -0.40f, 14, &p), still(30, &p); /* 2.6 m/s */
    CHECK(p.seen == SB_SQUARE, "a straight right pressed %#x", p.seen);
    btn(1, 0), rest(), p = {};
    int held = 0;
    btn(0, SB_L1), still(30, &p);
    sweep(0, 0, 0.1f, -0.42f, 8, &p); /* 4.9 m/s */
    for (int i = 0; i < 60; i++) held += (step(&p) & SB_SQUARE) != 0;
    CHECK(p.seen == SB_SQUARE && held > 28, "a hard left: %#x, held %d more refreshes", p.seen, held);
    /* a one-two with both fists shut, the left ahead: two punches, no gun held in two hands */
    btn(0, 0), rest(), p = {};
    btn(0, SB_L1), btn(1, SB_R1), at(0, -0.12f, -0.25f, -0.35f), still(60, &p), p = {};
    int hits = 0, was = 0;
    for (int r = 0; r < 2; r++)
        for (int i = 0; i < 40; i++)
        {
            const int k = r, out = i < 12;
            g_c[k][2] += out ? -0.03f : i < 32 ? 0.018f : 0, place();
            const int now = (step(&p) & SB_SQUARE) != 0;
            hits += now && !was, was = now;
        }
    CHECK(hits == 2 && p.seen == SB_SQUARE, "a one-two: %d hits, %#x", hits, p.seen);
    /* both up before the face, within the fight: block */
    p = {}, at(0, -0.1f, -0.08f, -0.3f), g_c[1][0] = 0.1f, g_c[1][1] = -0.08f, g_c[1][2] = -0.3f, place(), still(60, &p);
    CHECK(p.last & SB_CROSS, "a guard pressed %#x", p.last);
    /* a quick press of a grip, hand at ease: still the game's button */
    btn(0, 0), btn(1, 0), rest(), p = {};
    btn(1, SB_R1), still(8, &p), btn(1, 0), still(30, &p);
    CHECK(p.seen == SB_R1 && !p.last, "a tap of the right grip pressed %#x", p.seen);
    /* a hand shut on the chest: the loadout for as long as it is held, and the stick does not turn the view meanwhile */
    for (int k = 0; k < 2; k++)
    {
        rest(), at(k, k ? 0.03f : -0.03f, -0.30f, -0.12f), p = {};
        g_vr_snap_req = 0;
        btn(k, k ? SB_R1 : SB_L1), still(40, &p);
        CHECK(p.last == SB_L1 && p.seen == SB_L1, "the chest, hand %d, pressed %#x", k, p.last);
        g_pad[1][4] = 255, still(20, &p), g_pad[1][4] = 128;
        CHECK(!g_vr_snap_req, "the view turned with the loadout open");
        btn(k, 0), still(20, &p);
        CHECK(!p.last, "the loadout stays: %#x", p.last);
    }
    /* the holsters: each its slot of the wheel, by itself; a hand that lets go at once changes nothing */
    {
        static const struct { int hand; float at[3]; int x, y; uint32_t also; const char *what; } H[4] = {
            {1, {0.22f, -0.55f, -0.05f}, 128, 1, 0, "right hip"}, {1, {0.2f, -0.05f, 0.05f}, 128, 255, 0, "right shoulder"},
            {0, {-0.2f, -0.05f, 0.05f}, 38, 38, 0, "left shoulder"}, {0, {-0.22f, -0.55f, -0.05f}, 218, 38, 0, "left hip"}};
        for (const auto &h : H)
            for (int up = 0; up < 2; up++) /* the game's wheel flag never seen, seen after 0.2 s */
            {
                g_sense_armed = 1, step(), rest(), g_sense_armed = 0; /* it was no empty slot */
                at(h.hand, h.at[0], h.at[1], h.at[2]), still(300, nullptr), p = {};
                volatile uint8_t *const fl = (volatile uint8_t *)(uintptr_t)SENSE_VA_WHEEL;
                btn(h.hand, h.hand ? SB_R1 : SB_L1);
                int l1 = 0, stick = 0, loose = 0;
                for (int i = 0; i < 120; i++)
                {
                    if (i == 12) btn(h.hand, 0);
                    *fl = up && l1 > 18 ? 4 : 0;
                    const uint32_t b = step(&p);
                    const bool to = abs((int)g_out[6] - h.x) < 3 && abs((int)g_out[7] - h.y) < 3 && (h.x != 128 || h.y != 128);
                    l1 += (b & SB_L1) != 0, stick += to && (b & SB_L1), loose += to && !(b & SB_L1);
                }
                *fl = 0;
                CHECK(p.seen == (SB_L1 | h.also) && !p.last && l1 > (up ? 35 : 55) && l1 < 90 && (h.also || (stick > 15 && loose < 8)),
                      "%s (flag %d): %#x then %#x, L1 %d, at the slot %d, after it %d", h.what, up, p.seen, p.last, l1, stick, loose);
            }
        /* the long gun again within 2.5 s: the other one; later: a tap of L1 */
        g_sense_armed = 1, step();
        rest(), g_sense_armed = 0, at(1, 0.2f, -0.05f, 0.05f), still(300, nullptr);
        btn(1, SB_R1), still(80, nullptr), btn(1, 0), g_sense_armed = 1, still(20, nullptr);
        btn(1, SB_R1);
        int second = 0;
        for (int i = 0; i < 80; i++) step(), second += g_out[6] < 5 && abs((int)g_out[7] - 128) < 3;
        CHECK(second > 15, "the second long gun: %d", second);
        btn(1, 0), still(300, nullptr), p = {}, btn(1, SB_R1);
        int l1 = 0;
        for (int i = 0; i < 60; i++) l1 += (step(&p) & SB_L1) != 0;
        CHECK(p.seen == SB_L1 && l1 < 14, "put away: %#x, L1 %d", p.seen, l1);
        /* the slot was empty: 1.3 s later its pair is asked, once; the next time that one first. And back again */
        for (int turn = 0; turn < 2; turn++)
        {
            btn(1, 0), btn(0, 0), rest(), g_sense_armed = 0, at(1, 0.22f, -0.55f, -0.05f), still(400, nullptr);
            btn(1, SB_R1);
            int top = 0, right = 0, first = 0;
            for (int i = 0; i < 700; i++)
            {
                if (i == 20) btn(1, 0);
                step();
                const bool t = g_out[6] == 128 && g_out[7] < 5, r = g_out[6] > 200 && g_out[7] < 50;
                if (!first) first = t ? 1 : r ? 2 : 0;
                top += t, right += r;
            }
            CHECK(first == 1 + turn && top > 10 && top < 40 && right > 10 && right < 40, "an empty slot, turn %d: first %d, top %d, right %d", turn, first, top, right);
        }
        /* either pistol again, a second after: away; the other hip meanwhile: the other pistol */
        for (int k = 0; k < 2; k++)
        {
            btn(1, 0), btn(0, 0), g_sense_armed = 1, step(), rest(), g_sense_armed = 0, at(k, k ? 0.22f : -0.22f, -0.55f, -0.05f), still(300, nullptr);
            btn(k, k ? SB_R1 : SB_L1), still(80, nullptr), btn(k, 0), g_sense_armed = 1, still(30, nullptr);
            at(!k, k ? -0.22f : 0.22f, -0.55f, -0.05f), still(20, nullptr), btn(!k, k ? SB_L1 : SB_R1);
            int other = 0;
            for (int i = 0; i < 80; i++) step(), other += k ? g_out[6] > 200 && g_out[7] < 50 : g_out[6] == 128 && g_out[7] < 5;
            CHECK(other > 15, "from pistol %d to the other: %d", k, other);
            btn(!k, 0), still(60, nullptr), p = {}, btn(!k, k ? SB_L1 : SB_R1), l1 = 0;
            for (int i = 0; i < 60; i++) l1 += (step(&p) & SB_L1) != 0;
            CHECK(p.seen == SB_L1 && l1 < 14, "pistol %d put away: %#x, L1 %d", !k, p.seen, l1);
            btn(!k, 0), at(!k, k ? -0.17f : 0.17f, -0.35f, -0.3f);
        }
        btn(1, 0), g_sense_armed = -1, still(20, nullptr);
    }
    /* the same hip, looked down at (50 degrees): the hand has not moved */
    rest(), at(1, 0.22f, -0.55f, -0.05f), p = {};
    g_head.quat[0] = -sinf(0.436f), g_head.quat[3] = cosf(0.436f), still(20, nullptr);
    btn(1, SB_R1), still(20, &p), btn(1, 0), still(20, nullptr);
    CHECK(p.last == SB_L1, "the hip looked at pressed %#x", p.last);
    /* the head snaps 100 degrees aside in 0.17 s, the hands still, fists shut */
    rest(), p = {};
    btn(0, SB_L1), btn(1, SB_R1), still(40, nullptr);
    float a0[2][3];
    memcpy(a0[0], g_hand[0].pos, 12), memcpy(a0[1], g_hand[1].pos, 12);
    for (int i = 1; i <= 15; i++) yaw(1.75f * i / 15, g_head.quat), step(&p);
    still(20, &p);
    CHECK(dist(a0[0], g_hand[0].pos) == 0, "hands moved");
    CHECK(p.seen == 0, "a look aside pressed %#x", p.seen);
    /* the whole body steps forward at 2.5 m/s */
    btn(0, 0), btn(1, 0), rest(), p = {};
    btn(0, SB_L1), btn(1, SB_R1), still(40, nullptr);
    for (int i = 0; i < 20; i++) g_head.pos[2] -= 0.028f, place(), step(&p);
    CHECK(p.seen == 0, "a lunge of the body pressed %#x", p.seen);
    /* running: arms pumped with fists shut, stick forward */
    btn(0, 0), btn(1, 0), rest(), p = {};
    btn(0, SB_L1), btn(1, SB_R1), still(40, nullptr);
    sweep(0, 0, 0, -0.05f, 20, &p), sweep(1, 0, 0, -0.05f, 20, &p);
    g_pad[0][5] = 0;
    for (int i = 0; i < 90; i++)
    {
        const float a = sinf(i * 0.21f) * 0.12f;
        g_c[0][2] = -0.3f + a, g_c[1][2] = -0.3f - a, g_c[0][1] = -0.35f - a, g_c[1][1] = -0.35f + a, place(), step(&p);
    }
    CHECK(p.seen == SB_L3, "running pressed %#x", p.seen);
    /* both hands thrown up */
    btn(0, 0), btn(1, 0), rest(), p = {};
    for (int i = 0; i < 12; i++) g_c[0][1] += 0.03f, g_c[1][1] += 0.03f, place(), step(&p);
    still(20, &p);
    CHECK((p.seen & SB_CROSS) && !(p.seen & SB_CIRCLE), "a jump pressed %#x", p.seen);
    /* crouching for real */
    rest(), p = {};
    for (int i = 0; i < 60; i++) g_head.pos[1] = 1.6f - 0.4f * i / 60, g_vr_head_y = g_head.pos[1], place(), step(&p);
    CHECK(p.seen == SB_CIRCLE, "a crouch pressed %#x", p.seen);
    /* the magazine from the belt to the gun, the grip held all the way: R1 with L2 held, and let go after */
    for (int drop = 0; drop < 2; drop++)
    {
        rest(), p = {};
        at(0, -0.04f, -0.5f, -0.05f);
        g_sense_armed = 1;
        btn(0, SB_L1), still(30, &p);
        CHECK(!p.seen, "a magazine taken pressed %#x", p.seen);
        if (drop) btn(0, 0), still(20, &p); /* it fell */
        for (int i = 0; i < 40; i++)
        {
            for (int c = 0; c < 3; c++) g_c[0][c] += (g_c[1][c] - g_c[0][c]) * 0.08f;
            place(), step(&p);
        }
        still(60, &p);
        if (drop) CHECK(p.l2r1 == 0 && !p.seen, "a dropped magazine reloaded: %#x", p.seen);
        else CHECK(p.l2r1 > 5 && !(p.seen & ~(SB_L2 | SB_R1)) && p.last == 0, "a reload: %#x, L2 + R1 %d, then %#x", p.seen, p.l2r1, p.last);
        btn(0, 0);
    }
    /* the left hand on the gun's fore-end: two-handed, held past where it began, over when it opens */
    rest(), at(1, 0.1f, -0.25f, -0.3f), g_sense_armed = 1;
    sense_aim_snap sa;
    at(0, 0.02f, -0.22f, -0.55f), sense_aim_get(&sa);
    CHECK(!sa.two_handed, "an open hand holds the gun");
    btn(0, SB_L1), still(5, nullptr), sense_aim_get(&sa);
    CHECK(sa.two_handed && dist(sa.pt[0], g_hand[0].pos) < 1e-4f, "a second hand does not hold the gun");
    btn(0, 0), still(5, nullptr), sense_aim_get(&sa);
    CHECK(!sa.two_handed && !sa.support, "the second hand stays on the gun");
    /* a pistol's: the left hand open beside and under the right one holds it with no button, and leaves it when it goes */
    at(0, 0.05f, -0.29f, -0.29f), sense_aim_get(&sa);
    CHECK(sa.support && !sa.two_handed, "a hand cupped round the pistol: support %d, two-handed %d", sa.support, sa.two_handed);
    btn(0, SB_L1), still(5, nullptr), sense_aim_get(&sa);
    CHECK(sa.support && !sa.two_handed, "and closed: support %d, two-handed %d", sa.support, sa.two_handed);
    btn(0, 0), at(0, -0.15f, -0.3f, -0.3f), sense_aim_get(&sa);
    CHECK(!sa.support, "a hand 25 cm away holds the pistol");
    g_sense_prop = true, at(0, 0.05f, -0.29f, -0.29f), sense_aim_get(&sa), g_sense_prop = false;
    CHECK(!sa.support, "a phone is held as a pistol");
    /* a left jab with the pistol in the right hand */
    rest(), g_sense_armed = 1, p = {}, btn(0, SB_L1), still(30, &p), p = {}, sweep(0, 0, 0.1f, -0.40f, 14, &p), still(30, &p);
    CHECK(p.seen & SB_SQUARE, "a left hit beside a gun pressed %#x", p.seen);
    btn(0, 0);
    /* a headset that misses refreshes, the game at 30: the thread passes twice 1 ms apart, the pad is read each third time */
    rest(), p = {}, g_sense_armed = 0;
    { const float z = g_c[1][2]; uint32_t w[32];
      for (int i = 1; i <= 24; i++)
      {
          g_c[1][2] = z - fminf(0.40f, 0.0286f * i), place();
          g_now += i & 1 ? 1000000ull : 21222222ull;
          if (!(i & 1)) g_c[1][2] = z - fminf(0.40f, 0.0286f * i), place();
          sense_tick(), sense_hands_fill(w, g_head, sceKernelGetProcessTime() + VR_RENDER_AHEAD_US);
          if (i % 3 == 0) { uint8_t d[0x80] = {}; d[4] = d[5] = d[6] = d[7] = 128; sense_apply(0, d, false); uint32_t b; memcpy(&b, d, 4); p.seen |= b; }
      } }
    CHECK(p.seen & SB_SQUARE, "a punch among missed refreshes pressed %#x", p.seen);
    /* empty fists: their triggers are not the game's; a gun's is */
    for (int armed = 0; armed < 2; armed++)
    {
        rest(), g_sense_armed = armed, p = {};
        btn(1, SB_R1), still(30, nullptr), g_pad[1][9] = 255, still(10, &p), g_pad[1][9] = 0, btn(1, 0), still(10, nullptr);
        CHECK(armed ? (p.seen & SB_R2) != 0 : !(p.seen & SB_R2), "armed %d, the trigger pressed %#x", armed, p.seen);
    }
    g_sense_armed = -1;
}
/* what the game plays reaches the Sense, and says so only while they take it */
static void haptics()
{
    rest(), g_sense_armed = -1;
    trig_param e = {};
    e.mask = 3, e.fx[0][0] = 1, e.fx[1][0] = 2;
    memcpy(&g_trig_game, &e, sizeof(e)), g_trig_seq = 2;
    g_hap_sense_milli[0] = 600, still(3, nullptr);
    CHECK(g_vib_got[0] > 80 && g_vib_got[1] == 0, "haptics left only: %d %d", g_vib_got[0], g_vib_got[1]);
    CHECK(g_fx_got[0] == 1 && g_fx_got[1] == 2, "trigger effects: %d %d", g_fx_got[0], g_fx_got[1]);
    CHECK(sense_out_fresh(g_sense_vib_t) && sense_out_fresh(g_sense_trig_t), "the DualSense is not told to be still");
    still(60, nullptr);
    CHECK(g_vib_got[0] == 0, "the motor stays on: %d", g_vib_got[0]);
    g_vib_calls = 0, still(180, nullptr);
    CHECK(g_vib_calls <= 6, "%d calls in two quiet seconds", g_vib_calls);
    g_game_vib = 200, g_game_vib_t = tsc(), still(3, nullptr);
    CHECK(g_vib_got[0] > 180 && g_vib_got[1] > 180, "rumble: %d %d", g_vib_got[0], g_vib_got[1]);
    g_vib_rc = -1, still(200, nullptr);
    CHECK(!sense_out_fresh(g_sense_vib_t), "the Sense refuse and the DualSense stays still");
    g_vib_rc = 0, still(200, nullptr);
    CHECK(sense_out_fresh(g_sense_vib_t), "the Sense answer again, unseen");
}
struct pads { uint32_t b; uint8_t d[16]; };
static pads drive()
{ /* one read, as the game gets it */
    g_now += 11111111ull;
    uint32_t w[32];
    sense_tick(), sense_hands_fill(w, g_head, sceKernelGetProcessTime() + VR_RENDER_AHEAD_US);
    uint8_t d[0x80] = {};
    d[4] = d[5] = d[6] = d[7] = 128;
    sense_apply(0, d, false);
    pads r;
    memcpy(&r.b, d, 4), memcpy(r.d, d, 16);
    return r;
}
/* the hands on a rim of 17 cm, hub 45 cm ahead and 35 below the eyes, turned by a (right positive) */
static void rim(float a, uint32_t hands)
{
    for (int k = 0; k < 2; k++)
        if (hands >> k & 1)
        {
            const float s = k ? 1.f : -1.f;
            g_hand[k].pos[0] = g_head.pos[0] + s * 0.17f * cosf(a), g_hand[k].pos[1] = 1.25f - s * 0.17f * sinf(a), g_hand[k].pos[2] = -0.45f;
        }
}
static void driving()
{
    rest(), g_seated = true, g_kind = 0;
    pads d;
    const auto go = [&](int n) { for (int i = 0; i < n; i++) d = drive(); return (int)d.d[4] - 128; };
    /* open hands (the console's log of 2026-12-30): held up as on a wheel they turn it, level is straight, in the lap or
     * with the stick pushed they do not */
    rim(0, 3), go(40);
    CHECK(go(5) == 0 && g_sense_wheel_hands == 3, "open hands level: %d, wheel %u", go(1), (unsigned)g_sense_wheel_hands);
    rim(0.6f, 3);
    const int open_r = go(10);
    CHECK(open_r > 40 && open_r < 80, "open hands 34 degrees right: %d", open_r);
    rim(-0.6f, 3);
    CHECK(go(10) == -open_r || abs(go(1) + open_r) < 3, "and left: %d", go(1));
    { /* the log's own two poses, from the eyes */
        const float L[2][3] = {{-0.14f, -0.20f, -0.30f}, {-0.14f, -0.41f, -0.30f}}, R[2][3] = {{0.12f, -0.41f, -0.33f}, {0.12f, -0.20f, -0.33f}};
        for (int i = 0; i < 2; i++)
        {
            memcpy(g_c[0], L[i], 12), memcpy(g_c[1], R[i], 12), place();
            const int d4 = go(40);
            CHECK(i ? d4 < -40 : d4 > 40, "the log's pose %d steered %d", i, d4);
        }
    }
    rim(0.6f, 3), go(40), g_pad[0][4] = 0, go(5);
    CHECK(go(1) < -100, "the stick does not win: %d", go(1));
    g_pad[0][4] = 128;
    { const float lap[2][3] = {{-0.13f, -0.55f, -0.24f}, {0.13f, -0.58f, -0.25f}}; memcpy(g_c, lap, sizeof(lap)), place(); }
    go(120);
    CHECK(go(1) == 0 && !g_sense_wheel_hands, "the lap steers: %d", go(1));
    CHECK(!g_sense_wheel_drawn, "hands taken off the wheel stay on it: %u", (unsigned)g_sense_wheel_drawn);
    { /* and hands at ease in front, as they were all through the drive of 2026-12-31, do not take it again */
        const float ease[2][3] = {{-0.13f, -0.38f, -0.24f}, {0.13f, -0.38f, -0.25f}};
        memcpy(g_c, ease, sizeof(ease)), place(), go(200);
        CHECK(!g_sense_wheel_hands && !g_sense_wheel_drawn, "hands at ease took the wheel: %u, drawn %u", (unsigned)g_sense_wheel_hands, (unsigned)g_sense_wheel_drawn);
    }
    rim(0, 3), go(5), btn(0, SB_L1), btn(1, SB_R1);
    CHECK(abs(go(10)) < 2 && d.b == 0, "straight: %d, %#x", go(1), d.b);
    rim(0.6f, 3);
    const int right = go(10);
    CHECK(right > 50 && right < 80, "34 degrees right: %d", right);
    yaw(0.9f, g_head.quat); /* a look at the mirror */
    CHECK(abs(go(10) - right) < 2, "a look aside steered %d -> %d", right, go(1));
    yaw(0, g_head.quat), go(5);
    g_hand[1].pos[1] = 0.95f, btn(1, 0); /* the right hand lets go: the wheel stays where it is */
    CHECK(abs(go(10) - right) < 3, "one hand left: %d -> %d", right, go(1));
    rim(0.2f, 1);
    CHECK(go(10) < right - 30 && go(1) > 0, "the left hand alone turned back: %d", go(1));
    rim(-0.8f, 1);
    CHECK(go(10) < -60, "and left: %d", go(1));
    /* the right hand off the wheel, its grip shut: it aims, its trigger shoots, the left stick is the pedals */
    rim(0, 1), go(10);
    g_hand[1].pos[0] = 0.45f, g_hand[1].pos[1] = 1.4f, g_hand[1].pos[2] = -0.4f, go(20);
    g_vr_aim_until = 0, btn(1, SB_R1), go(40);
    CHECK(g_sense_wheel_drawn == 1, "the gun's hand drawn on the wheel: %u", (unsigned)g_sense_wheel_drawn);
    CHECK(!d.b && g_vr_aim_until && g_sense_wheel_hands == 1, "aiming from the seat pressed %#x, aim %d, wheel %u", d.b, g_vr_aim_until != 0, (unsigned)g_sense_wheel_hands);
    g_pad[1][9] = 255, g_pad[0][5] = 0, go(10);
    CHECK((d.b & SB_R1) && d.d[9] > 200, "shooting from the seat: %#x, accelerator %d", d.b, d.d[9]);
    g_pad[0][5] = 128, go(10);
    CHECK((d.b & SB_R1) && !(d.b & SB_R2) && d.d[9] == 0, "the gun's trigger drives: %#x, %d", d.b, d.d[9]);
    btn(1, 0), go(10);
    CHECK(!(d.b & SB_R1) && (d.b & SB_R2) && d.d[9] == 255, "the pedal is back: %#x, %d", d.b, d.d[9]);
    g_pad[1][9] = 0, btn(0, 0), go(30);
    CHECK(d.d[4] == 128 && !d.b, "hands off: %d %#x", d.d[4], d.b);
    /* head down = duck, not the handbrake */
    press p = {};
    rest(), g_seated = true, g_kind = 0, g_head.pos[1] = 1.3f, g_vr_head_y = 1.3f, place(), still(30, &p);
    CHECK(p.seen == SB_CIRCLE, "a duck in a car pressed %#x", p.seen);
    /* a plane: the stick in the right hand, cross shoots */
    rest(), g_seated = true, g_kind = 1;
    at(1, 0.1f, -0.4f, -0.4f), btn(1, SB_R1), go(10);
    g_hand[1].pos[0] += 0.08f, g_hand[1].pos[2] += 0.07f, go(10);
    CHECK(abs((int)d.d[4] - 192) < 4 && abs((int)d.d[5] - 192) < 4, "the flight stick: %d %d", d.d[4], d.d[5]);
    btn(1, SB_R1 | SB_CROSS), go(3);
    CHECK((d.b & SB_R1) && !(d.b & SB_CROSS), "shooting from a plane: %#x", d.b);
    btn(1, 0), go(5);
    CHECK(d.d[4] == 128 && d.d[5] == 128, "the stick let go: %d %d", d.d[4], d.d[5]);
    g_seated = false, g_kind = -1;
}

/* ---- the skeleton: ped at the origin, facing +y; T pose-ish arms, GTA-like bones, a mirrored left hand ---- */
enum { ROOT, LUA, LFA, LH, LPH, LK1, LK2, LK4, RUA, RFA, RH, RPH, RK1, RK2, RK4, RTW, RTW2, LM1, LM2, LM4, RM1, RM2, RM4, NB };
static const int16_t PAR[NB] = {-1, 0, LUA, LFA, LH, LM1, LM2, LM4, 0, RUA, RFA, RH, RM1, RM2, RM4, RFA, RFA, LH, LH, LH, RH, RH, RH};
/* the hashes name the bones inside the palm, 2.3 cm from the wrist, as on the console: the knuckles hang from them */
static const uint32_t HASH[NB] = {1, IK_BONE_L_UPPERARM, IK_BONE_L_FOREARM, IK_BONE_L_HAND, IK_BONE_L_PH, 4, 5, 6,
                                  IK_BONE_R_UPPERARM, IK_BONE_R_FOREARM, IK_BONE_R_HAND, IK_BONE_R_PH, 7, 8, 9, 2, 3,
                                  IK_BONE_L_INDEX, IK_BONE_L_MIDDLE, IK_BONE_L_PINKY, IK_BONE_R_INDEX, IK_BONE_R_MIDDLE, IK_BONE_R_PINKY};
static uint8_t fake_find(uintptr_t, uint32_t h, int32_t *o) { for (int i = 0; i < NB; i++) if (HASH[i] == h) return *o = i, 1; return 0; }
uint8_t *g_mem;
static ik_xform *g_loc, *g_obj, g_loc0[NB];
static uintptr_t g_ped, g_gun;
static float g_drawn2[16];
static uint64_t dh_orig(void *, void *, uint64_t, void *, uint64_t, uint64_t) { return 7; }
static float g_drawn[16];
static uint64_t gun_orig(void *, void *e, uint64_t, void *, uint64_t, uint64_t) { memcpy((uintptr_t)e == g_gun ? g_drawn : g_drawn2, (uint8_t *)e + 0x40, 64); return 9; }
static bool g_posed = false; /* the game has written the fingers' object poses already, local[] still has them straight */
static void animate()
{
    memcpy(g_loc, g_loc0, sizeof(g_loc0));
    for (int n = 0; n < 2 * NB; n++) /* twice: a knuckle stands before its parent in the list */
    {
        const int b = n % NB;
        if (PAR[b] < 0) { g_obj[b] = g_loc[b]; continue; }
        const ik_xform &p = g_obj[PAR[b]];
        ik_qmul(p.quat, g_loc[b].quat, g_obj[b].quat);
        float r[3];
        ik_qrot(p.quat, g_loc[b].pos, r);
        for (int i = 0; i < 3; i++) g_obj[b].pos[i] = p.pos[i] + r[i], g_obj[b].scale[i] = 1;
    }
    /* the fingers' object poses are not there yet when the arms are solved (v34 on the console: "knuckles 0") */
    static const int KN[6] = {LK1, LK2, LK4, RK1, RK2, RK4};
    if (!g_posed) for (int b : KN) for (float &v : g_obj[b].pos) v = 0;
    else for (int b : KN) g_loc[b].pos[0] = 0.06f, g_loc[b].pos[1] = g_loc[b].pos[2] = 0;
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
    /* arms hang forward: bones' own x runs down the arm, the elbow bends about z. A hand with its thumb up over a bent
     * elbow has the thumb on the side of hinge x forearm = +y, on both arms: the left's -y thumb is half a turn round.
     * Each is animated 25 degrees off that */
    float fwd[4] = {0, 0, sinf(0.6f), cosf(0.6f)}, bend[4] = {0, 0, sinf(0.3f), cosf(0.3f)}, tw[4] = {sinf(0.22f), 0, 0, cosf(0.22f)},
          lt[4] = {sinf(1.35f), 0, 0, cosf(1.35f)};
    set(ROOT, 0, 0, 0);
    for (int s = 0; s < 2; s++)
    {
        const int o = s ? RUA : LUA;
        set(o, s ? 0.18f : -0.18f, 0, 0.5f, fwd), set(o + 1, 0.29f, 0, 0, bend), set(o + 2, 0.26f, 0, 0, s ? tw : lt);
        set(o + 3, 0.09f, 0, -0.02f); /* toward the palm on both */
        set(o + 4, 0.09f, 0.03f, 0), set(o + 5, 0.095f, 0.005f, 0), set(o + 6, 0.08f, -0.04f, 0);
        if (!s) for (int k = 4; k < 7; k++) g_loc0[o + k].pos[1] *= -1; /* mirrored */
        const float mc[3][3] = {{0.018f, 0.013f, -0.004f}, {0.022f, 0.002f, 0}, {0.018f, -0.012f, 0}};
        for (int k = 0; k < 3; k++)
        {
            set((s ? RM1 : LM1) + k, mc[k][0], mc[k][1] * (s ? 1 : -1), mc[k][2]);
            for (int a = 0; a < 3; a++) g_loc0[o + 4 + k].pos[a] -= g_loc0[(s ? RM1 : LM1) + k].pos[a];
        }
    }
    set(RTW, 0.13f, 0, 0), set(RTW2, 0.26f, 0, 0); /* halfway down the forearm, and at the wrist */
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
    float worst_pos = 0, worst_gun = 1, worst_up = 1, worst_len = 0, worst_loc = 0, worst_knuck = 1, worst_thumb = 1, worst_twist = 0, worst_share = 0, most_roll = 0;
    for (int n = 0; n < 200; n++)
    {
        const float a = n * 0.13f;
        g_head = {{0.1f, 1.62f, -0.05f}, {}};
        yaw(0.5f * sinf(a), g_head.quat);
        const float c[2][3] = {{-0.18f + 0.05f * sinf(a), -0.34f, -0.42f + 0.06f * cosf(a)},
                               {0.16f + 0.06f * cosf(a), -0.30f + 0.05f * sinf(2 * a), -0.44f}};
        memcpy(g_c, c, sizeof(c));
        place();
        for (int k = 0; k < 2; k++)
        { /* pitched 11 degrees either way of the pointer's 15 down, rolled up to 40 */
            float r[4] = {0, 0, sinf(0.35f * sinf(a)), cosf(0.35f * sinf(a))}, y[4], t[4], x[4] = {sinf(0.1f * cosf(a)), 0, 0, cosf(0.1f * cosf(a))};
            yaw(0.5f * sinf(a) + 0.3f * sinf(1.7f * a), y); /* with the head, and 17 degrees off it */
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
        if (g_posed)
            for (int o = LUA; o <= RUA; o += RUA - LUA) for (int k = 4; k < 7; k++)
            { /* the fingers stay round the gun as the game posed them */
                float d[3], h[3];
                for (int i = 0; i < 3; i++) d[i] = g_obj[o + k].pos[i] - g_obj[o + 2].pos[i];
                ik_qrot_inv(g_obj[o + 2].quat, d, h);
                float want[3]; /* from the wrist: the bone in the palm, then the knuckle */
                for (int c = 0; c < 3; c++) want[c] = g_loc0[o + k].pos[c] + g_loc0[(o == RUA ? RM1 : LM1) + k - 4].pos[c];
                CHECK(dist(h, want) < 0.0005f, "frame %d: a finger left its pose by %.1f mm", n, dist(h, g_loc0[o + k].pos) * 1000);
            }
        { /* the elbow a hinge: the forearm turned against the upper arm about their common normal only */
            for (int o = LUA; o <= RUA; o += RUA - LUA)
            {
                float qi[4], q[4];
                ik_qconj(g_obj[o].quat, qi), ik_qmul(qi, g_obj[o + 1].quat, q);
                worst_twist = fmaxf(worst_twist, 2 * asinf(fminf(1, sqrtf(q[0] * q[0] + q[1] * q[1]))) * 57.2958f);
            }
            /* the skin of the forearm: half the hand's roll halfway, all of it at the wrist */
            float ti[4], a1[4], a2[4];
            ik_qconj(g_obj[RFA].quat, ti);
            ik_qmul(ti, g_obj[RTW].quat, a1), ik_qmul(ti, g_obj[RTW2].quat, a2);
            const float r1 = 2 * atan2f(a1[0], a1[3]), r2 = 2 * atan2f(a2[0], a2[3]);
            worst_share = fmaxf(worst_share, fabsf(r2 - 2 * r1) * 57.2958f), most_roll = fmaxf(most_roll, fabsf(r2) * 57.2958f);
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
    CHECK(worst_twist < 0.2f, "the elbow wrung by %.1f degrees", worst_twist);
    CHECK(worst_share < 0.5f && most_roll > 10 && most_roll < 120, "forearm roll %.0f, shared %.1f degrees off", most_roll, worst_share);
    CHECK(g_ik_bend[0] < 90 && g_ik_bend[1] < 90, "wrists bent %.0f and %.0f degrees", g_ik_bend[0], g_ik_bend[1]);
    CHECK(worst_len < 0.002f, "bones stretched %.1f mm", worst_len * 1000);
    CHECK(worst_loc < 0.001f, "locals and objects differ by %.1f mm", worst_loc * 1000);
    printf("wrists bent %.0f / %.0f, rolled %.0f / %.0f degrees at most\n", g_ik_bend[0], g_ik_bend[1], g_ik_roll[0], g_ik_roll[1]);
    printf("arms, body turned %.0f: palm %.2f mm, barrel %.3f deg, roll %.2f deg, left fist %.2f deg, bones %.2f mm\n", body * 57.2958f, worst_pos * 1000,
           acosf(fminf(1, worst_gun)) * 57.2958f, acosf(fminf(1, worst_up)) * 57.2958f, acosf(fminf(1, worst_knuck)) * 57.2958f, worst_len * 1000);
}
static void unposed()
{ /* no hand in obj[]: the game's own arms, untouched */
    world(0);
    memset(&g_ik_c, 0, sizeof(g_ik_c)), memset(g_ik_kept, 0, sizeof(g_ik_kept));
    *(uint32_t *)(uintptr_t)VR_CAM_TIME_MS += 22;
    animate();
    float f[16];
    camera(g_head, f);
    ik_cam_publish(f, g_head);
    ik_xform was[NB];
    memcpy(was, g_obj, sizeof(was));
    ik_ped_dh_hook(nullptr, (void *)g_ped, 0, nullptr, 0, 0);
    CHECK(!memcmp(was, g_obj, sizeof(was)), "an arm without a posed hand was moved");
    /* posed once, then drawn in later frames without being posed again: the same arm, never one built on the last */
    g_posed = true, animate(), g_posed = false;
    *(uint32_t *)(uintptr_t)VR_CAM_TIME_MS += 22;
    ik_ped_dh_hook(nullptr, (void *)g_ped, 0, nullptr, 0, 0);
    memcpy(was, g_obj, sizeof(was));
    const uint64_t again = g_ik_again[1];
    for (int i = 0; i < 50; i++)
    {
        *(uint32_t *)(uintptr_t)VR_CAM_TIME_MS += 22;
        ik_ped_dh_hook(nullptr, (void *)g_ped, 0, nullptr, 0, 0);
    }
    float off = 0;
    for (int b = 0; b < NB; b++) off = fmaxf(off, dist(was[b].pos, g_obj[b].pos));
    CHECK(g_ik_again[1] == again + 50 && off < 1e-5f, "drawn again 50 times the arm drifted %.3f mm", off * 1000);
}
static uint8_t g_dh_ped[8], g_vt_fake;
static void weapon()
{ /* a pistol in the palm beside one in a holster: told apart, moved, kept while it is not drawn, let go */
    rest(), world(0);
    memset(&g_ik_c, 0, sizeof(g_ik_c)), memset(g_ik_kept, 0, sizeof(g_ik_kept));
    memset(g_ik_grip, 0, sizeof(g_ik_grip));
    g_ik_held = 0, g_ik_palm_now = {}, g_ik_palm_was = {};
    const uintptr_t hip = GAME_BASE + 0x21000;
    *(uint64_t *)g_gun = GAME_BASE + 0x0a000000, *(uint64_t *)hip = GAME_BASE + 0x0a000000, *(uint8_t *)(hip + 0x30) = 4;
    bool drawn = false, away = false, phone = false;
    float slips = 0.0f;
    { /* its skeleton: the grip, the slide, the muzzle, and a magazine under it */
        const uintptr_t ext = GAME_BASE + 0x23000, skel = GAME_BASE + 0x24000, buf = GAME_BASE + 0x25000;
        *(uint64_t *)(g_gun + 0xf0) = ext, *(uint64_t *)(ext + 0x10) = skel, *(uint64_t *)skel = buf, *(uint64_t *)(skel + 8) = g_gun + 0x40;
        *(int32_t *)(skel + 0x14) = 1, *(uint32_t *)(skel + 0x1d4) = 4, *(uint32_t *)(skel + 0x1d8) = 4;
        const float B[4][3] = {{0, 0, 0}, {0.1f, 0, 0.05f}, {0.21f, 0, 0.04f}, {0.01f, 0, -0.1f}};
        for (int i = 0; i < 4; i++) memcpy(((ik_xform *)(buf + 0x30) + 4 + i)->pos, B[i], 12);
    }
    const auto frame = [&](int n) {
        g_loc0[RUA].quat[0] = 0.02f * sinf(n * 0.15f); /* the animation barely moves the hand */
        ik_qnorm(g_loc0[RUA].quat);
        *(uint32_t *)(uintptr_t)VR_CAM_TIME_MS += 22;
        g_posed = true, animate(), g_posed = false;
        float *const g = (float *)(g_gun + 0x40), *const h = (float *)(hip + 0x40);
        if (!n) memcpy(h, g, 64), h[12] -= 0.02f, h[14] -= 0.18f;
        if (away) g[14] -= 0.6f; /* put away on the back */
        g[14] += slips; /* the animation takes it out of the hand */
        if (phone)
        { /* turned in the hand by a third of a turn about its own diagonal's neighbour: no axis near the fingers */
            const float q[4] = {0.0f, 0.38268343f * 0.8f, 0.38268343f * 0.6f, 0.92387953f}, r[4] = {0.38268343f, 0, 0, 0.92387953f};
            float a[3][3], b[3][3];
            for (int i = 0; i < 3; i++) { const float e[3] = {(float)(i == 0), (float)(i == 1), (float)(i == 2)}; float t[3]; ik_qrot(r, e, t), ik_qrot(q, t, a[i]); }
            for (int i = 0; i < 3; i++) for (int c = 0; c < 3; c++) b[i][c] = a[i][0] * g[c] + a[i][1] * g[4 + c] + a[i][2] * g[8 + c];
            for (int i = 0; i < 3; i++) memcpy(g + 4 * i, b[i], 12);
        }
        float f[16];
        still(2, nullptr), camera(g_head, f), ik_cam_publish(f, g_head);
        ik_ped_dh_hook(nullptr, (void *)g_ped, 0, nullptr, 0, 0);
        ik_obj_dh_hook<20>(nullptr, (void *)hip, 0, nullptr, 0, 0);
        if (drawn) ik_obj_dh_hook<20>(nullptr, (void *)g_gun, 0, nullptr, 0, 0);
        ik_held_tick(), ik_held_tick();
    };
    int n = 0;
    const auto wait = [&] { const uint64_t t = tsc(); while (TSC_NS(t, tsc()) < 450000000ull) frame(++n); };
    frame(n), wait();
    CHECK(!g_ik_held && g_sense_armed == 0, "a holstered gun was taken for a held one: %#llx, armed %d", (unsigned long long)g_ik_held, (int)g_sense_armed);
    drawn = true;
    int took = 0;
    while (took < 100 && !g_ik_held) frame(++n), took++;
    CHECK(g_ik_held == g_gun && g_sense_armed == 1 && took <= 8, "the gun: %d frames, held %#llx", took, (unsigned long long)g_ik_held);
    frame(++n);
    float palm[3];
    ik_obj_to_world((float *)(g_ped + 0x40), g_obj[RPH].pos, palm);
    CHECK(dist(g_drawn + 12, palm) < 0.001f, "drawn %.1f mm off the palm", dist(g_drawn + 12, palm) * 1000);
    CHECK(dist(g_drawn2 + 12, (float *)(hip + 0x40) + 12) < 1e-4f, "the holstered gun went with the hand");
    { /* the game's animation takes the gun away: it stays in the player's palm, then is where the game has it */
        for (int i = 0; i < 20; i++) frame(++n);
        static const float BY[4] = {0.05f, 0.15f, 0.25f, 0.40f};
        for (const float by : BY)
        {
            slips = by, frame(++n);
            ik_obj_to_world((float *)(g_ped + 0x40), g_obj[RPH].pos, palm);
            const float off = dist(g_drawn + 12, palm), game = dist(g_drawn + 12, (float *)(g_gun + 0x40) + 12);
            CHECK(by < 0.3f ? off < 0.012f : game < 1e-4f, "taken %.0f cm away: %.1f mm off the palm, %.1f off the game's", by * 100, off * 1000, game * 1000);
        }
        slips = 0.0f;
        for (int i = 0; i < 20; i++) frame(++n);
    }
    { /* standing with it lowered it lies 10.7 cm from the palm (console 2026-12-31): still the gun in the hand, and there again
       * after it was out of it; not once it was put away by its holster */
        slips = 0.105f, wait();
        CHECK(g_ik_held == g_gun && g_sense_armed == 1, "lowered: held %#llx, armed %d", (unsigned long long)g_ik_held, (int)g_sense_armed);
        ik_obj_to_world((float *)(g_ped + 0x40), g_obj[RPH].pos, palm);
        CHECK(dist(g_drawn + 12, palm) < 0.012f, "lowered: drawn %.1f mm off its hold", dist(g_drawn + 12, palm) * 1000);
        slips = 0.6f, wait();
        CHECK(!g_ik_held, "60 cm away it is still held");
        slips = 0.105f;
        for (int i = 0; i < 12; i++) frame(++n);
        CHECK(g_ik_held == g_gun && g_sense_armed == 1, "lowered again: held %#llx", (unsigned long long)g_ik_held);
        slips = 0.6f, wait(), g_sense_stow_t = tsc(), slips = 0.105f;
        for (int i = 0; i < 12; i++) frame(++n);
        CHECK(!g_ik_held, "put away, and taken for held");
        g_sense_stow_t = 0, slips = 0.0f;
        for (int i = 0; i < 20; i++) frame(++n);
    }
    { /* the laser leaves the muzzle: 21 cm down the barrel, 4 over it, on the gun as drawn (its slide's bone is nearer) */
        frame(++n);
        sense_aim_snap sa;
        uint32_t w[32];
        sense_hands_fill(w, g_head, sceKernelGetProcessTime() + VR_RENDER_AHEAD_US), sense_aim_get(&sa);
        float f[16], hc[4], d[3], v[3], ray[3], muzzle[3], eye[3];
        camera(g_head, f), ik_qconj(g_head.quat, hc);
        for (int i = 0; i < 3; i++) d[i] = sa.ray_t[i] + SENSE_POINTER_M * sa.aim_trk[i] - g_head.pos[i];
        ik_qrot(hc, d, v), ik_qrot(hc, sa.aim_trk, ray);
        for (int i = 0; i < 3; i++) eye[i] = f[12 + i] + v[0] * f[i] - v[2] * f[4 + i] + v[1] * f[8 + i];
        const float *const g = g_drawn;
        for (int i = 0; i < 3; i++) muzzle[i] = g[12 + i] + 0.21f * g[i] + 0.04f * g[8 + i];
        CHECK(dist(eye, muzzle) < 0.006f, "the laser starts %.1f mm off the muzzle", dist(eye, muzzle) * 1000);
        float a[3]; memcpy(a, w + 16, 12); /* and the picture's laser is that ray */
        float c[3]; for (int i = 0; i < 3; i++) d[i] = sa.ray_t[i] - g_head.pos[i];
        ik_qrot(hc, d, c);
        CHECK(dist(a, c) < 0.02f, "drawn %.1f mm off the ray that aims", dist(a, c) * 1000);
    }
    { /* the left hand cupped round it: both arms solved, the palm on the gun, not where the controller floats */
        const float keep[3] = {g_c[0][0], g_c[0][1], g_c[0][2]};
        for (int i = 0; i < 3; i++) g_c[0][i] = g_c[1][i];
        g_c[0][0] -= 0.10f, g_c[0][1] -= 0.05f, place();
        for (int i = 0; i < 40; i++) frame(++n);
        float lp[3], rp[3];
        ik_obj_to_world((float *)(g_ped + 0x40), g_obj[LPH].pos, lp), ik_obj_to_world((float *)(g_ped + 0x40), g_obj[RPH].pos, rp);
        CHECK(g_sense_support && dist(lp, rp) < 0.07f, "cupped: support %d, the palms %.0f mm apart", (int)g_sense_support, dist(lp, rp) * 1000);
        memcpy(g_c[0], keep, 12), place();
        for (int i = 0; i < 40; i++) frame(++n);
        ik_obj_to_world((float *)(g_ped + 0x40), g_obj[LPH].pos, lp);
        CHECK(!g_sense_support && dist(lp, rp) > 0.2f, "let go: the palms %.0f mm apart", dist(lp, rp) * 1000);
    }
    { /* a phone: across the fingers. That arm is the game's, nothing is armed, and it goes on being known as held */
        phone = true, wait();
        CHECK(g_sense_prop && g_sense_armed == 0 && g_ik_held == g_gun, "a phone: thing %d, armed %d, held %#llx", (int)g_sense_prop, (int)g_sense_armed, (unsigned long long)g_ik_held);
        frame(++n);
        CHECK(dist(g_drawn + 12, (float *)(g_gun + 0x40) + 12) < 1e-4f, "the phone left the game's hand");
        wait();
        CHECK(g_sense_prop, "the phone forgotten");
        phone = false, wait();
        CHECK(!g_sense_prop && g_sense_armed == 1, "a gun again: thing %d, armed %d", (int)g_sense_prop, (int)g_sense_armed);
    }
    drawn = false, wait();
    CHECK(g_ik_held == g_gun && g_sense_armed == 1, "forgotten while out of sight");
    away = true, wait();
    CHECK(!g_ik_held && g_sense_armed == 0, "empty hands: held %#llx, armed %d", (unsigned long long)g_ik_held, (int)g_sense_armed);
    printf("weapon: found in %d frames\n", took);
    g_sense_armed = -1;
}
static void glide()
{ /* a hand led slowly through the space before the chest, turning: the elbow follows without a jump */
    const ik_arm_pose in = {{0.18f, 0, 0.5f}, {0.2f, 0.1f, 0.23f}, {0.2f, 0.33f, 0.15f}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}, 0};
    ik_arm_pose o, was = in;
    float most = 0, held[3] = {};
    for (int i = 0; i < 20000; i++)
    { /* 11 ms and about 2 mm a step */
        const float a = i * 0.01f;
        const float t[3] = {0.15f + 0.2f * sinf(a), 0.33f + 0.1f * cosf(1.3f * a), 0.4f + 0.2f * sinf(0.7f * a)};
        const float h = 0.35f * sinf(0.9f * a), q[4] = {sinf(h), 0, 0, cosf(h)};
        if (!ik_arm_solve(in, 1, t, q, &o, held, 0.011f)) { CHECK(false, "no arm at step %d", i); return; }
        if (i) most = fmaxf(most, dist(o.e, was.e));
        was = o;
    }
    CHECK(most < 0.02f, "the elbow jumped %.1f mm on a hand's step of two", most * 1000);
    printf("elbow: %.1f mm at most a step\n", most * 1000);
}
static void shoulder()
{ /* the hand still, the game's stance changing at once: the forearm goes over in small steps, and gets there */
    const ik_arm_pose in = {{0.18f, 0, 0.5f}, {0.2f, 0.1f, 0.23f}, {0.2f, 0.33f, 0.15f}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}, 0};
    const float t[3] = {0.1f, 0.38f, 0.35f}, q[4] = {0, 0, 0, 1};
    for (int eased = 0; eased < 2; eased++)
    {
        ik_arm_pose o, was = in;
        float most = 0, slip = 0, held[3] = {}, sh[3] = {};
        for (int i = 0; i < 90; i++)
        { /* 30 frames a second; 16 cm at the 30th */
            const float to[3] = {i < 30 ? 0.0f : -0.10f, i < 30 ? 0.0f : -0.12f, 0.0f};
            if (eased) ik_shoulder_follow(sh, to, 1.0f / 30.0f);
            else memcpy(sh, to, 12);
            if (!ik_arm_solve(in, 1, t, q, &o, held, 1.0f / 30.0f, sh)) { CHECK(false, "no arm"); return; }
            if (i > 20) most = fmaxf(most, dist(o.e, was.e)), slip = fmaxf(slip, dist(o.w, was.w));
            was = o;
        }
        const float end[3] = {-0.10f, -0.12f, 0.0f};
        printf("stance: the elbow %.1f mm at most a frame, the wrist %.2f (%s)\n", most * 1000, slip * 1000, eased ? "eased" : "at once");
        if (eased) CHECK(most < 0.03f && slip < 0.001f && dist(sh, end) < 0.005f, "elbow %.1f mm, wrist %.1f, %.1f mm short", most * 1000, slip * 1000, dist(sh, end) * 1000);
    }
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
/* recentred at the wheel: both hands on it from where they are, it turns with them, over when one goes away */
static void recentre()
{
    rest(), g_seated = true, g_kind = 0;
    const float c[2][3] = {{-0.2f, -0.45f, -0.25f}, {0.2f, -0.45f, -0.25f}}; /* in the lap */
    memcpy(g_c, c, sizeof(c)), place(), still(90, nullptr);
    CHECK(!g_sense_wheel_hands, "hands in the lap hold the wheel: %u", (unsigned)g_sense_wheel_hands);
    g_vr_recenter_w++, still(30, nullptr);
    CHECK(g_sense_wheel_hands == 3 && abs((int)g_out[4] - 128) < 3, "recentred: hands %u, wheel %d", (unsigned)g_sense_wheel_hands, g_out[4]);
    for (int i = 0; i < 20; i++) g_c[0][1] += 0.006f, g_c[1][1] -= 0.006f, place(), step();
    CHECK(g_sense_wheel_hands == 3 && g_out[4] > 170, "turned right: %d", g_out[4]);
    at(1, 0.6f, -0.1f, -0.2f), still(60, nullptr);
    CHECK(g_sense_wheel_hands == 1 && g_sense_wheel_drawn == 1, "one hand taken away: %u, drawn %u", (unsigned)g_sense_wheel_hands, (unsigned)g_sense_wheel_drawn);
    CHECK(g_out[4] > 150, "the other one does not steer on: %d", g_out[4]);
    at(1, 0.23f, -0.45f, -0.25f), still(60, nullptr); /* back on the rim, open */
    CHECK(g_sense_wheel_hands == 3, "laid back on the wheel: %u", (unsigned)g_sense_wheel_hands);
    for (int k = 0; k < 2; k++) at(k, k ? 0.45f : -0.45f, -0.15f, -0.45f);
    still(60, nullptr);
    CHECK(!g_sense_wheel_hands && !g_sense_wheel_drawn && g_out[4] == 128, "both off: %u, drawn %u, wheel %d", (unsigned)g_sense_wheel_hands, (unsigned)g_sense_wheel_drawn, g_out[4]);
    /* sitting down: they are drawn on it from the start, and hold it once first person is there */
    g_seated = false, g_kind = -1, rest(), g_seated = true, g_kind = 0, still(20, nullptr);
    CHECK(g_sense_wheel_drawn == 3 && !g_sense_wheel_hands, "sat down: drawn %u, hands %u", (unsigned)g_sense_wheel_drawn, (unsigned)g_sense_wheel_hands);
    g_vr_seat_fp_w++, still(5, nullptr);
    CHECK(g_sense_wheel_hands == 3, "first person in the seat: %u", (unsigned)g_sense_wheel_hands);
    g_seated = false, g_kind = -1, rest();
}
/* the fingers shut into the palm and open ahead, either hand, whatever pose the game had them in; no bone gets longer */
static void fingers()
{
    enum { N = 23 }; /* 0 forearm, 1 upper arm (the parent of all), 2 hand, 3.. fingers of 4 */
    static ik_xform loc[N], obj[N], was[N];
    static int16_t b2s[N], par[N];
    const ik_cache keep = g_ik_c;
    for (int s = 0; s < 2; s++)
        for (int bent = 0; bent < 2; bent++)
        {
            memset(&g_ik_c, 0, sizeof(g_ik_c));
            const float side = s ? 1.0f : -1.0f; /* fingers +x; the thumb +y on the right hand, its palm -z... */
            float hq[4] = {0.2f, -0.3f, 0.5f, 0.7f};
            ik_qnorm(hq);
            const float *const I = hq;
            float P[N][3] = {{-0.26f, 0, 0}, {-0.55f, 0, 0}, {0, 0, 0}};
            par[0] = 1, par[1] = -1, par[2] = 0;
            for (int f = 0; f < 5; f++)
            {
                static const float Y[5] = {0.035f, 0.025f, 0.004f, -0.016f, -0.034f};
                static const float X[2][4] = {{0.025f, 0.065f, 0.098f, 0.125f}, {0.02f, 0.085f, 0.128f, 0.153f}};
                for (int j = 0; j < 4; j++)
                {
                    const int b = 3 + f * 4 + j;
                    P[b][0] = X[f > 0][j], P[b][1] = side * (f ? Y[f] * (j ? 1.0f : 0.5f) : 0.02f + 0.012f * j);
                    P[b][2] = bent && f && j > 1 ? -0.012f * (j - 1) : 0.0f; /* the palm is toward -z on both */
                    par[b] = j ? b - 1 : 2;
                    g_ik_c.fg[s][f][j] = b;
                }
                g_ik_c.fg_ok[s]++;
            }
            for (int b = 0; b < N; b++)
            {
                b2s[b] = b, obj[b] = {};
                ik_qrot(I, P[b], obj[b].pos), memcpy(obj[b].quat, I, 16);
            }
            g_ik_c.h[s] = 2;
            for (int b = 2; b < N; b++) g_ik_c.sub[s][g_ik_c.n_sub[s]++] = b;
            const int kf[3] = {1, 2, 4};
            for (int i = 0; i < 3; i++)
            {
                g_ik_c.kn[s][i] = 3 + kf[i] * 4;
                for (int j = 0; j < 4; j++) g_ik_c.fb[s][i][g_ik_c.n_fb[s][i]++] = 3 + kf[i] * 4 + j;
            }
            memcpy(was, obj, sizeof(obj));
            const float shut[3] = {1, 1, 1}, open[3] = {0, 0, 0};
            const auto check = [&](const char *what, bool closed) {
                for (int f = 1; f < 5; f++)
                {
                    const int k = 3 + f * 4 + 1;
                    float d[3], v[3];
                    for (int i = 0; i < 3; i++) d[i] = obj[k + 2].pos[i] - obj[k].pos[i];
                    ik_qrot_inv(I, d, v);
                    if (closed) CHECK(v[2] < -0.02f && v[0] < 0.02f, "%s hand %d finger %d: the last joint at %.3f %.3f %.3f of the knuckle", what, s, f, v[0], v[1], v[2]);
                    else CHECK(v[0] > 0.055f && v[2] < 0.001f, "%s hand %d finger %d: %.3f %.3f %.3f", what, s, f, v[0], v[1], v[2]);
                }
                for (int b = 3; b < N; b++)
                    CHECK(fabsf(dist(obj[b].pos, obj[par[b]].pos) - dist(was[b].pos, was[par[b]].pos)) < 1e-4f, "%s: bone %d got longer", what, b);
            };
            ik_fingers(s, shut, loc, obj, b2s, par, N, N), check("shut", true);
            ik_fingers(s, shut, loc, obj, b2s, par, N, N), check("shut twice", true);
            ik_fingers(s, open, loc, obj, b2s, par, N, N), check("open", false);
        }
    g_ik_c = keep;
}
/* what the controller feels is what the hand does */
static void curls()
{
    rest(), still(40, nullptr);
    CHECK(g_sense_curl[0][2] < 0.02f && g_sense_curl[1][1] < 0.02f, "at rest %.2f %.2f", (double)g_sense_curl[0][2], (double)g_sense_curl[1][1]);
    g_pad[0][0x12] = 255, g_pad[1][0x11] = 255, still(40, nullptr);
    CHECK(fabsf(g_sense_curl[0][2] - 0.6f) < 0.02f && fabsf(g_sense_curl[1][1] - 0.45f) < 0.02f, "laid on: grip %.2f, index %.2f", (double)g_sense_curl[0][2], (double)g_sense_curl[1][1]);
    btn(0, SB_L1), g_pad[0][8] = 255, still(40, nullptr);
    CHECK(g_sense_curl[0][0] > 0.98f && g_sense_curl[0][1] > 0.98f && g_sense_curl[0][2] > 0.98f, "a fist %.2f %.2f %.2f", (double)g_sense_curl[0][0], (double)g_sense_curl[0][1], (double)g_sense_curl[0][2]);
    btn(0, 0), g_pad[0][8] = g_pad[0][0x12] = g_pad[1][0x11] = 0, still(40, nullptr);
}
static void seat()
{ /* a car: a hand on the wheel is the game's, the other one the player's; the pedals do not aim, a grip off the wheel does */
    rest(), world(0), memset(&g_ik_c, 0, sizeof(g_ik_c));
    g_seated = true, g_kind = 0;
    const float c[2][3] = {{-0.15f, -0.25f, -0.35f}, {0.2f, 0.0f, -0.3f}}; /* the right one held up: not at rest */
    memcpy(g_c, c, sizeof(c)), place();
    g_vr_aim_until = 0;
    step(), btn(0, SB_L1);
    for (int i = 0; i < 20; i++) step();
    CHECK(g_sense_wheel_hands == 1 && !g_vr_aim_until, "one hand on the wheel: %u, aim %d", (unsigned)g_sense_wheel_hands, g_vr_aim_until != 0);
    *(uint32_t *)(uintptr_t)VR_CAM_TIME_MS += 22;
    g_posed = true, animate(), g_posed = false;
    const ik_xform l = g_obj[LH], r = g_obj[RH];
    float f[16];
    camera(g_head, f), ik_cam_publish(f, g_head);
    ik_ped_dh_hook(nullptr, (void *)g_ped, 0, nullptr, 0, 0);
    /* it is handed over in a fifth of a second, not at once: each frame nearer the wheel, then the game's own to the bit */
    float far0 = dist(l.pos, g_obj[LH].pos), most = 0.0f;
    for (int i = 0; i < 30; i++)
    {
        *(uint32_t *)(uintptr_t)VR_CAM_TIME_MS += 22;
        g_posed = true, animate(), g_posed = false, step(), ik_cam_publish(f, g_head);
        ik_ped_dh_hook(nullptr, (void *)g_ped, 0, nullptr, 0, 0);
        const float now = dist(l.pos, g_obj[LH].pos);
        most = fmaxf(most, fabsf(now - far0)), far0 = now;
    }
    CHECK(most < 0.12f, "the hand jumps %.0f mm on its way to the wheel", most * 1000);
    CHECK(!memcmp(&l, &g_obj[LH], sizeof(l)) && memcmp(&r, &g_obj[RH], sizeof(r)), "in a car: left kept %d, right moved %d",
          !memcmp(&l, &g_obj[LH], sizeof(l)), memcmp(&r, &g_obj[RH], sizeof(r)) != 0);
    btn(0, 0), at(1, 0.5f, -0.2f, -0.3f), btn(1, SB_R1), step();
    CHECK(g_sense_wheel_hands == 0 && g_vr_aim_until, "a shot from the car: wheel %u, aim %d", (unsigned)g_sense_wheel_hands, g_vr_aim_until != 0);
    btn(1, 0), g_seated = false, g_kind = -1;
}
int main()
{
    solver();
    glide();
    shoulder();
    world(0);
    gestures();
    recentre();
    curls();
    fingers();
    haptics();
    driving();
    g_posed = true, arms(0), arms(2.1f), g_posed = false;
    unposed();
    weapon();
    seat();
    puts(g_fail ? "hands: FAILED" : "hands: ok");
    return g_fail != 0;
}
