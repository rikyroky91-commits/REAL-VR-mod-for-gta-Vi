/* sense.inc: PS VR2 Sense controllers in VR (M1), on unless /data/vivr/ps5-fg-sense-off.
 *
 * The VR thread (sense_tick, once a refresh after the flip, VR running): opens both controllers for the foreground user
 * (libScePad types 3 = left, 4 = right; Ghost-VR's psvr2.c), registers each with the tracker next to the headset
 * (sceVrTracker2RegisterDevice 2 = left, 1 = right; their poses come with the hands), reads their state every refresh
 * and publishes it. The game's pad read (sense_apply, first in menu_pad_hook) adds it to the DualSense's data, so the
 * Sense controllers play the game, the menu and Options' recentre alongside the DualSense (console 2026-12-07: with the
 * DualSense switched off mid-game the game keeps reading - answer 0, connected 0 - with no pause or disconnect screen;
 * it cannot be started without one).
 *
 * The Sense controllers have no D-pad, touchpad or PS button the game sees, so:
 *   L3 + R3 held together: the right stick is the D-pad, and the hold is the touchpad - let go soon with no tilt, the
 *     game gets a touchpad tap (the map); held MENU_TP_HOLD_NS, VIVR's menu opens or shuts (menu_pad_hook's own
 *     touchpad handling). L3 / R3 themselves do not reach the game until both are let go.
 *   the menu open: either stick moves through it as the D-pad.
 *   on foot: the right stick's x is a snap turn (vr.inc vr_snap_step, VR_SNAP_FLAG degrees a step), its y the game's.
 * L2 / R2 are the analog triggers' (on past 55 %, off under 40 %, PS5XR's): the controllers' own bits trip on a light
 * touch. A controller the system holds (top bit: room setup, the PS button's menus) adds nothing.
 *
 * /data/vivr/ps5-fg-sense-log: SENSE_LOG once a second (the game's own read, each controller's state and pose) and the
 * state's bytes whenever its buttons, touches or connection change (at most SENSE_DUMPS a launch). Tracker calls stay
 * on this thread (vr_head_publish's note: GetResult from GTA's threads raised late flips) and none while head_direct
 * has GTA's camera thread asking the tracker itself. Controllers stay open and registered for the launch once opened
 * (no unregister bound yet). */
#define SENSE_OFF_FLAG VIVR_DIR "ps5-fg-sense-off"
#define SENSE_LOG_FLAG VIVR_DIR "ps5-fg-sense-log"
#define SENSE_LASER_OFF_FLAG VIVR_DIR "ps5-fg-sense-laser-off"
#define SENSE_WHEEL_OFF_FLAG VIVR_DIR "ps5-fg-sense-wheel-off"
#define SENSE_GESTURES_OFF_FLAG VIVR_DIR "ps5-fg-sense-gestures-off"
#define SENSE_HAPTICS_OFF_FLAG VIVR_DIR "ps5-fg-sense-haptics-off"
#define SENSE_SPHERES_OFF_FLAG VIVR_DIR "ps5-fg-sense-spheres-off"
#define SENSE_CROUCH_OFF_FLAG VIVR_DIR "ps5-fg-vr-crouch-off"
#define SENSE_LOG VIVR_DIR "ps5-sense.txt"
#define SENSE_DUMPS 400u
#define SB_L2 0x100u
#define SB_R2 0x200u
#define SB_L1 0x400u
#define SB_R1 0x800u
#define SB_TRIANGLE 0x1000u
#define SB_CIRCLE 0x2000u
#define SB_CROSS 0x4000u
#define SB_SQUARE 0x8000u
#define SB_L3 0x2u
#define SB_R3 0x4u
#define SB_UP 0x10u
#define SB_RIGHT 0x20u
#define SB_DOWN 0x40u
#define SB_LEFT 0x80u
#define SB_TOUCHPAD 0x100000u
#define SENSE_TRIG_ON 140u  /* 55 % */
#define SENSE_TRIG_OFF 102u /* 40 % */
#define SENSE_DPAD_TILT 64  /* of 128: a stick past this is a D-pad press */

extern "C" int32_t scePadVrControllerReadState(int32_t handle, void *data);
extern "C" int32_t scePadSetVibration(int32_t handle, const void *param);

struct sense_vib_param
{
    uint8_t large;
    uint8_t small;
};

/* Updated by menu.inc so sense_hands_fill and sense_tick know if the floating VR menu is open. */
static volatile bool g_sense_menu_open = false;

/* Lock-free one-shot haptic pulse queue per hand (drained on VR thread in sense_tick). */
static volatile uint32_t g_sense_hap_val[2] = {0u, 0u};
static volatile uint32_t g_sense_hap_seq[2] = {0u, 0u};
static void sense_haptic_pulse(int hand, uint8_t large, uint8_t small, uint32_t ms)
{
    if (hand < 0 || hand > 1)
        return;
    if (ms > 1000u)
        ms = 1000u;
    const uint32_t packed = (uint32_t)large | ((uint32_t)small << 8) | (ms << 16);
    __atomic_store_n(&g_sense_hap_val[hand], packed, __ATOMIC_RELAXED);
    __atomic_add_fetch(&g_sense_hap_seq[hand], 1u, __ATOMIC_RELEASE);
}

struct sense_snap
{
    uint64_t t;           /* tsc of the read; 0: none */
    bool ok[2];           /* connected and not held by the system */
    uint32_t buttons[2];  /* DualSense bit values, the top bit dropped */
    uint8_t stick[2][2];  /* x, y: 0 .. 255, 128 centred */
    uint8_t trig[2];      /* the controller's trigger, 0 .. 255 */
};
static sense_snap g_sense_s[2];
static uint32_t g_sense_seq = 0; /* the even / odd pair hotas.inc publishes with: g_sense_s[seq & 1] is stable */
static volatile bool g_sense_on = false, g_sense_log = false;
static sense_aim_snap g_sense_aim[2];
static uint32_t g_sense_aim_seq = 0;
static bool sense_aim_get(sense_aim_snap *out)
{
    if (!g_sense_on || !out)
        return false;
    const uint32_t n = __atomic_load_n(&g_sense_aim_seq, __ATOMIC_ACQUIRE);
    if (!n)
        return false;
    const sense_aim_snap a = g_sense_aim[n & 1u];
    if (!a.t || TSC_NS(a.t, tsc()) > 200000000ull || !a.ok[1])
        return false;
    *out = a;
    return true;
}
static bool sense_aim_get_any(sense_aim_snap *out)
{
    if (!g_sense_on || !out)
        return false;
    const uint32_t n = __atomic_load_n(&g_sense_aim_seq, __ATOMIC_ACQUIRE);
    if (!n)
        return false;
    const sense_aim_snap a = g_sense_aim[n & 1u];
    if (!a.t || TSC_NS(a.t, tsc()) > 200000000ull || (!a.ok[0] && !a.ok[1]))
        return false;
    *out = a;
    return true;
}
static bool sense_right_aim_ok(void)
{
    sense_aim_snap a;
    return sense_aim_get(&a);
}
static bool sense_menu_hover(float *v_out)
{
    sense_aim_snap a;
    if (!sense_aim_get(&a) || !a.menu_hit)
        return false;
    if (v_out)
        *v_out = a.menu_v;
    return true;
}
static volatile bool g_sense_tp_cancel = false; /* this read: the layer's touchpad hold is not a tap (menu_pad_hook) */
static volatile int32_t g_sense_ds_rc = 0;      /* the game's last scePadReadState answer */
static volatile uint8_t g_sense_ds_conn = 0;    /* ... its ScePadData connected byte (+0x4c) */
static volatile uint32_t g_sense_ds_reads = 0, g_sense_folds = 0;

/* the controllers' poses (M3), asked of the tracker every refresh for the time the head's render pose is predicted for
 * (vr_head_publish's VR_RENDER_AHEAD_US), kept SENSE_POSE_RING deep: each eye pair takes the pose of its own display
 * time from them (vr_record_pair -> sense_hands_fill), so the controllers move every refresh, not every game frame */
#define SENSE_HANDS_OFF_FLAG VIVR_DIR "ps5-fg-sense-hands-off"
#define SENSE_POSE_RING 16u
struct sense_pose_snap
{
    uint64_t t;  /* tsc of the reads; 0: none */
    uint64_t at; /* the process time (us) the poses are for */
    bool ok[2];  /* tracked */
    float pos[2][3], quat[2][4];
};
static sense_pose_snap g_sense_p[SENSE_POSE_RING];
static uint32_t g_sense_pseq = 0; /* the newest is g_sense_p[g_sense_pseq % SENSE_POSE_RING]; 0: none yet */
static volatile bool g_sense_hands = true; /* not SENSE_HANDS_OFF_FLAG */
/* sceVrTracker2GetResult for handle h at process time time_us (the head's param and result layout, vr_head_pose):
 * its answer; *tracked its +0x4 */
static int sense_pose(int32_t h, uint64_t time_us, uint32_t *tracked, float pos[3], float quat[4])
{
    struct
    {
        uint32_t size;
        int32_t handle;
        uint32_t flags;
        uint32_t pad;
        uint64_t time;
        uint64_t reserved;
    } tp = {};
    tp.size = sizeof(tp);
    tp.handle = h;
    tp.time = time_us;
    alignas(16) uint8_t tr[0x400];
    memset(tr, 0, sizeof(tr));
    const int trc = g_vr.trk_result(&tp, tr);
    memcpy(tracked, tr + 0x04, 4);
    memcpy(pos, tr + 0x60, 12);
    memcpy(quat, tr + 0x70, 16);
    return trc;
}

/* in two lines of 0x34 bytes: dlog cut a whole line short after 75 bytes (console 2026-12-07) */
static void sense_dump(int side, const uint8_t *st)
{
    for (int half = 0; half < 2; half++)
    {
        char hex[0x34 * 3 + 1];
        int at = 0;
        for (int i = half * 0x34; i < (half + 1) * 0x34; i++)
            at += snprintf(hex + at, sizeof(hex) - (size_t)at, "%02x%s", st[i], (i & 15) == 15 ? "|" : " ");
        dlog(SENSE_LOG, "state %s +%02x: %s\n", side ? "right" : "left", half * 0x34, hex);
    }
}

static void sense_tick(void)
{
    static int32_t s_h[2] = {-1, -1}, s_open_rc[2] = {1, 1}, s_read_rc[2] = {1, 1};
    static bool s_reg[2] = {false, false};
    static uint64_t s_next_open = 0, s_next_log = 0;
    static uint32_t s_dumps = 0;
    alignas(16) static uint8_t s_last[2][0x68];
    const bool on = !sw_on(SENSE_OFF_FLAG);
    if (on != g_sense_on)
        flog(VR_LOG, "sense: the Sense controllers %s\n", on ? "on" : "off (ps5-fg-sense-off)");
    g_sense_on = on;
    g_sense_log = on && sw_on(SENSE_LOG_FLAG);
    if (!on)
        return;
    const uint64_t now = tsc();
    if (now >= s_next_open)
    { /* open (again) what is not open, every 2 s: a controller switched on later is taken then */
        s_next_open = now + NS_TO_TSC(2000000000ull);
        int32_t user = -1;
        const int32_t urc = sceUserServiceGetForegroundUser(&user);
        for (int k = 0; k < 2; k++)
        {
            if (s_h[k] >= 0)
                continue;
            const int32_t type = k ? 4 : 3;
            int32_t h = scePadOpen(user, type, 0, nullptr);
            const int32_t orc = h;
            if ((uint32_t)h == 0x80920004u) /* already open: its handle */
                h = scePadGetHandle(user, type, 0);
            if (h != s_open_rc[k])
                flog(VR_LOG, "sense: %s scePadOpen(user %#x (rc %#x), type %d) -> %#x, handle %#x\n",
                     k ? "right" : "left", (unsigned)user, (unsigned)urc, (int)type, (unsigned)orc, (unsigned)h);
            s_open_rc[k] = h;
            if (h < 0)
                continue;
            s_h[k] = h;
            s_read_rc[k] = 1;
            if (!g_vr_head_direct)
            { /* next to the headset's RegisterDevice(0, hmd) */
                const int rrc = g_vr.trk_register(k ? 1 : 2, h);
                s_reg[k] = rrc == 0;
                flog(VR_LOG, "sense: %s sceVrTracker2RegisterDevice(%d, %#x) -> %#x\n", k ? "right" : "left", k ? 1 : 2,
                     (unsigned)h, (unsigned)rrc);
            }
        }
    }
    sense_snap sn = {};
    sn.t = now;
    uint8_t touch[2] = {0, 0};
    alignas(16) uint8_t st[2][0x68];
    for (int k = 0; k < 2; k++)
    {
        memset(st[k], 0, sizeof(st[k]));
        if (s_h[k] < 0)
            continue;
        const int32_t rc = scePadVrControllerReadState(s_h[k], st[k]);
        if (rc != s_read_rc[k])
            flog(VR_LOG, "sense: %s scePadVrControllerReadState(%#x) -> %#x\n", k ? "right" : "left", (unsigned)s_h[k],
                 (unsigned)rc);
        s_read_rc[k] = rc;
        if (rc != 0)
        {
            if ((uint32_t)rc == 0x80920003u) /* not a handle (any more): open again */
                s_h[k] = -1, s_open_rc[k] = 1, s_reg[k] = false;
            continue;
        }
        uint32_t b, tb;
        memcpy(&b, st[k], 4);
        memcpy(&tb, st[k] + 0x0c, 4);
        sn.ok[k] = (st[k][0x40] & 1u) && !(b & 0x80000000u);
        sn.buttons[k] = b & 0x7fffffffu;
        sn.stick[k][0] = st[k][4], sn.stick[k][1] = st[k][5];
        sn.trig[k] = st[k][8] > st[k][9] ? st[k][8] : st[k][9];
        touch[k] = tb != 0;
        /* the whole state when its buttons, touches or connection change - not while the system holds it (room
         * setup, the PS button), which spent the whole allowance on touches before the game had them (2026-12-07) */
        if (g_sense_log && s_dumps < SENSE_DUMPS && sn.ok[k] &&
            (memcmp(st[k], s_last[k], 4) != 0 || memcmp(st[k] + 0x0c, s_last[k] + 0x0c, 8) != 0 ||
             st[k][0x40] != s_last[k][0x40] || st[k][0x41] != s_last[k][0x41]))
        {
            s_dumps++;
            sense_dump(k, st[k]);
            if (s_dumps == SENSE_DUMPS)
                dlog(SENSE_LOG, "state dumps: %u, no more this launch\n", SENSE_DUMPS);
        }
        memcpy(s_last[k], st[k], sizeof(s_last[k]));
    }
    const uint32_t q = __atomic_load_n(&g_sense_seq, __ATOMIC_RELAXED) + 1u;
    g_sense_s[q & 1u] = sn;
    __atomic_store_n(&g_sense_seq, q, __ATOMIC_RELEASE);

    /* Sense controller haptics (VR thread only): native GTA VI audio haptics + queued pulses (+ trigger fallback). */
    {
        static uint32_t s_hap_seen[2] = {0u, 0u};
        static uint64_t s_hap_until[2] = {0u, 0u};
        static uint8_t s_hap_l[2] = {0u, 0u}, s_hap_s[2] = {0u, 0u};
        static uint8_t s_vib_last_l[2] = {0u, 0u}, s_vib_last_s[2] = {0u, 0u};
        static float s_game_hap = 0.0f;
        const bool hap_on = !sw_on(SENSE_HAPTICS_OFF_FLAG);
        const uint32_t game_hap = __atomic_exchange_n(&g_hap_sense_milli, 0u, __ATOMIC_RELAXED);
        s_game_hap = fmaxf((float)game_hap, s_game_hap * 0.72f);
        uint8_t gl = 0, gs = 0;
        if (!g_sense_menu_open && hap_on && s_game_hap > 30.0f)
        {
            const float norm = fminf(1.0f, (s_game_hap - 30.0f) / 620.0f);
            gl = (uint8_t)lroundf(norm * 255.0f * 0.75f);
            gs = (uint8_t)lroundf(norm * 255.0f);
        }
        const bool firing_foot = !g_hap_audio_hooked && !g_sense_menu_open && !vr_seated() && sn.ok[1] &&
                                 sn.trig[1] > SENSE_TRIG_ON;
        for (int k = 0; k < 2; k++)
        {
            const uint32_t seq = __atomic_load_n(&g_sense_hap_seq[k], __ATOMIC_ACQUIRE);
            if (seq != s_hap_seen[k])
            {
                s_hap_seen[k] = seq;
                const uint32_t packed = __atomic_load_n(&g_sense_hap_val[k], __ATOMIC_RELAXED);
                s_hap_l[k] = (uint8_t)(packed & 0xffu);
                s_hap_s[k] = (uint8_t)((packed >> 8) & 0xffu);
                const uint32_t ms = (packed >> 16) & 0xffffu;
                s_hap_until[k] = now + NS_TO_TSC((uint64_t)ms * 1000000ull);
            }
            uint8_t wl = 0, ws = 0;
            if (hap_on && s_h[k] >= 0 && sn.ok[k])
            {
                if (now < s_hap_until[k])
                    wl = s_hap_l[k], ws = s_hap_s[k];
                if (gl > wl)
                    wl = gl;
                if (gs > ws)
                    ws = gs;
                if (k == 1 && firing_foot)
                {
                    if (180u > wl)
                        wl = 180u;
                    if (220u > ws)
                        ws = 220u;
                }
            }
            if (s_h[k] >= 0 && (wl != s_vib_last_l[k] || ws != s_vib_last_s[k]))
            {
                sense_vib_param vp = {wl, ws};
                scePadSetVibration(s_h[k], &vp);
                s_vib_last_l[k] = wl;
                s_vib_last_s[k] = ws;
            }
        }
    }
    g_sense_hands = !sw_on(SENSE_HANDS_OFF_FLAG);
    if (g_sense_hands && !g_vr_head_direct)
    { /* the poses, for the render pose's time */
        sense_pose_snap ps = {};
        ps.t = now;
        const uint64_t at = sceKernelGetProcessTime() + VR_RENDER_AHEAD_US;
        ps.at = at;
        for (int k = 0; k < 2; k++)
        {
            uint32_t tracked = 0;
            if (s_reg[k] && sn.ok[k] && sense_pose(s_h[k], at, &tracked, ps.pos[k], ps.quat[k]) == 0 && tracked)
            {
                float *const qk = ps.quat[k];
                const float l = sqrtf(qk[0] * qk[0] + qk[1] * qk[1] + qk[2] * qk[2] + qk[3] * qk[3]);
                if (l > 0.5f)
                {
                    for (int i = 0; i < 4; i++)
                        qk[i] /= l;
                    ps.ok[k] = true;
                }
            }
        }
        const uint32_t pq = __atomic_load_n(&g_sense_pseq, __ATOMIC_RELAXED) + 1u;
        g_sense_p[pq % SENSE_POSE_RING] = ps;
        __atomic_store_n(&g_sense_pseq, pq, __ATOMIC_RELEASE);
    }

    if (!g_sense_log || now < s_next_log)
        return;
    s_next_log = now + NS_TO_TSC(1000000000ull);
    dlog(SENSE_LOG, "DualSense: game reads %u, last answer %#x, connected %u; folds %u\n", (unsigned)g_sense_ds_reads,
         (unsigned)g_sense_ds_rc, (unsigned)g_sense_ds_conn, (unsigned)g_sense_folds);
    for (int k = 0; k < 2; k++)
    {
        if (s_h[k] < 0)
            continue;
        char pose[160] = "not registered";
        if (s_reg[k] && !g_vr_head_direct)
        { /* the pose now */
            uint32_t tracked = 0;
            float f[7];
            const int trc = sense_pose(s_h[k], sceKernelGetProcessTime(), &tracked, f, f + 3);
            snprintf(pose, sizeof(pose), "pose %#x tracked %u pos %.3f %.3f %.3f quat %.3f %.3f %.3f %.3f", (unsigned)trc,
                     (unsigned)tracked, (double)f[0], (double)f[1], (double)f[2], (double)f[3], (double)f[4], (double)f[5],
                     (double)f[6]);
        }
        dlog(SENSE_LOG, "%s %#x: %s, buttons %#x touch %u stick %u %u trigger %u | %s\n", k ? "right" : "left",
             (unsigned)s_h[k], sn.ok[k] ? "connected" : "not connected / held by the system", (unsigned)sn.buttons[k],
             (unsigned)touch[k], (unsigned)sn.stick[k][0], (unsigned)sn.stick[k][1], (unsigned)sn.trig[k], pose);
    }
}

/* a stick as a D-pad press: the axis pushed furthest, past SENSE_DPAD_TILT; 0 when neither is */
static uint32_t sense_dpad(uint8_t x, uint8_t y)
{
    const int dx = (int)x - 128, dy = (int)y - 128; /* y down */
    const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (ax < SENSE_DPAD_TILT && ay < SENSE_DPAD_TILT)
        return 0;
    if (ax >= ay)
        return dx < 0 ? SB_LEFT : SB_RIGHT;
    return dy < 0 ? SB_UP : SB_DOWN;
}

/* the game's pad read (menu_pad_hook, first, before its own buttons are read): the Sense controllers added to the
 * DualSense's data like hotas_apply - buttons added, a stick taken where the Sense's is pushed further, the larger
 * trigger - and the data marked connected; the L3 + R3 layer and the menu's D-pad (above). Memory only: no library
 * calls on the game's thread */
static void sense_apply(int32_t rc, uint8_t *d, bool menu_open)
{
    static bool s_layer = false, s_tilted = false, s_trig[2] = {false, false};
    __atomic_add_fetch(&g_sense_ds_reads, 1u, __ATOMIC_RELAXED);
    g_sense_ds_rc = rc;
    g_sense_tp_cancel = false;
    if (rc != 0 || !d)
        return;
    g_sense_ds_conn = d[0x4c];
    const uint32_t n = __atomic_load_n(&g_sense_seq, __ATOMIC_ACQUIRE);
    const sense_snap s = n ? g_sense_s[n & 1u] : sense_snap{};
    if (!g_sense_on || !s.t || TSC_NS(s.t, tsc()) > 200000000ull || (!s.ok[0] && !s.ok[1]))
    { /* off, none, stale (VR stopped), or both held by the system / switched off */
        s_layer = false, s_trig[0] = s_trig[1] = false;
        return;
    }
    uint32_t sb = 0;
    for (int k = 0; k < 2; k++)
    {
        if (!s.ok[k])
        {
            s_trig[k] = false;
            continue;
        }
        sb |= s.buttons[k] & ~(SB_L2 | SB_R2);
        s_trig[k] = s_trig[k] ? s.trig[k] > SENSE_TRIG_OFF : s.trig[k] > SENSE_TRIG_ON;
        if (s_trig[k])
            sb |= k ? SB_R2 : SB_L2;
    }
    const bool l3 = s.ok[0] && (s.buttons[0] & SB_L3), r3 = s.ok[1] && (s.buttons[1] & SB_R3);
    if (!s_layer && l3 && r3)
        s_layer = true, s_tilted = false;
    else if (s_layer && !l3 && !r3)
        s_layer = false;
    bool right_stick = true;
    if (s_layer)
    {
        sb &= ~(SB_L3 | SB_R3);
        right_stick = false;
        const uint32_t dp = s.ok[1] ? sense_dpad(s.stick[1][0], s.stick[1][1]) : 0u;
        sb |= dp;
        /* the touchpad while untilted; the read the stick first tilts it stays down once more, marked not a tap
         * (menu_pad_hook counts it as a chord), so using the D-pad never opens the map */
        const bool first_tilt = dp && !s_tilted;
        s_tilted = s_tilted || dp;
        if (!s_tilted || first_tilt)
            sb |= SB_TOUCHPAD;
        g_sense_tp_cancel = first_tilt;
    }
    else if (menu_open)
    { /* the menu reads the D-pad only */
        for (int k = 0; k < 2; k++)
            if (s.ok[k])
                sb |= sense_dpad(s.stick[k][0], s.stick[k][1]);
    }
    /* Phase 1 6DoF Sense interactions (memory only — no syscalls on GTA's thread) */
    const uint64_t now_tsc = tsc();
    sense_aim_snap aim = {};
    const uint32_t an = __atomic_load_n(&g_sense_aim_seq, __ATOMIC_ACQUIRE);
    const bool have_aim = an && ((aim = g_sense_aim[an & 1u]).t != 0) && TSC_NS(aim.t, now_tsc) <= 200000000ull;
    static bool s_prev_trig0 = false, s_prev_trig1 = false, s_prev_l1 = false, s_prev_r1 = false;
    static bool s_prev_two_handed = false;
    static bool s_wheel_grab = false, s_wheel1_grab = false, s_fstick_grab = false;
    static float s_wheel_ref = 0.0f, s_wheel1_ref = 0.0f, s_fstick_ref[2] = {0.0f, 0.0f};
    static bool s_crouched = false;
    static uint64_t s_face_l1_t = 0;
    static bool s_face_map_fired = false;
    static uint64_t s_mag_until = 0;
    static uint64_t s_pulse_up = 0, s_pulse_right = 0, s_pulse_left = 0, s_pulse_circle = 0;
    static uint64_t s_pulse_triangle = 0, s_pulse_square = 0, s_pulse_l3 = 0, s_pulse_l1 = 0, s_pulse_tp = 0;
    static uint64_t s_sprint_until = 0, s_menu_chord_until = 0;
    static uint64_t s_cd_phone = 0, s_cd_reload = 0, s_cd_melee = 0, s_cd_menu = 0, s_cd_door = 0;
    static uint64_t s_cd_jump = 0, s_cd_interact = 0, s_cd_grenade = 0, s_cd_holster = 0, s_cd_radio = 0, s_cd_horn = 0;
    const bool l1_held = s.ok[0] && (s.buttons[0] & SB_L1);
    const bool r1_held = s.ok[1] && (s.buttons[1] & SB_R1);
    /* Refresh VR_AIM_SENSE firing window immediately on Sense L2/R2 pull (zero 1-frame trigger lag). */
    if (!menu_open && ((s.ok[0] && s.trig[0] > 0.12f) || (s.ok[1] && s.trig[1] > 0.12f)))
        __atomic_store_n(&g_vr_aim_until, now_tsc + NS_TO_TSC(500000000ull), __ATOMIC_RELAXED);
    const bool l1_edge = l1_held && !s_prev_l1;
    const bool r1_edge = r1_held && !s_prev_r1;
    const bool trig0_edge = s_trig[0] && !s_prev_trig0;
    const bool trig1_edge = s_trig[1] && !s_prev_trig1;
    const bool prev_l1_held = s_prev_l1;
    s_prev_l1 = l1_held;
    s_prev_r1 = r1_held;
    s_prev_trig0 = s_trig[0];
    s_prev_trig1 = s_trig[1];
    const bool seated_now = vr_seated();
    const int veh_kind = seated_now ? hotas_kind(vr_vehicle()) : -1;
    const bool gestures_on = !sw_on(SENSE_GESTURES_OFF_FLAG);
    /* Anywhere: Overhead quick VR menu toggle (both hands raised + L1 + R1) */
    if (gestures_on && have_aim && aim.ok[0] && aim.ok[1] && aim.c[0][1] > 0.22f && aim.c[1][1] > 0.22f &&
        ((l1_edge && r1_held) || (r1_edge && l1_held)) && now_tsc >= s_cd_menu)
    {
        s_menu_chord_until = now_tsc + NS_TO_TSC(120000000ull);
        s_cd_menu = now_tsc + NS_TO_TSC(1000000000ull);
        sense_haptic_pulse(0, 50, 150, 55);
        sense_haptic_pulse(1, 50, 150, 55);
    }
    /* Physical VR crouch / car duck (opt-out: ps5-fg-vr-crouch-off) */
    if (!menu_open && !g_vr_cf_flying && !g_vr_pos_reref && g_vr_6dof_ref[1] != 0.0f && !sw_on(SENSE_CROUCH_OFF_FLAG))
    {
        const float drop = g_vr_6dof_ref[1] - g_vr_head_y;
        if (!seated_now)
        {
            if (drop > 0.28f && !s_crouched)
            {
                s_crouched = true;
                s_pulse_l3 = now_tsc + NS_TO_TSC(120000000ull);
                sense_haptic_pulse(0, 25, 80, 35);
            }
            else if (drop < 0.16f && s_crouched)
            {
                s_crouched = false;
                s_pulse_l3 = now_tsc + NS_TO_TSC(120000000ull);
                sense_haptic_pulse(0, 20, 70, 30);
            }
        }
        else
        {
            s_crouched = false;
            if (veh_kind == 0 && drop > 0.22f)
                sb |= SB_CROSS;
        }
    }
    else
        s_crouched = false;
    /* Menu laser trigger click (R2 = select, L2 = back) */
    if (menu_open && have_aim && aim.ok[1] && aim.menu_hit)
    {
        if (s_trig[1])
        {
            sb |= SB_CROSS;
            sb &= ~SB_R2;
        }
        if (trig1_edge)
            sense_haptic_pulse(1, 40, 140, 45);
    }
    if (menu_open && have_aim && aim.ok[0])
    {
        if (s_trig[0])
        {
            sb |= SB_CIRCLE;
            sb &= ~SB_L2;
        }
        if (trig0_edge)
            sense_haptic_pulse(0, 35, 120, 40);
    }
    /* Two-handed stabilization grip suppresses L1 weapon wheel (including hipfire) + subtle grab haptic */
    const bool two_h_now = !menu_open && !seated_now && have_aim && aim.two_handed;
    if (two_h_now)
    {
        sb &= ~SB_L1;
        if (!s_prev_two_handed)
        {
            sense_haptic_pulse(0, 25, 95, 35);
            sense_haptic_pulse(1, 25, 95, 35);
        }
    }
    s_prev_two_handed = two_h_now;
    /* Vehicle VR gestures: virtual steering wheel (2-hand / 1-hand), left-door exit, radio dial, horn & flight stick */
    bool wheel_steer = false, fstick_steer = false;
    uint8_t wheel_x = 128, fstick_x = 128, fstick_y = 128;
    const bool wheel_on = !menu_open && seated_now && veh_kind == 0 && !sw_on(SENSE_WHEEL_OFF_FLAG);
    if (wheel_on && have_aim && aim.ok[0] && aim.ok[1] && l1_held && r1_held &&
        aim.c[0][2] < -0.10f && aim.c[1][2] < -0.10f)
    {
        const float theta = atan2f(aim.c[0][1] - aim.c[1][1], aim.c[1][0] - aim.c[0][0]);
        if (!s_wheel_grab)
        {
            s_wheel_grab = true;
            s_wheel_ref = theta;
            sense_haptic_pulse(0, 35, 110, 40);
            sense_haptic_pulse(1, 35, 110, 40);
        }
        float delta = theta - s_wheel_ref;
        if (delta > 3.14159265f)
            delta -= 6.2831853f;
        else if (delta < -3.14159265f)
            delta += 6.2831853f;
        const float dz = 0.07f; /* ~4 deg deadzone */
        if (fabsf(delta) < dz)
            delta = 0.0f;
        else
            delta = delta > 0.0f ? delta - dz : delta + dz;
        const float norm = fmaxf(-1.0f, fminf(1.0f, delta / 1.08f));
        wheel_x = (uint8_t)(128 + (int)lroundf(norm * 127.0f));
        wheel_steer = true;
        s_wheel1_grab = false;
        sb &= ~(SB_L1 | SB_R1);
    }
    else
    {
        s_wheel_grab = false;
        /* One-handed virtual steering (left hand forward + L1, right hand free for drive-by shooting) */
        if (wheel_on && have_aim && aim.ok[0] && l1_held && !r1_held && aim.c[0][2] < -0.12f && aim.c[0][0] > -0.30f)
        {
            if (!s_wheel1_grab)
            {
                s_wheel1_grab = true;
                s_wheel1_ref = aim.c[0][0];
                sense_haptic_pulse(0, 30, 95, 35);
            }
            float dx = aim.c[0][0] - s_wheel1_ref;
            if (fabsf(dx) < 0.015f)
                dx = 0.0f;
            else
                dx = dx > 0.0f ? dx - 0.015f : dx + 0.015f;
            const float norm = fmaxf(-1.0f, fminf(1.0f, dx / 0.18f));
            wheel_x = (uint8_t)(128 + (int)lroundf(norm * 127.0f));
            wheel_steer = true;
            sb &= ~SB_L1;
        }
        else
            s_wheel1_grab = false;
    }
    if (!menu_open && seated_now && veh_kind == 0 && gestures_on && have_aim)
    {
        /* Left-door exit vehicle (△) */
        if (!r1_held && l1_edge && aim.ok[0] && aim.c[0][0] < -0.32f && aim.c[0][2] < -0.08f && now_tsc >= s_cd_door)
        {
            s_pulse_triangle = now_tsc + NS_TO_TSC(120000000ull);
            s_cd_door = now_tsc + NS_TO_TSC(1000000000ull);
            sb &= ~SB_L1;
            sense_haptic_pulse(0, 60, 150, 55);
        }
        /* Dashboard radio dial (D-pad Left) */
        if (!l1_held && r1_edge && aim.ok[1] && aim.c[1][0] > 0.10f && aim.c[1][0] < 0.36f && aim.c[1][2] < -0.28f &&
            aim.c[1][1] < -0.08f && now_tsc >= s_cd_radio)
        {
            s_pulse_left = now_tsc + NS_TO_TSC(120000000ull);
            s_cd_radio = now_tsc + NS_TO_TSC(500000000ull);
            sb &= ~SB_R1;
            sense_haptic_pulse(1, 35, 130, 35);
        }
        /* Steering wheel center horn (L3) */
        if (!s_trig[0] && !s_trig[1] && now_tsc >= s_cd_horn)
        {
            for (int k = 0; k < 2; k++)
            {
                if (aim.ok[k] && fabsf(aim.c[k][0]) < 0.14f && aim.c[k][2] < -0.22f && aim.c[k][1] > -0.24f &&
                    aim.c[k][1] < 0.06f && -aim.vel[k][2] > 1.4f)
                {
                    s_pulse_l3 = now_tsc + NS_TO_TSC(150000000ull);
                    s_cd_horn = now_tsc + NS_TO_TSC(600000000ull);
                    sense_haptic_pulse(k, 110, 180, 90);
                    break;
                }
            }
        }
    }
    /* Aircraft virtual VR flight stick (right hand forward + R1) */
    if (!menu_open && seated_now && veh_kind > 0 && !sw_on(SENSE_WHEEL_OFF_FLAG) && have_aim && aim.ok[1] && r1_held &&
        aim.c[1][2] < -0.10f)
    {
        if (!s_fstick_grab)
        {
            s_fstick_grab = true;
            s_fstick_ref[0] = aim.c[1][0];
            s_fstick_ref[1] = aim.c[1][2];
            sense_haptic_pulse(1, 40, 120, 45);
        }
        const float rx = fmaxf(-1.0f, fminf(1.0f, (aim.c[1][0] - s_fstick_ref[0]) / 0.16f));
        const float py = fmaxf(-1.0f, fminf(1.0f, (aim.c[1][2] - s_fstick_ref[1]) / 0.14f));
        fstick_x = (uint8_t)(128 + (int)lroundf(rx * 127.0f));
        fstick_y = (uint8_t)(128 + (int)lroundf(py * 127.0f));
        fstick_steer = true;
        sb &= ~SB_R1;
    }
    else
        s_fstick_grab = false;
    /* Natural AAA VR gestures on foot */
    if (!menu_open && !seated_now && have_aim && gestures_on)
    {
        /* Enter vehicle (△): both hands forward + simultaneous L1 + R1 tap */
        if (aim.ok[0] && aim.ok[1] && !s_trig[0] && !s_trig[1] && !aim.two_handed &&
            aim.c[0][2] < -0.25f && aim.c[1][2] < -0.25f &&
            ((l1_edge && r1_held) || (r1_edge && l1_held)) && now_tsc >= s_cd_door)
        {
            s_pulse_triangle = now_tsc + NS_TO_TSC(120000000ull);
            s_cd_door = now_tsc + NS_TO_TSC(1000000000ull);
            sb &= ~(SB_L1 | SB_R1);
            sense_haptic_pulse(0, 60, 150, 55);
            sense_haptic_pulse(1, 60, 150, 55);
        }
        /* Face zone left-hand L1: short tap = Phone (D-pad Up), hold 0.45 s = Quick Map (Touchpad) */
        const bool left_face = aim.ok[0] && aim.c[0][1] > -0.14f && aim.c[0][2] > -0.36f && fabsf(aim.c[0][0]) < 0.26f;
        if (left_face && l1_edge && now_tsc >= s_cd_phone)
        {
            s_face_l1_t = now_tsc;
            s_face_map_fired = false;
            sb &= ~SB_L1;
        }
        else if (s_face_l1_t)
        {
            if (l1_held)
            {
                sb &= ~SB_L1;
                if (!s_face_map_fired && TSC_NS(s_face_l1_t, now_tsc) >= 450000000ull)
                {
                    s_face_map_fired = true;
                    s_pulse_tp = now_tsc + NS_TO_TSC(100000000ull);
                    s_cd_phone = now_tsc + NS_TO_TSC(900000000ull);
                    sense_haptic_pulse(0, 55, 165, 65);
                }
            }
            else if (prev_l1_held)
            {
                if (!s_face_map_fired)
                {
                    s_pulse_up = now_tsc + NS_TO_TSC(120000000ull);
                    s_cd_phone = now_tsc + NS_TO_TSC(900000000ull);
                    sense_haptic_pulse(0, 50, 150, 60);
                }
                s_face_l1_t = 0;
            }
        }
        /* Pavlov belt-to-gun tactical reload: grab mag at left belt, then bring to right hand */
        if (l1_edge && aim.ok[0] && aim.c[0][1] < -0.34f && aim.c[0][0] < -0.10f)
        {
            s_mag_until = now_tsc + NS_TO_TSC(2500000000ull);
            sb &= ~SB_L1;
            sense_haptic_pulse(0, 35, 130, 45);
        }
        if (now_tsc < s_mag_until && aim.ok[0] && aim.ok[1] && now_tsc >= s_cd_reload)
        {
            const float dx = aim.c[0][0] - aim.c[1][0], dy = aim.c[0][1] - aim.c[1][1], dz = aim.c[0][2] - aim.c[1][2];
            if (dx * dx + dy * dy + dz * dz < 0.18f * 0.18f)
            {
                s_mag_until = 0;
                s_pulse_circle = now_tsc + NS_TO_TSC(120000000ull);
                s_cd_reload = now_tsc + NS_TO_TSC(1000000000ull);
                sense_haptic_pulse(0, 85, 200, 75);
                sense_haptic_pulse(1, 85, 200, 75);
            }
        }
        /* Classic mag-well reload: left hand brought within 15 cm of right hand + L1 tap */
        if (l1_edge && !s_trig[0] && aim.ok[0] && aim.ok[1] && now_tsc >= s_cd_reload)
        {
            const float dx = aim.c[0][0] - aim.c[1][0], dy = aim.c[0][1] - aim.c[1][1], dz = aim.c[0][2] - aim.c[1][2];
            if (dx * dx + dy * dy + dz * dz < 0.15f * 0.15f)
            {
                s_pulse_circle = now_tsc + NS_TO_TSC(120000000ull);
                s_cd_reload = now_tsc + NS_TO_TSC(1000000000ull);
                sb &= ~SB_L1;
                sense_haptic_pulse(0, 70, 160, 70);
                sense_haptic_pulse(1, 90, 180, 70);
            }
        }
        /* Left shoulder quick grenade / throwable (D-pad Left) */
        if (l1_edge && aim.ok[0] && aim.c[0][1] > -0.05f && aim.c[0][2] > -0.12f && aim.c[0][0] < -0.10f &&
            now_tsc >= s_cd_grenade)
        {
            s_pulse_left = now_tsc + NS_TO_TSC(120000000ull);
            s_cd_grenade = now_tsc + NS_TO_TSC(800000000ull);
            sb &= ~SB_L1;
            sense_haptic_pulse(0, 60, 160, 55);
        }
        /* Right shoulder quick-swap / holster (L1 tap) */
        if (r1_edge && aim.ok[1] && aim.c[1][1] > -0.05f && aim.c[1][2] > -0.12f && aim.c[1][0] > 0.10f &&
            now_tsc >= s_cd_holster)
        {
            s_pulse_l1 = now_tsc + NS_TO_TSC(120000000ull);
            s_cd_holster = now_tsc + NS_TO_TSC(600000000ull);
            sb &= ~SB_R1;
            sense_haptic_pulse(1, 50, 145, 50);
        }
        /* Hip holster / Weapon Wheel: right hand at right hip + R1 hold */
        if (r1_held && aim.ok[1] && aim.c[1][1] < -0.36f && aim.c[1][0] > 0.12f)
        {
            sb |= SB_L1;
            sb &= ~SB_R1;
            if (r1_edge)
                sense_haptic_pulse(1, 45, 130, 50);
        }
        /* Reach-out world context interact (D-pad Right): right hand extended forward + R1 tap */
        if (r1_edge && !s_trig[0] && !l1_held && aim.ok[1] && aim.c[1][2] < -0.38f && aim.c[1][1] > -0.30f &&
            aim.c[1][1] < 0.15f && now_tsc >= s_cd_interact)
        {
            s_pulse_right = now_tsc + NS_TO_TSC(120000000ull);
            s_cd_interact = now_tsc + NS_TO_TSC(600000000ull);
            sb &= ~SB_R1;
            sense_haptic_pulse(1, 40, 130, 45);
        }
        /* Physical melee punch: fast forward thrust with either hand while not aiming/firing */
        if (!s_trig[0] && !s_trig[1] && now_tsc >= s_cd_melee)
        {
            for (int k = 0; k < 2; k++)
            {
                if (aim.ok[k] && -aim.vel[k][2] > 2.2f)
                {
                    s_pulse_circle = now_tsc + NS_TO_TSC(120000000ull);
                    s_cd_melee = now_tsc + NS_TO_TSC(550000000ull);
                    sense_haptic_pulse(k, 210, 230, 110);
                    break;
                }
            }
        }
        /* Physical jump / vault (□): quick upward thrust with both hands */
        if (!s_trig[0] && !s_trig[1] && aim.ok[0] && aim.ok[1] && aim.vel[0][1] > 1.75f && aim.vel[1][1] > 1.75f &&
            now_tsc >= s_cd_jump)
        {
            s_pulse_square = now_tsc + NS_TO_TSC(120000000ull);
            s_cd_jump = now_tsc + NS_TO_TSC(800000000ull);
            sense_haptic_pulse(0, 75, 160, 65);
            sense_haptic_pulse(1, 75, 160, 65);
        }
        /* Natural arm-swing sprint (✕): pump arms while pushing left stick forward */
        if (s.ok[0] && s.stick[0][1] < 55 && !s_trig[0] && !s_trig[1] && aim.ok[0] && aim.ok[1] &&
            (fabsf(aim.vel[0][1] - aim.vel[1][1]) > 1.75f || fabsf(aim.vel[0][2] - aim.vel[1][2]) > 1.75f))
            s_sprint_until = now_tsc + NS_TO_TSC(350000000ull);
    }
    else
        s_face_l1_t = 0, s_mag_until = 0;
    if (now_tsc < s_pulse_up)
        sb |= SB_UP;
    if (now_tsc < s_pulse_right)
        sb |= SB_RIGHT;
    if (now_tsc < s_pulse_left)
        sb |= SB_LEFT;
    if (now_tsc < s_pulse_circle)
        sb |= SB_CIRCLE;
    if (now_tsc < s_pulse_triangle)
        sb |= SB_TRIANGLE;
    if (now_tsc < s_pulse_square)
        sb |= SB_SQUARE;
    if (now_tsc < s_pulse_l3)
        sb |= SB_L3;
    if (now_tsc < s_pulse_l1)
        sb |= SB_L1;
    if (now_tsc < s_pulse_tp)
        sb |= SB_TOUCHPAD;
    if (now_tsc < s_sprint_until)
        sb |= SB_CROSS;
    if (now_tsc < s_menu_chord_until)
        sb |= SB_L1 | SB_R1 | SB_TOUCHPAD;
    /* SNAP TURN (vr.inc vr_snap_step): on foot, the menu shut, not flying, the right stick's x past 95 of 128 asks for
     * one step and must come back under 45 before the next (GTAVXR's thresholds); its y still goes to the game. In a
     * vehicle, the menu or the fly it is the game's right stick as before */
    static bool s_snap_armed = true;
    const bool snap = right_stick && s.ok[1] && g_vr_snap_deg > 0.0f && !menu_open && !vr_seated() && !g_vr_cf_flying;
    if (snap)
    {
        const int dx = (int)s.stick[1][0] - 128;
        if (s_snap_armed && (dx > 95 || dx < -95))
        {
            g_vr_snap_req_tsc = tsc();
            __atomic_store_n(&g_vr_snap_req, dx < 0 ? 1 : -1, __ATOMIC_RELEASE); /* + = left */
            s_snap_armed = false;
        }
        else if (!s_snap_armed && dx < 45 && dx > -45)
            s_snap_armed = true;
    }
    else
        s_snap_armed = true;
    uint32_t b;
    memcpy(&b, d, 4);
    b |= sb;
    const auto off = [](uint8_t v) { return v > 128 ? v - 128 : 128 - v; };
    for (int k = 0; k < 2; k++)
    {
        if (!s.ok[k] || (k && !right_stick))
            continue;
        uint8_t *const sd = d + (k ? 6 : 4); /* left: the left stick, right: the right stick */
        if (k && snap)
        { /* the snap has the x: the y alone, where the Sense's is pushed further */
            if (off(s.stick[1][1]) > off(sd[1]))
                sd[1] = s.stick[1][1];
            continue;
        }
        const int sense_off = off(s.stick[k][0]) > off(s.stick[k][1]) ? off(s.stick[k][0]) : off(s.stick[k][1]);
        const int own_off = off(sd[0]) > off(sd[1]) ? off(sd[0]) : off(sd[1]);
        if (sense_off > own_off)
            sd[0] = s.stick[k][0], sd[1] = s.stick[k][1];
    }
    if (wheel_steer && off(d[4]) <= 40)
        d[4] = wheel_x;
    if (fstick_steer && off(d[4]) <= 40 && off(d[5]) <= 40)
        d[4] = fstick_x, d[5] = fstick_y;
    for (int k = 0; k < 2; k++)
        if (s.ok[k])
        {
            uint8_t &tr = d[k ? 9 : 8];
            tr = s.trig[k] > tr ? s.trig[k] : tr;
        }
    memcpy(d, &b, 4);
    d[0x4c] = 1;
    __atomic_add_fetch(&g_sense_folds, 1u, __ATOMIC_RELAXED);
}

/* v turned by the unit quaternion q (xyzw) */
static void sense_qrot(const float q[4], const float v[3], float o[3])
{
    const float tx = 2.0f * (q[1] * v[2] - q[2] * v[1]), ty = 2.0f * (q[2] * v[0] - q[0] * v[2]),
                tz = 2.0f * (q[0] * v[1] - q[1] * v[0]);
    o[0] = v[0] + q[3] * tx + (q[1] * tz - q[2] * ty);
    o[1] = v[1] + q[3] * ty + (q[2] * tx - q[0] * tz);
    o[2] = v[2] + q[3] * tz + (q[0] * ty - q[1] * tx);
}
/* M3a: the pair's hands slot (vr.inc vr_record_pair; vrstereo.comp hands_at) - each tracked controller as a sphere
 * (SENSE_BALL_R) at its pose and a pointer (SENSE_POINTER_M long) along its own -z tipped SENSE_POINTER_DOWN, in the
 * frame of the head pose this pair is drawn from: x = R_render^T (p - p_render). Hmd2 then turns them with the
 * picture, so they stay where the controllers are. The poses are those for at_us (process time), between the two
 * ring entries around it (the newest when it is later; the oldest kept when earlier). A marker to line the
 * controllers up with before they get their shapes */
#define SENSE_BALL_R 0.035f
#define SENSE_POINTER_M 0.15f
#define SENSE_POINTER_R 0.006f
#define SENSE_POINTER_DOWN 15.0f /* degrees: raw -z points that much above where the hand points (owner 2026-12-07) */
static void sense_hands_fill(uint32_t *w, const vr_pose &render, uint64_t at_us)
{
    memset(w, 0, VR_HANDS_SLOT_WORDS * 4u);
    if (!g_sense_on || !g_sense_hands || !g_vr_head_on)
        return;
    const uint32_t n = __atomic_load_n(&g_sense_pseq, __ATOMIC_ACQUIRE);
    if (!n)
        return;
    /* b: the oldest entry at or after at_us (the newest when none is); a: the one before it */
    uint32_t bi = n;
    while (bi > 1u && n - (bi - 1u) < SENSE_POSE_RING - 1u && g_sense_p[(bi - 1u) % SENSE_POSE_RING].at >= at_us)
        bi--;
    const sense_pose_snap &b = g_sense_p[bi % SENSE_POSE_RING];
    const sense_pose_snap &a = g_sense_p[(bi > 1u ? bi - 1u : bi) % SENSE_POSE_RING];
    if (!b.t || TSC_NS(b.t, tsc()) > 200000000ull)
        return;
    const float f = b.at > a.at && at_us > a.at ? (at_us >= b.at ? 1.0f : (float)(at_us - a.at) / (float)(b.at - a.at))
                                                : 1.0f;
    const float ci[4] = {-render.quat[0], -render.quat[1], -render.quat[2], render.quat[3]};
    const float ipd = g_vr_ipd_mm * 0.001f;
    memcpy(&w[1], &ipd, 4);
    static const uint32_t COLOUR[2] = {0xffff9040u, 0xff3090ffu}; /* RGBA8, red low: left blue, right orange */
    const float dn = SENSE_POINTER_DOWN * 3.14159265f / 180.0f;
    const float FWD[3] = {0.0f, -sinf(dn), -cosf(dn)};
    sense_aim_snap sa = {};
    sa.t = tsc();
    float hc[2][3] = {}, hdir[2][3] = {};
    for (int k = 0; k < 2; k++)
    {
        if (!b.ok[k] && !a.ok[k])
            continue;
        /* the pose at at_us: a to b by f (position straight, orientation nlerp on the near side); one of them alone
         * when the other was not tracked */
        const float g = !a.ok[k] ? 1.0f : !b.ok[k] ? 0.0f : f;
        float pos[3], q[4];
        const float dot = a.quat[k][0] * b.quat[k][0] + a.quat[k][1] * b.quat[k][1] + a.quat[k][2] * b.quat[k][2] +
                          a.quat[k][3] * b.quat[k][3];
        const float sb = dot < 0.0f ? -g : g;
        float l = 0.0f;
        for (int i = 0; i < 4; i++)
        {
            q[i] = a.quat[k][i] * (1.0f - g) + b.quat[k][i] * sb;
            l += q[i] * q[i];
        }
        l = sqrtf(l);
        if (l < 1e-6f)
            continue;
        for (int i = 0; i < 4; i++)
            q[i] /= l;
        for (int i = 0; i < 3; i++)
            pos[i] = a.pos[k][i] * (1.0f - g) + b.pos[k][i] * g;
        const float v[3] = {pos[0] - render.pos[0], pos[1] - render.pos[1], pos[2] - render.pos[2]};
        float c[3], fw[3], hf[3];
        sense_qrot(ci, v, c);
        sense_qrot(q, FWD, fw);
        sense_qrot(ci, fw, hf);
        sa.ok[k] = true;
        memcpy(hc[k], c, 12);
        memcpy(hdir[k], hf, 12);
        memcpy(sa.c[k], c, 12);
        memcpy(sa.hf[k], hf, 12);
    }
    /* Hand velocity estimate for melee punch gesture (head-local m/s). */
    static uint64_t s_prev_vel_t = 0;
    static float s_prev_c[2][3] = {};
    static bool s_prev_ok[2] = {};
    if (s_prev_vel_t && sa.t > s_prev_vel_t)
    {
        const float dt = (float)TSC_NS(s_prev_vel_t, sa.t) * 1e-9f;
        if (dt >= 0.004f && dt <= 0.08f)
            for (int k = 0; k < 2; k++)
                if (sa.ok[k] && s_prev_ok[k])
                    for (int i = 0; i < 3; i++)
                        sa.vel[k][i] = (sa.c[k][i] - s_prev_c[k][i]) / dt;
    }
    s_prev_vel_t = sa.t;
    for (int k = 0; k < 2; k++)
    {
        s_prev_ok[k] = sa.ok[k];
        memcpy(s_prev_c[k], sa.c[k], 12);
    }
    /* Latest button/trigger snapshot for two-handed grip & laser color. */
    const uint32_t sn_seq = __atomic_load_n(&g_sense_seq, __ATOMIC_ACQUIRE);
    const sense_snap sn = sn_seq ? g_sense_s[sn_seq & 1u] : sense_snap{};
    const bool l1_down = sn.ok[0] && (sn.buttons[0] & SB_L1);
    const bool l2_down = sn.ok[0] && sn.trig[0] > SENSE_TRIG_ON;
    const bool r2_down = sn.ok[1] && sn.trig[1] > SENSE_TRIG_ON;
    /* Two-handed weapon stabilization when left grip is held with left hand ahead of right hand. */
    float raw_aim[3] = {hdir[1][0], hdir[1][1], hdir[1][2]};
    if (sa.ok[0] && sa.ok[1] && l1_down && !g_sense_menu_open && !vr_seated())
    {
        const float d[3] = {hc[0][0] - hc[1][0], hc[0][1] - hc[1][1], hc[0][2] - hc[1][2]};
        const float dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        const float fwd = d[0] * hdir[1][0] + d[1] * hdir[1][1] + d[2] * hdir[1][2];
        if (dist >= 0.10f && dist <= 0.65f && fwd > 0.08f)
        {
            sa.two_handed = true;
            raw_aim[0] = d[0] / dist;
            raw_aim[1] = d[1] / dist;
            raw_aim[2] = d[2] / dist;
        }
    }
    /* Exponential smoothing on right aim direction (stronger damping when two-handed or cheek-welded). */
    static float s_smooth_dir[3] = {0.0f, 0.0f, -1.0f};
    static bool s_smooth_init = false;
    if (sa.ok[1])
    {
        const bool cheek_weld = !g_sense_menu_open && !vr_seated() && hc[1][2] > -0.24f && hc[1][1] > -0.18f &&
                                fabsf(hc[1][0]) < 0.22f;
        const float alpha = !s_smooth_init ? 1.0f : (sa.two_handed ? 0.24f : (cheek_weld ? 0.22f : 0.38f));
        float sd[3] = {s_smooth_dir[0] + alpha * (raw_aim[0] - s_smooth_dir[0]),
                       s_smooth_dir[1] + alpha * (raw_aim[1] - s_smooth_dir[1]),
                       s_smooth_dir[2] + alpha * (raw_aim[2] - s_smooth_dir[2])};
        const float sl = sqrtf(sd[0] * sd[0] + sd[1] * sd[1] + sd[2] * sd[2]);
        if (sl > 1e-5f)
        {
            for (int i = 0; i < 3; i++)
                sd[i] /= sl;
            memcpy(s_smooth_dir, sd, 12);
            s_smooth_init = true;
        }
        memcpy(sa.aim_dir, s_smooth_dir, 12);
        memcpy(hdir[1], s_smooth_dir, 12);
    }
    else
        s_smooth_init = false;
    /* Menu panel plane intersection (plane z = -VR_SAY_DIST_M). */
    const bool menu_open = g_sense_menu_open;
    if (menu_open && sa.ok[1] && sa.aim_dir[2] < -0.05f)
    {
        const float t = (-VR_SAY_DIST_M - sa.c[1][2]) / sa.aim_dir[2];
        if (t > 0.05f && t < 5.0f)
        {
            const float hx = sa.c[1][0] + t * sa.aim_dir[0];
            const float hy = sa.c[1][1] + t * sa.aim_dir[1];
            const float half_w = VR_PANEL_HALF_W * VR_SAY_DIST_M;
            const float half_h = half_w * (float)VR_PANEL_H / (float)VR_PANEL_W;
            const float u = (hx / (2.0f * half_w)) + 0.5f;
            const float v = (VR_PANEL_Y * VR_SAY_DIST_M - hy) / (2.0f * half_h) + 0.5f;
            if (u >= 0.0f && u <= 1.0f && v >= 0.0f && v <= 1.0f)
            {
                sa.menu_hit = true;
                sa.menu_v = v;
                sa.menu_dist = t;
            }
        }
    }
    /* Publish latest aim snapshot atomically for vr_late_turn_sense and menu_input. */
    const uint32_t aq = __atomic_load_n(&g_sense_aim_seq, __ATOMIC_RELAXED) + 1u;
    g_sense_aim[aq & 1u] = sa;
    __atomic_store_n(&g_sense_aim_seq, aq, __ATOMIC_RELEASE);
    /* Write hands & laser GPU buffer slot. */
    for (int k = 0; k < 2; k++)
    {
        if (!sa.ok[k])
            continue;
        const float r = SENSE_BALL_R, pr = SENSE_POINTER_R;
        const float tip[3] = {hc[k][0] + SENSE_POINTER_M * hdir[k][0], hc[k][1] + SENSE_POINTER_M * hdir[k][1],
                              hc[k][2] + SENSE_POINTER_M * hdir[k][2]};
        uint32_t *const h = w + 4 + 12 * k;
        memcpy(h, hc[k], 12);
        memcpy(h + 3, &r, 4);
        memcpy(h + 4, tip, 12);
        memcpy(h + 7, &pr, 4);
        h[8] = COLOUR[k];
        w[0] |= 1u << k;
    }
    if (sa.ok[1] && !sw_on(SENSE_LASER_OFF_FLAG) && (menu_open || (!vr_seated() && g_vr_aim_mode == VR_AIM_SENSE)))
    {
        const float llen = sa.menu_hit ? sa.menu_dist : (menu_open ? 2.0f : 25.0f);
        const uint32_t lcol = menu_open     ? 0xffd62fffu /* neon magenta */
                              : sa.two_handed ? 0xff50ff60u /* emerald green */
                              : (l2_down || r2_down) ? 0xff3040ffu /* bright tactical red-orange */
                                                     : 0x88ffe040u; /* subtle cyan */
        memcpy(&w[2], &llen, 4);
        w[3] = lcol;
        w[0] |= 4u | (menu_open ? 8u : 0u);
    }
    /* Keep Sense visual reference spheres visible by default so real 3D arms can be verified against Sense poses;
     * opt-in hide via /data/vivr/ps5-fg-sense-spheres-off (laser always stays visible). */
    if (g_vr_ik_active && !menu_open && sw_on(SENSE_SPHERES_OFF_FLAG))
        w[0] |= 16u;
}
