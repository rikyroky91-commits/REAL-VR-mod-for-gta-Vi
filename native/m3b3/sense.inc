/* sense.inc: PS VR2 Sense controllers in VR (M1), on unless /data/truevr/ps5-fg-sense-off.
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
 *     game gets a touchpad tap (the map); held MENU_TP_HOLD_NS, TRUE VR's menu opens or shuts (menu_pad_hook's own
 *     touchpad handling). L3 / R3 themselves do not reach the game until both are let go.
 *   the menu open: either stick moves through it as the D-pad.
 *   on foot: the right stick's x is a snap turn (vr.inc vr_snap_step, VR_SNAP_FLAG degrees a step), its y the game's.
 * L2 / R2 are the analog triggers' (on past 55 %, off under 40 %, PS5XR's): the controllers' own bits trip on a light
 * touch. A controller the system holds (top bit: room setup, the PS button's menus) adds nothing.
 *
 * /data/truevr/ps5-fg-sense-log: SENSE_LOG once a second (the game's own read, each controller's state and pose) and the
 * state's bytes whenever its buttons, touches or connection change (at most SENSE_DUMPS a launch). Tracker calls stay
 * on this thread (vr_head_publish's note: GetResult from GTA's threads raised late flips) and none while head_direct
 * has GTA's camera thread asking the tracker itself. Controllers stay open and registered for the launch once opened
 * (no unregister bound yet). */
#define SENSE_OFF_FLAG TRUEVR_DIR "ps5-fg-sense-off"
#define SENSE_LOG_FLAG TRUEVR_DIR "ps5-fg-sense-log"
#define SENSE_LASER_OFF_FLAG TRUEVR_DIR "ps5-fg-sense-laser-off"
#define SENSE_WHEEL_OFF_FLAG TRUEVR_DIR "ps5-fg-sense-wheel-off"
#define SENSE_GESTURES_OFF_FLAG TRUEVR_DIR "ps5-fg-sense-gestures-off"
#define SENSE_HAPTICS_OFF_FLAG TRUEVR_DIR "ps5-fg-sense-haptics-off"
#define SENSE_SPHERES_FLAG TRUEVR_DIR "ps5-fg-sense-spheres" /* the marker spheres stay while the arms follow */
/* THE GRIPS ARE THE HANDS (2026-12-30), as in Resident Evil 4's and Alyx's VR: a held grip closes that hand on what is
 * there - a holster, the wheel, the magazine, the gun's fore-end, or nothing, a fist - and is not L1 / R1 to the game
 * (its cover and holster on foot, its drive-by shot in a car: a fist used to take cover, a hand off the wheel fired).
 * A quick tap away from all of those still is that button, for what the game asks for by it (pick up, drink, dive).
 * NOT ONLY THE GRIPS (console 2026-12-30, ps5-sense.txt): the player held the two hands as on a wheel and turned them,
 * the accelerator pressed, and boxed - with the grips never closed, so neither did anything. Two hands held up at the wheel
 * hold it now, closed or not, and a hand thrown out hits, closed or not (the one with a gun in it only closed). */
/* What the gestures press: GTA VI's own default layout, not GTA V's (until v33 they were GTA V's: a punch crouched, a
 * jump punched, a sprint jumped, a crouch ran). On foot: circle crouch, square melee (held: heavy), cross jump and, in
 * a fight, block; L3 run; triangle interact; L1 loadout (held) / holster; aiming, R1 reload, held the last explosive.
 * Driving: cross handbrake, circle lights (held: duck), L3 horn, triangle out, D-pad left held the vehicle menu.
 * Driving R2 / L2 are the pedals and R1 shoots; flying R1 shoots. [Tables read off the
 * game's own controls screen, November 2026, and docs/FEATURES.md's wheel list; reload while aiming from one source only
 * - INFERENCE until tried on the console] */
#define SENSE_KEY_CROUCH SB_CIRCLE
#define SENSE_KEY_MELEE SB_SQUARE
#define SENSE_KEY_JUMP SB_CROSS
#define SENSE_KEY_BLOCK SB_CROSS
#define SENSE_KEY_RUN SB_L3
#define SENSE_KEY_USE SB_TRIANGLE
#define SENSE_KEY_DUCK SB_CIRCLE
/* punches: metres a second away from the chest, the head's own move and turn taken out */
#define SENSE_PUNCH_MPS 1.5f
#define SENSE_PUNCH_HEAVY_MPS 3.2f
#define SENSE_TAP_NS 220000000ull /* a grip let go sooner was a press of the button */
#define SENSE_WHEEL_FULL 1.08f    /* radians of the wheel for the whole stick, 62 degrees */
#define SENSE_WHEEL_R 0.17f       /* m: the rim from its hub, for one hand */
#define SENSE_PUNCH_OPEN_MPS 1.9f  /* an open hand: a little more than a fist, a reach is not a slap */
#define SENSE_PUNCH_MAX_MPS 11.0f  /* faster is the tracking finding the hand elsewhere, not an arm */
#define SENSE_PUNCH_REARM_MPS 0.7f /* the hand must slow to this before it punches again */
#define SENSE_CROUCH_OFF_FLAG TRUEVR_DIR "ps5-fg-vr-crouch-off"
#define SENSE_LOG TRUEVR_DIR "ps5-sense.txt"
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
#define SENSE_TRIG_TOUCH 31u /* 12 %: the finger is on its way, the aim turns before the shot */
#define SENSE_DPAD_TILT 64  /* of 128: a stick past this is a D-pad press */

extern "C" int32_t scePadVrControllerReadState(int32_t handle, void *data);

/* Updated by menu.inc so sense_hands_fill and sense_tick know if the floating VR menu is open. */
static volatile bool g_sense_menu_open = false;
static volatile uint64_t g_sense_stow_t = 0; /* tsc: the weapon last put away by its holster (ik.inc forgets it) */
static volatile int g_sense_armed = -1;        /* ik.inc: 1 the right hand holds a weapon, 0 it does not, -1 not known */
static volatile uint32_t g_sense_did[6] = {}; /* for the log: punches left, right; grabs; the wheel by grips, by open hands; reloads */
static volatile uint32_t g_sense_drew[5] = {}; /* for the log: from the holsters */
static volatile float g_sense_top[2] = {}; /* for the log: the fastest each hand went since the last line, m/s */
static volatile float g_sense_at[2][3] = {}; /* for the log: the hands from the eyes, right / up / ahead (-) */
static volatile bool g_sense_support = false;  /* for the log: the left hand holds the gun too */
static volatile bool g_sense_mag = false;      /* a magazine in the left hand: it is not the gun's second hand */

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

static void sense_out_tick(const int32_t h[2], const bool ok[2], const uint8_t pulse[2], uint64_t now);

/* THE FINGERS as the controllers feel them (owner 2026-12-30: "when I squeeze the Sense the hand must close; it must follow
 * the fingers as the Sense does"): 0 open .. 1 shut - thumb, index, the other three. ik.inc ik_fingers closes the hand's by
 * them. The state's +0x0c: touches, in the buttons' own bits; +0x10 / 11 how near the left / right index is to its trigger,
 * +0x12 / 13 the hand to its grip, 0..255 (read off this console's dumps, 2026-12-30) */
static volatile float g_sense_curl[2][3] = {};
static void sense_curl(int k, const uint8_t *st, uint32_t buttons, uint8_t trig, bool ok, float dt)
{
    uint32_t tb;
    memcpy(&tb, st + 0x0c, 4);
    float want[3] = {};
    if (ok)
    {
        const bool shut = (buttons & (k ? SB_R1 : SB_L1)) != 0;
        want[2] = shut ? 1.0f : 0.60f * (float)st[0x12 + k] / 255.0f;
        want[1] = fmaxf(0.45f * (float)st[0x10 + k] / 255.0f, trig > 8u ? 0.45f + 0.55f * (float)trig / 255.0f : 0.0f);
        const bool on = ((tb | buttons) & (k ? SB_R3 | SB_CIRCLE | SB_CROSS : SB_L3 | SB_TRIANGLE | SB_SQUARE)) != 0;
        want[0] = shut && want[1] > 0.6f ? 1.0f : on ? 0.55f : shut ? 0.25f : 0.0f;
        if (shut && want[0] >= 1.0f)
            want[1] = 1.0f; /* a fist */
    }
    const float a = 1.0f - expf(-dt / 0.045f);
    for (int i = 0; i < 3; i++)
        g_sense_curl[k][i] = g_sense_curl[k][i] + a * (want[i] - g_sense_curl[k][i]);
}
/* THE HOLSTERS' WEAPONS (owner 2026-12-30): the game's loadout, worked for the player. L1 is held until the wheel is up (the
 * game's own flag for it) or 0.45 s, the right stick pushed at a slot, L1 let go. The slots as this console's wheel has them
 * (its video, 2026-12-30): pistols at the top and the upper right, bare hands right, tools lower right, explosives upper
 * left; long guns at the bottom and the left (gta6pedia's guide: the owner's were empty). Square there heals: from the
 * chest's loadout (owner 2026-12-31) */
#define SENSE_VA_WHEEL (GAME_BASE + 0x0ad0e3dcull) /* bit 2: a wheel or menu is up (vr.inc's `wheel`) */
struct sense_slot
{
    int8_t x, y; /* of 127, y down */
};
static const sense_slot HOLSTER_PISTOL = {0, -127}, HOLSTER_PISTOL2 = {90, -90}, HOLSTER_LONG = {0, 127}, HOLSTER_LONG2 = {-127, 0},
                        HOLSTER_BOMB = {-90, -90};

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
#define SENSE_HANDS_OFF_FLAG TRUEVR_DIR "ps5-fg-sense-hands-off"
#define SENSE_POSE_RING 16u
struct sense_pose_snap
{
    uint64_t t;  /* tsc of the reads; 0: none */
    uint64_t at; /* the process time (us) the poses are for */
    bool ok[2];  /* tracked */
    float pos[2][3], quat[2][4];
    float vel[2][3]; /* the hands' less the head's, tracker space, m/s, smoothed over ~2 refreshes */
    float pk[2][3];  /* the fastest of the last 90 ms */
    float head_vy;   /* the head's own, up */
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

/* what the game plays on the DualSense, on the Sense controllers (sense_out.inc has how and why): its haptics sound as the
 * strength of the one motor each has, its rumble, and the trigger effects, L2's on the left and R2's on the right */
static void sense_out_tick(const int32_t h[2], const bool ok[2], const uint8_t pulse[2], uint64_t now)
{
    static int32_t s_of[2] = {-1, -1};      /* the handle the rest is about */
    static int s_vib[2] = {-1, -1};         /* the strength it has; -1: not known */
    static int32_t s_vrc[2] = {1, 1}, s_trc[2] = {1, 1};
    static uint64_t s_vib_at[2] = {}, s_fx_at[2] = {};
    static uint8_t s_fx[2][TRIG_FX_BYTES];
    static bool s_fx_known[2] = {false, false}, s_quiet = false;
    static float s_hap[2] = {0.0f, 0.0f};
    const bool on = !sw_on(SENSE_HAPTICS_OFF_FLAG), play = on && !g_sense_menu_open;
    for (int k = 0; k < 2; k++)
        s_hap[k] = fmaxf((float)__atomic_exchange_n(&g_hap_sense_milli[k], 0u, __ATOMIC_RELAXED), s_hap[k] * 0.72f);
    const uint32_t gv = g_game_vib;
    const uint64_t gt = __atomic_load_n(&g_game_vib_t, __ATOMIC_ACQUIRE);
    /* called ~40 times a second (c113a): a strength not repeated for a quarter second is over */
    const float rumble = gt && TSC_NS(gt, now) < 250000000ull ? (float)((gv & 0xffu) > (gv >> 8 & 0xffu) ? gv & 0xffu : gv >> 8 & 0xffu) : 0.0f;
    alignas(8) trig_param game = {};
    const bool have_fx = trig_game_get(&game);
    bool vib_ok = false, fx_ok = false;
    for (int k = 0; k < 2; k++)
    {
        if (h[k] != s_of[k])
        {
            s_of[k] = h[k], s_vib[k] = -1, s_fx_known[k] = false, s_vib_at[k] = s_fx_at[k] = 0;
            if (h[k] >= 0)
                flog(VR_LOG, "sense: %s vibration mode 2 -> %#x\n", k ? "right" : "left",
                     (unsigned)scePadVrControllerSetVibrationMode(h[k], 2u));
        }
        if (h[k] < 0 || !ok[k])
        { /* away: everything again when it is back */
            s_vib[k] = -1, s_fx_known[k] = false;
            continue;
        }
        /* a gun is in the right hand: that one has the louder of the two sides */
        g_hap_sense_top[k] = fmaxf(g_hap_sense_top[k], s_hap[k]);
        const float hap = k && g_sense_armed == 1 && !vr_seated() ? fmaxf(s_hap[0], s_hap[1]) : s_hap[k];
        float v = 0.0f;
        if (play && hap > 12.0f) /* square root: a road's murmur is a tenth of a shot's, and one motor has to tell both */
            v = 24.0f + 216.0f * sqrtf(fminf(1.0f, (hap - 12.0f) / 700.0f));
        if (play && rumble > v)
            v = rumble;
        if (on && (float)pulse[k] > v)
            v = (float)pulse[k];
        int want = ((int)v + 8) & ~15; /* 16 steps: a call goes over the air */
        want = want > 255 ? 255 : want;
        const uint64_t since = s_vib_at[k] ? TSC_NS(s_vib_at[k], now) : ~0ull;
        if (want != s_vib[k] ? since > 15000000ull || want == 0 : since > 1000000000ull /* also the check that it still answers */)
        {
            const int32_t rc = scePadVrControllerSetVibration(h[k], (uint8_t)want);
            if (rc != s_vrc[k])
                flog(VR_LOG, "sense: %s scePadVrControllerSetVibration(%d) -> %#x\n", k ? "right" : "left", want, (unsigned)rc);
            s_vrc[k] = rc, s_vib[k] = want, s_vib_at[k] = now;
        }
        vib_ok = vib_ok || s_vrc[k] == 0;
        alignas(8) uint8_t fx[TRIG_FX_BYTES] = {};
        if (play && have_fx)
            memcpy(fx, game.fx[k], sizeof(fx));
        const uint64_t fsince = s_fx_at[k] ? TSC_NS(s_fx_at[k], now) : ~0ull;
        if (!s_fx_known[k] || memcmp(fx, s_fx[k], sizeof(fx)) != 0 ? fsince > 15000000ull : s_trc[k] != 0 && fsince > 2000000000ull)
        {
            const int32_t rc = scePadVrControllerSetTriggerEffect(h[k], fx);
            uint32_t mode;
            memcpy(&mode, fx, 4);
            static uint32_t s_said[2] = {0u, 0u}; /* each kind of effect's first */
            if (rc != s_trc[k] || (mode < 32u && !(s_said[k] >> mode & 1u)))
                flog(VR_LOG, "sense: %s scePadVrControllerSetTriggerEffect(mode %u) -> %#x\n", k ? "right" : "left", (unsigned)mode,
                     (unsigned)rc);
            if (mode < 32u)
                s_said[k] |= 1u << mode;
            memcpy(s_fx[k], fx, sizeof(fx));
            s_trc[k] = rc, s_fx_known[k] = true, s_fx_at[k] = now;
        }
        fx_ok = fx_ok || s_trc[k] == 0;
    }
    __atomic_store_n(&g_sense_vib_t, on && vib_ok ? now : 0ull, __ATOMIC_RELEASE);
    { /* THE DUALSENSE'S OWN MOTORS: in its usual mode they play whatever audio reaches them, by any road (it went on
       * buzzing with the port's buffers and the strengths emptied, owner 2026-12-30); in the compatible one only
       * scePadSetVibration's strengths, which vib.inc holds at nothing. The usual one again when the Sense are gone */
        static int32_t s_pad = -1, s_rc = 1;
        static uint32_t s_mode = 0u;
        static uint64_t s_at = 0;
        const int32_t pad = g_game_pad >= 0 ? g_game_pad : g_trig_handle;
        const uint32_t mode = on && vib_ok ? 2u : 1u;
        if (pad >= 0 && ((pad != s_pad || mode != s_mode) ? (mode == 2u || s_mode == 2u) : mode == 2u && TSC_NS(s_at, now) > 5000000000ull))
        {
            const int32_t rc = scePadSetVibrationMode(pad, mode);
            if (pad != s_pad || mode != s_mode || rc != s_rc)
                flog(VR_LOG, "sense: the DualSense's (%#x) vibration mode %u -> %#x\n", (unsigned)pad, (unsigned)mode, (unsigned)rc);
            s_pad = pad, s_mode = mode, s_rc = rc, s_at = now;
        }
    }
    __atomic_store_n(&g_sense_trig_t, on && fx_ok ? now : 0ull, __ATOMIC_RELEASE);
    if (s_quiet != (on && fx_ok))
        s_quiet = on && fx_ok, trig_dualsense(s_quiet);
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
    {
        static const bool none[2] = {false, false};
        static const uint8_t still[2] = {0u, 0u};
        if (g_sense_vib_t || g_sense_trig_t)
        {
            alignas(8) const uint8_t fx[TRIG_FX_BYTES] = {};
            for (int k = 0; k < 2; k++)
                if (s_h[k] >= 0)
                    scePadVrControllerSetVibration(s_h[k], 0u), scePadVrControllerSetTriggerEffect(s_h[k], fx);
            sense_out_tick(s_h, none, still, tsc());
        }
        return;
    }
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
    {
        static uint64_t s_curl_t = 0;
        const float dt = s_curl_t ? fminf(0.1f, (float)((double)TSC_NS(s_curl_t, now) / 1e9)) : 0.0f;
        s_curl_t = now;
        for (int k = 0; k < 2; k++)
            sense_curl(k, st[k], sn.buttons[k], sn.trig[k], sn.ok[k], dt);
    }
    const uint32_t q = __atomic_load_n(&g_sense_seq, __ATOMIC_RELAXED) + 1u;
    g_sense_s[q & 1u] = sn;
    __atomic_store_n(&g_sense_seq, q, __ATOMIC_RELEASE);

    { /* the gestures' pulses, over what the game itself plays (sense_out_tick) */
        static uint32_t s_seen[2] = {0u, 0u};
        static uint64_t s_until[2] = {0u, 0u};
        static uint8_t s_level[2] = {0u, 0u};
        uint8_t pulse[2] = {0u, 0u};
        for (int k = 0; k < 2; k++)
        {
            const uint32_t seq = __atomic_load_n(&g_sense_hap_seq[k], __ATOMIC_ACQUIRE);
            if (seq != s_seen[k])
            {
                s_seen[k] = seq;
                const uint32_t v = __atomic_load_n(&g_sense_hap_val[k], __ATOMIC_RELAXED);
                const uint8_t l = (uint8_t)(v & 0xffu), r = (uint8_t)(v >> 8 & 0xffu);
                s_level[k] = l > r ? l : r;
                s_until[k] = now + NS_TO_TSC((uint64_t)(v >> 16) * 1000000ull);
            }
            pulse[k] = now < s_until[k] ? s_level[k] : 0u;
        }
        sense_out_tick(s_h, sn.ok, pulse, now);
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
        /* controllers no camera has seen (lying somewhere): the tracker still says tracked and gives both the one same pose,
         * the headset's (console 2026-12-30: L = R to the millimetre, minutes long). Two hands are never in one place */
        if (ps.ok[0] && ps.ok[1])
        {
            float d = 0.0f;
            for (int i = 0; i < 3; i++)
                d = fmaxf(d, fabsf(ps.pos[0][i] - ps.pos[1][i]));
            if (d < 0.002f)
                ps.ok[0] = ps.ok[1] = false;
        }
        { /* speeds, here where the reads are a refresh apart. In the tracker's space: taken in the head's (until v33) a
           * quick look aside moved both hands at metres a second and threw punches */
            static uint64_t s_at = 0;
            static float s_pos[2][3], s_head[3], s_vel[2][3], s_hv[3];
            static bool s_had[2] = {false, false}, s_had_head = false;
            vr_pose hd;
            const bool have_head = vr_head_published(&hd);
            const float dt = s_at && at > s_at ? (float)(at - s_at) * 1e-6f : 0.0f;
            /* two passes within one refresh (the thread catching up after a missed one): the second says nothing new. It
             * used to zero the speeds, and with 40 missed refreshes a second no hand ever got to a punch's (console
             * 2026-12-30: 0 punches in 7 minutes) */
            const bool again = s_at && at >= s_at && dt < 0.004f;
            const bool dt_ok = dt >= 0.004f && dt <= 0.08f, hv_ok = dt_ok && have_head && s_had_head;
            if (!again)
            {
            for (int i = 0; i < 3; i++)
                s_hv[i] = hv_ok ? 0.5f * s_hv[i] + 0.5f * (hd.pos[i] - s_head[i]) / dt : 0.0f;
            for (int k = 0; k < 2; k++)
                for (int i = 0; i < 3; i++)
                    s_vel[k][i] = dt_ok && ps.ok[k] && s_had[k]
                                      ? 0.5f * s_vel[k][i] + 0.5f * ((ps.pos[k][i] - s_pos[k][i]) / dt - s_hv[i])
                                      : 0.0f;
            memcpy(s_pos, ps.pos, sizeof(s_pos));
            s_had[0] = ps.ok[0], s_had[1] = ps.ok[1];
            if (have_head)
                memcpy(s_head, hd.pos, sizeof(s_head));
            s_had_head = have_head;
            s_at = at;
            }
            memcpy(ps.vel, s_vel, sizeof(ps.vel));
            ps.head_vy = s_hv[1];
            /* the fastest of the last 90 ms */
            static float s_pk[2][3];
            static float s_pk_l[2];
            static uint64_t s_pk_t[2];
            for (int k = 0; k < 2; k++)
            {
                const float l = sqrtf(s_vel[k][0] * s_vel[k][0] + s_vel[k][1] * s_vel[k][1] + s_vel[k][2] * s_vel[k][2]);
                if (!ps.ok[k] || l >= s_pk_l[k] || at - s_pk_t[k] > 90000u)
                    memcpy(s_pk[k], s_vel[k], 12), s_pk_l[k] = l, s_pk_t[k] = at;
                if (l > g_sense_top[k])
                    g_sense_top[k] = l;
            }
            memcpy(ps.pk, s_pk, sizeof(ps.pk));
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
static void sense_qrot(const float q[4], const float v[3], float o[3])
{
    const float tx = 2.0f * (q[1] * v[2] - q[2] * v[1]), ty = 2.0f * (q[2] * v[0] - q[0] * v[2]),
                tz = 2.0f * (q[0] * v[1] - q[1] * v[0]);
    o[0] = v[0] + q[3] * tx + (q[1] * tz - q[2] * ty);
    o[1] = v[1] + q[3] * ty + (q[2] * tx - q[0] * tz);
    o[2] = v[2] + q[3] * tz + (q[0] * ty - q[1] * tx);
}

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
    vr_pose hp = {};
    const bool have_head = have_aim && vr_head_published(&hp);
    /* the player's right and ahead, level, as the head is turned now */
    const auto level_axes = [&](float right[3], float ahead[3]) {
        static const float X[3] = {1.0f, 0.0f, 0.0f};
        sense_qrot(hp.quat, X, right);
        right[1] = 0.0f;
        const float l = sqrtf(right[0] * right[0] + right[2] * right[2]);
        right[0] = l > 0.1f ? right[0] / l : 1.0f, right[2] = l > 0.1f ? right[2] / l : 0.0f;
        ahead[0] = right[2], ahead[1] = 0.0f, ahead[2] = -right[0];
    };
    if (have_head)
    { /* the hands from the eyes along the BODY's axes - right, straight up, ahead (-z) - not the head's: a holster looked
       * down at stays where it is */
        float r[3], f[3];
        level_axes(r, f);
        for (int k = 0; k < 2; k++)
            if (aim.ok[k])
            {
                const float d[3] = {aim.pt[k][0] - hp.pos[0], aim.pt[k][1] - hp.pos[1], aim.pt[k][2] - hp.pos[2]};
                float v[3];
                sense_qrot(hp.quat, aim.vel[k], v);
                aim.c[k][0] = d[0] * r[0] + d[2] * r[2], aim.c[k][1] = d[1], aim.c[k][2] = -(d[0] * f[0] + d[2] * f[2]);
                aim.vel[k][0] = v[0] * r[0] + v[2] * r[2], aim.vel[k][1] = v[1], aim.vel[k][2] = -(v[0] * f[0] + v[2] * f[2]);
            }
    }
    for (int k = 0; have_head && k < 2; k++)
        for (int i = 0; i < 3; i++)
            g_sense_at[k][i] = aim.ok[k] ? aim.c[k][i] : 0.0f;
    static bool s_prev_trig0 = false, s_prev_trig1 = false, s_prev_l1 = false, s_prev_r1 = false;
    static bool s_prev_two_handed = false;
    static uint32_t s_wheel_by = 0; /* the hands on the wheel: 1 left, 2 right */
    static bool s_fstick_grab = false;
    static float s_wheel_ref = 0.0f, s_wheel_base = 0.0f, s_wheel_now = 0.0f, s_wheel_ax[3] = {}, s_wheel_hub[3] = {};
    static float s_fstick_ref[3] = {}, s_fstick_ax[2][3] = {};
    static uint64_t s_grip_t[2] = {0, 0}; /* a grip closed on nothing yet, since when */
    static bool s_holster = false;
    static bool s_crouched = false;
    static uint64_t s_face_l1_t = 0;
    static bool s_face_map_fired = false;
    static bool s_mag = false;
    static uint64_t s_pulse_up = 0, s_pulse_right = 0, s_pulse_left = 0, s_pulse_circle = 0;
    static uint64_t s_pulse_cross = 0, s_pulse_block = 0;
    static uint64_t s_pulse_triangle = 0, s_pulse_square = 0, s_pulse_l3 = 0, s_pulse_tp = 0;
    static uint64_t s_pulse_grip[2] = {0, 0};
    /* a press of R1 while aiming, made whole: L2 down to s_aim_until, R1 up until s_aim_r1_from, then down to _to */
    static uint64_t s_aim_until = 0, s_aim_r1_from = 0, s_aim_r1_to = 0;
    static uint64_t s_melee_t = 0;
    static bool s_punch_ready[2] = {true, true};
    static int s_punch_hand = -1; /* the hand whose punch may still turn out a heavy one */
    const auto aim_r1 = [&](uint64_t hold_ms) {
        s_aim_r1_from = now_tsc + NS_TO_TSC(110000000ull);
        s_aim_r1_to = s_aim_r1_from + NS_TO_TSC(hold_ms * 1000000ull);
        s_aim_until = s_aim_r1_to + NS_TO_TSC(60000000ull);
    };
    static uint64_t s_sprint_until = 0, s_menu_chord_until = 0;
    static uint64_t s_cd_phone = 0, s_cd_reload = 0, s_cd_melee = 0, s_cd_menu = 0, s_cd_door = 0;
    static uint64_t s_cd_jump = 0, s_cd_interact = 0, s_cd_radio = 0, s_cd_horn = 0;
    const bool l1_held = s.ok[0] && (s.buttons[0] & SB_L1);
    const bool r1_held = s.ok[1] && (s.buttons[1] & SB_R1);
    /* Refresh VR_AIM_SENSE firing window immediately on Sense L2/R2 pull (zero 1-frame trigger lag). */
    if (!menu_open && !vr_seated() &&
        ((s.ok[0] && s.trig[0] > SENSE_TRIG_TOUCH) || (s.ok[1] && s.trig[1] > SENSE_TRIG_TOUCH)))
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
    /* the grips are hands from here on; what they close on says so with `took` */
    const bool grips = gestures_on && !menu_open && !g_vr_cf_flying /* L1 / R1 sink and rise there */ && have_aim && (aim.ok[0] || aim.ok[1]);
    const auto took = [&](int k) { s_grip_t[k] = 0; };
    if (grips)
    {
        sb &= ~((aim.ok[0] ? SB_L1 : 0u) | (aim.ok[1] ? SB_R1 : 0u));
        if (l1_held && r1_held && (sb & (SB_TRIANGLE | SB_CROSS | SB_CIRCLE))) /* the mod's own chords (menu.inc): recentre, yes, no */
            sb |= SB_L1 | SB_R1;
        const bool edge[2] = {l1_edge, r1_edge}, held[2] = {l1_held, r1_held};
        for (int k = 0; k < 2; k++)
        {
            const float *const v = aim.vel[k];
            if (edge[k] && aim.ok[k])
                s_grip_t[k] = now_tsc;
            else if (s_grip_t[k] && (!aim.ok[k] || v[0] * v[0] + v[1] * v[1] + v[2] * v[2] > 1.0f ||
                                     TSC_NS(s_grip_t[k], now_tsc) > SENSE_TAP_NS))
                s_grip_t[k] = 0; /* a fist on the move, or one that stays shut */
            if (s_grip_t[k] && !held[k])
                s_grip_t[k] = 0, s_pulse_grip[k] = seated_now && k ? 0 : now_tsc /* R1 is a shot in a seat */ + NS_TO_TSC(110000000ull);
        }
    }
    else
        s_grip_t[0] = s_grip_t[1] = 0;
    /* Anywhere: Overhead quick VR menu toggle (both hands raised + L1 + R1) */
    if (gestures_on && have_aim && aim.ok[0] && aim.ok[1] && aim.c[0][1] > 0.22f && aim.c[1][1] > 0.22f &&
        ((l1_edge && r1_held) || (r1_edge && l1_held)) && now_tsc >= s_cd_menu)
    {
        s_menu_chord_until = now_tsc + NS_TO_TSC(120000000ull);
        took(0), took(1);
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
                s_pulse_circle = now_tsc + NS_TO_TSC(120000000ull);
                sense_haptic_pulse(0, 25, 80, 35);
            }
            else if (drop < 0.16f && s_crouched)
            {
                s_crouched = false;
                s_pulse_circle = now_tsc + NS_TO_TSC(120000000ull);
                sense_haptic_pulse(0, 20, 70, 30);
            }
        }
        else
        {
            s_crouched = false;
            if (veh_kind == 0 && drop > 0.22f)
                sb |= SENSE_KEY_DUCK;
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
        took(0);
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
    /* THE WHEEL turns with the hands on it about its hub, in the room, not in the head's axes (until 2026-12-30: a look
     * at the mirror steered). Two hands: the line between them; one: that hand round the hub beside it. A hand that
     * comes or goes takes the wheel over as it stands; both off, it runs back to the middle. */
    const bool wheel_on = !menu_open && seated_now && veh_kind == 0 && have_head && !sw_on(SENSE_WHEEL_OFF_FLAG);
    uint32_t by = 0;
    /* THE RIM: a circle in the room, taken from where both hands are, open or shut - on recentring in the seat, as first
     * person comes to it (vr.inc g_vr_seat_fp_w), or with both held up in front as on a wheel (s_level: level is then
     * straight ahead). EACH HAND LEAVES IT BY ITSELF, pulled off the circle, and is the player's own again; laid back on it, or
     * its grip shut at it, it holds. Until 2026-12-31 both stayed on until one was 45 cm away, and hands at ease in front took
     * the wheel again and again: "I could not get them off the wheel" (owner) */
    static uint32_t s_rim = 0;                /* the hands on it */
    static bool s_rim_at = false, s_level = false, s_left = false; /* there is one; as above; a hand has left it */
    static float s_rim_hub[3] = {}, s_rim_n[3] = {}, s_rim_r[2] = {};
    static uint64_t s_rim_t[2] = {}, s_up_t = 0, s_stick_t = 0, s_take_t = 0;
    static bool s_take = false, s_had = false; /* asked for; held since sitting down, by whichever way */
    if (s.ok[0] && (abs((int)s.stick[0][0] - 128) > 40 || abs((int)s.stick[0][1] - 128) > 40))
        s_stick_t = now_tsc;
    static uint32_t s_rec = 0;
    static bool s_rec_known = false;
    const uint32_t rec = __atomic_load_n(&g_vr_recenter_w, __ATOMIC_ACQUIRE) + __atomic_load_n(&g_hotas_recenter_w, __ATOMIC_ACQUIRE) +
                         __atomic_load_n(&g_vr_seat_fp_w, __ATOMIC_ACQUIRE);
    if (s_rec_known && rec != s_rec && wheel_on)
        s_take = true, s_take_t = now_tsc;
    s_rec = rec, s_rec_known = true;
    if (!wheel_on)
        s_rim = 0, s_rim_at = s_level = s_left = s_take = s_had = false;
    if (s_take && TSC_NS(s_take_t, now_tsc) > 5000000000ull)
        s_take = false;
    bool up = false;
    if (wheel_on && !s_rim && !s_take && aim.ok[0] && aim.ok[1] && !l1_held && !r1_held &&
        !(s_stick_t && TSC_NS(s_stick_t, now_tsc) < 1000000000ull))
    { /* both up in front, a wheel's width apart; in the lap (0.50 m under the eyes and lower) they rest. For a quarter of a
       * second; once they have left the wheel, held up higher and further out, and for twice as long */
        const float dx = aim.c[1][0] - aim.c[0][0], dy = aim.c[1][1] - aim.c[0][1], dz = aim.c[1][2] - aim.c[0][2];
        const float apart = sqrtf(dx * dx + dy * dy), y = 0.5f * (aim.c[0][1] + aim.c[1][1]), z = s_left ? -0.28f : -0.18f;
        up = aim.c[0][2] < z && aim.c[1][2] < z && y < 0.05f && y > (s_left ? -0.34f : -0.44f) && fabsf(dz) < 0.18f &&
             apart > 0.14f && apart < 0.62f && dx > 0.12f;
    }
    if (!up)
        s_up_t = now_tsc;
    const bool lifted = up && TSC_NS(s_up_t, now_tsc) > (s_left ? 500000000ull : 250000000ull);
    if ((s_take || lifted) && aim.ok[0] && aim.ok[1])
    {
        float right[3];
        level_axes(right, s_rim_n);
        float a[3] = {aim.pt[1][0] - aim.pt[0][0], 0.0f, aim.pt[1][2] - aim.pt[0][2]};
        const float l = sqrtf(a[0] * a[0] + a[2] * a[2]);
        if (l > 0.08f)
            s_rim_n[0] = a[2] / l, s_rim_n[1] = 0.0f, s_rim_n[2] = -a[0] / l;
        for (int i = 0; i < 3; i++)
            s_rim_hub[i] = 0.5f * (aim.pt[0][i] + aim.pt[1][i]);
        s_level = !s_take, s_take = false;
        s_rim = 3u, s_rim_at = true, s_wheel_by = 0;
        s_rim_t[0] = s_rim_t[1] = now_tsc;
        for (int k = 0; k < 2; k++)
        {
            const float d[3] = {aim.pt[k][0] - s_rim_hub[0], aim.pt[k][1] - s_rim_hub[1], aim.pt[k][2] - s_rim_hub[2]};
            s_rim_r[k] = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        }
    }
    uint32_t loose = 0; /* on their way off it: they do not turn it any more */
    for (int k = 0; k < 2; k++)
    {
        const bool on = s_rim >> k & 1u;
        if (!s_rim_at || !aim.ok[k])
        {
            s_rim_t[k] = now_tsc;
            continue;
        }
        /* off the circle: along the column, and in or out; let go of at 16 cm for 0.15 s, held again within 8 for 0.25 */
        const float d[3] = {aim.pt[k][0] - s_rim_hub[0], aim.pt[k][1] - s_rim_hub[1], aim.pt[k][2] - s_rim_hub[2]};
        const float n = d[0] * s_rim_n[0] + d[1] * s_rim_n[1] + d[2] * s_rim_n[2];
        const float r = sqrtf(fmaxf(0.0f, d[0] * d[0] + d[1] * d[1] + d[2] * d[2] - n * n)) - s_rim_r[k];
        const float off = sqrtf(n * n + r * r);
        const bool grip = k ? r1_held : l1_held;
        if (on ? off < 0.16f : off > 0.08f || grip)
            s_rim_t[k] = now_tsc;
        else if (TSC_NS(s_rim_t[k], now_tsc) > (on ? 150000000ull : 250000000ull))
        {
            s_rim ^= 1u << k, s_rim_t[k] = now_tsc;
            s_left = true;
            sense_haptic_pulse(k, on ? 15 : 35, 110, 30);
        }
        if ((s_rim >> k & 1u) && off > 0.10f)
            loose |= 1u << k;
    }
    const uint32_t steer = s_rim & ~loose ? s_rim & ~loose : s_rim;
    if (wheel_on)
    {
        const bool edge[2] = {l1_edge, r1_edge}, held[2] = {l1_held, r1_held};
        for (int k = 0; k < 2; k++)
        {
            const float side = k ? aim.c[k][0] : -aim.c[k][0]; /* to its own side */
            if (aim.ok[k] && ((steer >> k & 1u) ||
                (held[k] && !(s_rim >> k & 1u) &&
                 ((s_wheel_by >> k & 1u) ||
                 (edge[k] && aim.c[k][2] < -0.16f && aim.c[k][2] > -0.70f && aim.c[k][1] < 0.02f && aim.c[k][1] > -0.55f &&
                  side < 0.30f && side > -0.12f)))))
                by |= 1u << k;
        }
    }
    s_had = s_had || by;
    const bool level = s_level && s_rim == 3u && by == 3u;
    if (by)
    {
        if (by != s_wheel_by)
        {
            for (int k = 0; k < 2; k++)
                if (by & ~s_wheel_by & (1u << k))
                    took(k), sense_haptic_pulse(k, s_rim >> k & 1u ? 0 : 35, 110, 40);
            __atomic_add_fetch(&g_sense_did[s_rim ? 4 : 3], 1u, __ATOMIC_RELAXED);
            s_wheel_base = s_wheel_by ? s_wheel_now : 0.0f;
            float ahead[3];
            level_axes(s_wheel_ax, ahead);
            if (by == 3u)
            {
                float a[3] = {aim.pt[1][0] - aim.pt[0][0], 0.0f, aim.pt[1][2] - aim.pt[0][2]};
                const float l = sqrtf(a[0] * a[0] + a[2] * a[2]);
                if (l > 0.08f)
                    s_wheel_ax[0] = a[0] / l, s_wheel_ax[2] = a[2] / l;
            }
            else
            {
                const int k = by == 2u;
                const float r = k ? -SENSE_WHEEL_R : SENSE_WHEEL_R; /* the hand is on the rim where the wheel's turn has it */
                for (int i = 0; i < 3; i++)
                    s_wheel_hub[i] = aim.pt[k][i] + r * cosf(s_wheel_base) * s_wheel_ax[i];
                s_wheel_hub[1] -= r * sinf(s_wheel_base);
            }
        }
        float d[3];
        if (by == 3u)
            for (int i = 0; i < 3; i++)
                d[i] = aim.pt[1][i] - aim.pt[0][i];
        else
            for (int i = 0; i < 3; i++)
                d[i] = by == 2u ? aim.pt[1][i] - s_wheel_hub[i] : s_wheel_hub[i] - aim.pt[0][i];
        /* clockwise from above the hub's level line: positive turns right */
        const float theta = atan2f(-d[1], d[0] * s_wheel_ax[0] + d[2] * s_wheel_ax[2]);
        if (by != s_wheel_by)
            s_wheel_ref = theta;
        if (level) /* open hands have no grip to slip: level is straight ahead, always */
            s_wheel_ref = s_wheel_base = 0.0f;
        float turn = theta - s_wheel_ref;
        if (turn > 3.14159265f)
            turn -= 6.2831853f;
        else if (turn < -3.14159265f)
            turn += 6.2831853f;
        s_wheel_now = fmaxf(-1.6f, fminf(1.6f, s_wheel_base + turn));
        const float dz = level ? 0.10f : 0.05f; /* 3 degrees; 6 with open hands, which are never quite level */
        const float a = fabsf(s_wheel_now) < dz ? 0.0f : s_wheel_now > 0.0f ? s_wheel_now - dz : s_wheel_now + dz;
        wheel_x = (uint8_t)(128 + (int)lroundf(fmaxf(-1.0f, fminf(1.0f, a / SENSE_WHEEL_FULL)) * 127.0f));
        wheel_steer = true;
    }
    s_wheel_by = by;
    if (!menu_open && seated_now && veh_kind == 0 && gestures_on && have_aim)
    {
        /* Left-door exit vehicle (△) */
        if (!(by & 1u) && !r1_held && l1_edge && aim.ok[0] && aim.c[0][0] < -0.32f && aim.c[0][2] < -0.08f && now_tsc >= s_cd_door)
        {
            s_pulse_triangle = now_tsc + NS_TO_TSC(120000000ull);
            s_cd_door = now_tsc + NS_TO_TSC(1000000000ull);
            took(0);
            sense_haptic_pulse(0, 60, 150, 55);
        }
        /* Dashboard dial: the vehicle menu (D-pad left held; a tap is the indicator) */
        if (!(by & 2u) && r1_edge && aim.ok[1] && aim.c[1][0] > 0.28f && aim.c[1][0] < 0.55f && aim.c[1][2] < -0.32f &&
            aim.c[1][1] < -0.28f && now_tsc >= s_cd_radio)
        {
            s_pulse_left = now_tsc + NS_TO_TSC(650000000ull);
            s_cd_radio = now_tsc + NS_TO_TSC(900000000ull);
            took(1);
            sense_haptic_pulse(1, 35, 130, 35);
        }
        /* Steering wheel center horn (L3) */
        if (!s_trig[0] && !s_trig[1] && now_tsc >= s_cd_horn)
        {
            for (int k = 0; k < 2; k++)
            {
                if (aim.ok[k] && !(by >> k & 1u) && fabsf(aim.c[k][0]) < 0.14f && aim.c[k][2] < -0.22f && aim.c[k][1] > -0.24f &&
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
    /* Aircraft: the stick between the knees or at the side, in the right hand while its grip is held; cross fires */
    if (!menu_open && seated_now && veh_kind > 0 && have_head && !sw_on(SENSE_WHEEL_OFF_FLAG) && aim.ok[1] && r1_held &&
        (s_fstick_grab || (r1_edge && aim.c[1][2] < -0.10f)))
    {
        if (!s_fstick_grab)
        {
            s_fstick_grab = true;
            memcpy(s_fstick_ref, aim.pt[1], 12);
            level_axes(s_fstick_ax[0], s_fstick_ax[1]);
            took(1);
            sense_haptic_pulse(1, 40, 120, 45);
        }
        float mv[2] = {};
        for (int a = 0; a < 2; a++)
            for (int i = 0; i < 3; i++)
                mv[a] += (aim.pt[1][i] - s_fstick_ref[i]) * s_fstick_ax[a][i];
        const float rx = fmaxf(-1.0f, fminf(1.0f, mv[0] / 0.16f)), py = fmaxf(-1.0f, fminf(1.0f, -mv[1] / 0.14f));
        fstick_x = (uint8_t)(128 + (int)lroundf(rx * 127.0f));
        fstick_y = (uint8_t)(128 + (int)lroundf(py * 127.0f));
        fstick_steer = true;
        if (sb & SB_CROSS)
            sb = (sb & ~SB_CROSS) | SB_R1;
    }
    else
        s_fstick_grab = false;
    bool car_aim = false;
    { /* the hands that hold the controls, for the arms; a grip of the other one in a seat is a shot from the window: it
       * goes where that hand's gun points (the triggers are the pedals there) */
        const uint32_t held = wheel_steer ? by : fstick_steer ? 2u : 0u;
        g_sense_wheel_hands = held;
        /* THE HANDS AS DRAWN: on the wheel in the game's own animation those that hold it, and both until they first take it
         * (sitting down); one that has left it is where the player has it */
        const uint32_t before = seated_now && veh_kind == 0 && !s_had ? (l1_held ? 0u : 1u) | (r1_held ? 0u : 2u) : 0u;
        g_sense_wheel_drawn = before | held | s_rim;
        car_aim = grips && seated_now && veh_kind == 0 && aim.ok[1] && r1_held && !(held & 2u) && !s_grip_t[1] && !s_holster;
        if (grips && seated_now && aim.ok[1] && r1_held && !(held & 2u) && !s_holster)
            __atomic_store_n(&g_vr_aim_until, now_tsc + NS_TO_TSC(500000000ull), __ATOMIC_RELAXED);
        if (car_aim)
        { /* the right trigger is the gun's, not the accelerator's: the left stick drives meanwhile */
            sb &= ~SB_R2;
            if (s_trig[1])
                sb |= SB_R1;
        }
    }
    /* THE HOLSTERS, as the owner laid them out (2026-12-31): over the right shoulder the long gun, at the right hip the
     * pistol, at the left hip the second one, over the left shoulder the explosives; a hand shut on the chest is the game's
     * whole loadout for as long as it stays shut, the right stick picking, Square healing. The same holster again puts the
     * weapon away - the long gun's within 2.5 s gives the other one. In a seat the right two and the chest are the loadout */
    static int s_holster_hand = 1;
    static struct
    {
        uint64_t t0, up; /* begun; the wheel seen (or waited for long enough). 0: none */
        sense_slot at;
    } s_draw = {};
    static int s_from = -1; /* the holster what is in the hand came from, and when */
    static uint64_t s_from_t = 0;
    static bool s_other = false;
    /* AN EMPTY SLOT: a pistol lies at the top or at the upper right, as the player picked it up, and the hip that asked the
     * other one gave nothing, 13 times in a session (console 2026-12-30). A hand still empty 1.3 s after the wheel shut asks
     * its pair by itself, once, and that is where this holster looks first from then on */
    static bool s_alt[2][2] = {}; /* the hips' pistols, right / left; the long guns, first / other */
    static int s_try = -1;
    static uint64_t s_try_t = 0;
    const auto slot_for = [&](int id) -> sense_slot {
        if (id == 1)
            return s_other != s_alt[1][s_other] ? HOLSTER_LONG2 : HOLSTER_LONG;
        return id == 2 ? HOLSTER_BOMB : (id == 3) != s_alt[0][id == 3] ? HOLSTER_PISTOL2 : HOLSTER_PISTOL;
    };
    if (s_draw.t0 || !grips || seated_now || g_sense_armed == 1)
        s_try_t = now_tsc, s_try = s_draw.t0 && grips && !seated_now ? s_try : -1;
    else if (s_try >= 0 && g_sense_armed == 0 && !s_holster && TSC_NS(s_try_t, now_tsc) > 1300000000ull)
    {
        bool &alt = s_alt[s_try == 1][s_try == 1 ? s_other : s_try == 3];
        alt = !alt;
        s_draw.t0 = now_tsc, s_draw.up = 0, s_draw.at = slot_for(s_try);
        s_from = s_try, s_from_t = now_tsc, s_try = -1;
    }
    if (grips && !s_holster && !s_draw.t0)
        for (int k = 0; k < 2; k++)
        {
            const float *const c = aim.c[k];
            const float side = k ? c[0] : -c[0];
            if (!(k ? r1_edge : l1_edge) || !aim.ok[k] || (g_sense_wheel_hands >> k & 1u))
                continue;
            const bool shoulder = c[1] > -0.20f && c[1] < 0.22f && c[2] > -0.12f && side > 0.10f;
            const bool hip = c[1] < -0.40f && side > (k ? 0.10f : 0.14f) && c[2] > -0.30f;
            const bool chest = fabsf(c[0]) < 0.13f && c[1] < -0.20f && c[1] > -0.42f && c[2] > -0.24f &&
                               !(k ? l1_held : r1_held) && !(k == 0 && (aim.support || aim.two_handed));
            if (chest || (seated_now && k && (shoulder || hip)))
            {
                s_holster = true, s_holster_hand = k;
                __atomic_add_fetch(&g_sense_drew[4], 1u, __ATOMIC_RELAXED);
            }
            else if (!seated_now && (shoulder || hip))
            {
                const int id = k ? (hip ? 0 : 1) : (hip ? 3 : 2);
                const bool ours = s_from == id && g_sense_armed != 0;
                const uint64_t since = s_from_t ? TSC_NS(s_from_t, now_tsc) : ~0ull;
                __atomic_add_fetch(&g_sense_drew[id], 1u, __ATOMIC_RELAXED);
                if (ours && since > (id == 1 ? 2500000000ull : 700000000ull))
                    s_pulse_grip[0] = now_tsc + NS_TO_TSC(110000000ull), s_from = -1, g_sense_stow_t = now_tsc; /* a tap of L1: put away */
                else
                {
                    s_other = ours && id == 1 && !s_other;
                    s_draw.t0 = now_tsc, s_draw.up = 0;
                    s_draw.at = slot_for(id);
                    s_try = g_sense_armed == 0 && id != 2 ? id : -1;
                    s_from = id, s_from_t = now_tsc;
                }
            }
            else
                continue;
            took(k);
            sense_haptic_pulse(k, 50, 145, 50);
            break;
        }
    s_holster = s_holster && grips && (s_holster_hand ? r1_held : l1_held);
    const bool holster_now = s_holster;
    if (menu_open || seated_now)
        s_draw.t0 = 0;
    /* On foot */
    if (!menu_open && !seated_now && have_aim && gestures_on)
    {
        /* Enter vehicle (△): both hands forward + simultaneous L1 + R1 tap */
        if (aim.ok[0] && aim.ok[1] && !s_trig[0] && !s_trig[1] && !aim.two_handed &&
            aim.c[0][2] < -0.25f && aim.c[1][2] < -0.25f &&
            ((l1_edge && r1_held) || (r1_edge && l1_held)) && now_tsc >= s_cd_door)
        {
            s_pulse_triangle = now_tsc + NS_TO_TSC(120000000ull);
            s_cd_door = now_tsc + NS_TO_TSC(1000000000ull);
            took(0), took(1);
            sense_haptic_pulse(0, 60, 150, 55);
            sense_haptic_pulse(1, 60, 150, 55);
        }
        /* Face zone left-hand L1: short tap = Phone (D-pad Up), hold 0.45 s = Quick Map (Touchpad) */
        const bool left_face = aim.ok[0] && aim.c[0][1] > -0.14f && aim.c[0][2] > -0.36f && fabsf(aim.c[0][0]) < 0.26f &&
                               !(aim.c[0][2] > -0.12f && aim.c[0][0] < -0.10f) /* the shoulder's */;
        if (left_face && l1_edge && now_tsc >= s_cd_phone)
        {
            s_face_l1_t = now_tsc;
            s_face_map_fired = false;
            took(0);
        }
        else if (s_face_l1_t)
        {
            if (l1_held)
            {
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
        /* RELOAD, as in Resident Evil 4: a grip at the middle of the belt (its sides are the pistols) takes a magazine, held there until it is brought to
         * the gun; let go before, it is dropped */
        if (l1_edge && aim.ok[0] && aim.c[0][1] < -0.43f && fabsf(aim.c[0][0]) < 0.14f && aim.c[0][2] > -0.30f && g_sense_armed != 0 &&
            !s_holster && !s_draw.t0)
        {
            s_mag = true;
            took(0);
            sense_haptic_pulse(0, 35, 130, 45);
        }
        s_mag = s_mag && l1_held && aim.ok[0];
        if (s_mag && aim.ok[1] && now_tsc >= s_cd_reload)
        {
            const float dx = aim.c[0][0] - aim.c[1][0], dy = aim.c[0][1] - aim.c[1][1], dz = aim.c[0][2] - aim.c[1][2];
            if (dx * dx + dy * dy + dz * dz < 0.16f * 0.16f)
            {
                s_mag = false;
                __atomic_add_fetch(&g_sense_did[5], 1u, __ATOMIC_RELAXED);
                aim_r1(110);
                s_cd_reload = now_tsc + NS_TO_TSC(1000000000ull);
                sense_haptic_pulse(0, 85, 200, 75);
                sense_haptic_pulse(1, 85, 200, 75);
            }
        }
        /* GRABBING: a hand reached out, or down to the floor or a table, and closed: interact (triangle) for as long as it
         * stays shut, 1.2 s at most. Held shut low down, L1 after it: GTA VI's prompt for a weapon on the ground [INFERENCE:
         * from its trailers' prompts]. Either hand; a slow one (a fast one is a punch) */
        static int s_grab = -1;
        static uint64_t s_grab_t = 0;
        static bool s_grab_low = false;
        for (int k = 0; k < 2 && s_grab < 0; k++)
        {
            const float *const c = aim.c[k], *const v = aim.vel[k];
            const float side = k ? c[0] : -c[0];
            const bool low = c[1] < -0.55f && (c[2] < -0.30f || side < 0.10f);
            const bool out = c[2] < -0.34f && c[1] > -0.56f && c[1] < 0.20f;
            if ((k ? r1_edge : l1_edge) && !(k ? l1_held : r1_held) && aim.ok[k] && (low || out) && !s_trig[0] && !s_trig[1] &&
                !(aim.two_handed && g_sense_armed == 1) && !s_holster && !s_draw.t0 && !s_mag && !s_face_l1_t && now_tsc >= s_cd_interact &&
                v[0] * v[0] + v[1] * v[1] + v[2] * v[2] < 1.2f * 1.2f)
            {
                s_grab = k, s_grab_t = now_tsc, s_grab_low = low;
                s_pulse_triangle = now_tsc + NS_TO_TSC(120000000ull);
                took(k);
                sense_haptic_pulse(k, 60, 150, 50);
                __atomic_add_fetch(&g_sense_did[2], 1u, __ATOMIC_RELAXED);
            }
        }
        if (s_grab >= 0)
        {
            const uint64_t ns = TSC_NS(s_grab_t, now_tsc);
            const uint64_t tri = s_grab_low ? 300000000ull : 1200000000ull;
            if (!aim.ok[s_grab] || !(s_grab ? r1_held : l1_held) || ns > 1200000000ull)
                s_grab = -1, s_cd_interact = now_tsc + NS_TO_TSC(300000000ull);
            else if (ns < tri)
                sb |= SENSE_KEY_USE;
            else if (ns > 420000000ull && ns < 560000000ull)
                sb |= SB_L1;
        }
        /* Pumping both arms with the stick forward is running, not boxing */
        static uint64_t s_pump = 0;
        const bool pumps = s.ok[0] && s.stick[0][1] < 55 && aim.ok[0] && aim.ok[1] &&
                             (aim.vel[0][1] * aim.vel[1][1] < -0.25f || aim.vel[0][2] * aim.vel[1][2] < -0.25f);
        if (pumps)
            s_pump = now_tsc; /* the arms pass each other's still points within a stride: it goes on through them */
        const bool pumping = pumps || (s_pump && s.ok[0] && s.stick[0][1] < 55 && TSC_NS(s_pump, now_tsc) < 400000000ull);
        /* A closed hand with nothing in it is a fist: its trigger is not the game's (R2 there grabs the opponent, L2 aims) */
        if (g_sense_armed == 0)
            sb &= ~((l1_held ? SB_L2 : 0u) | (r1_held ? SB_R2 : 0u));
        /* Punch: a hand - a fist, or open and a little faster - driven away from the chest, straight, hooked or upwards,
         * well out in front. Fast ones are heavy
         * (the button held). The hand must slow down before it can hit again; the other one need not wait */
        for (int k = 0; k < 2; k++)
        {
            static uint64_t s_lost[2] = {0u, 0u};
            if (!aim.ok[k])
            {
                s_punch_ready[k] = true, s_lost[k] = now_tsc;
                continue;
            }
            const float r[3] = {aim.c[k][0], aim.c[k][1] + 0.28f, aim.c[k][2] - 0.05f}; /* from the chest */
            const float *const v = aim.pk[k], *const vn = aim.vel[k];
            const float rl = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
            const float sp = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            const float sp_now = sqrtf(vn[0] * vn[0] + vn[1] * vn[1] + vn[2] * vn[2]);
            const float out = rl > 0.05f ? (v[0] * r[0] + v[1] * r[1] + v[2] * r[2]) / rl : 0.0f;
            if (sp > SENSE_PUNCH_MAX_MPS)
                s_lost[k] = now_tsc;
            if (s_lost[k] && TSC_NS(s_lost[k], now_tsc) < 120000000ull)
                continue; /* just found again: its speed is a jump's */
            if (sp_now < SENSE_PUNCH_REARM_MPS)
                s_punch_ready[k] = true;
            /* a punch is pressed as it sets off, before its full speed shows: that comes within the next 100 ms, and
             * holds the button on for a heavy one */
            if (s_punch_hand == k && (sp > SENSE_PUNCH_HEAVY_MPS || TSC_NS(s_melee_t, now_tsc) > 100000000ull))
            {
                s_punch_hand = -1;
                if (sp > SENSE_PUNCH_HEAVY_MPS)
                {
                    s_pulse_square = s_melee_t + NS_TO_TSC(420000000ull);
                    s_cd_melee = s_melee_t + NS_TO_TSC(700000000ull);
                    sense_haptic_pulse(k, 255, 230, 140);
                }
            }
            const bool fist = k ? r1_held : l1_held;
            if ((fist || !(k && g_sense_armed == 1)) && s_punch_ready[k] && !pumping && !(g_sense_armed != 0 && s_trig[1]) &&
                (fist || !s_trig[0]) && !s_mag && s_grab != k && !(aim.two_handed && g_sense_armed == 1) && !g_sense_prop && now_tsc >= s_cd_melee &&
                out > (fist ? SENSE_PUNCH_MPS : SENSE_PUNCH_OPEN_MPS) && rl > 0.26f && aim.c[k][2] < -0.14f)
            {
                s_punch_ready[k] = false;
                s_punch_hand = k;
                __atomic_add_fetch(&g_sense_did[k], 1u, __ATOMIC_RELAXED);
                s_melee_t = now_tsc;
                s_pulse_square = now_tsc + NS_TO_TSC(110000000ull);
                s_cd_melee = now_tsc + NS_TO_TSC(260000000ull);
                sense_haptic_pulse(k, 190, 230, 80);
                break;
            }
        }
        /* Guard: both fists up before the face within 5 s of a punch blocks (outside a fight cross would jump) */
        if (s_melee_t && TSC_NS(s_melee_t, now_tsc) < 5000000000ull && g_sense_armed != 1 && aim.ok[0] && aim.ok[1] &&
            now_tsc >= s_pulse_square)
        {
            bool up = true;
            for (int k = 0; k < 2; k++)
                up = up && aim.c[k][1] > -0.20f && aim.c[k][1] < 0.15f && fabsf(aim.c[k][0]) < 0.24f &&
                     aim.c[k][2] < -0.12f && aim.c[k][2] > -0.42f && fabsf(aim.vel[k][2]) < 1.0f;
            if (up)
                s_pulse_block = now_tsc + NS_TO_TSC(60000000ull), s_melee_t = now_tsc;
        }
        /* Jump / vault: a real hop, or both hands thrown up */
        const bool hop = aim.head_vy > 1.3f && g_vr_6dof_ref[1] != 0.0f && g_vr_head_y > g_vr_6dof_ref[1] + 0.05f;
        if (!s_trig[0] && !s_trig[1] && now_tsc >= s_cd_jump &&
            (hop || (aim.ok[0] && aim.ok[1] && aim.vel[0][1] > 1.75f && aim.vel[1][1] > 1.75f)))
        {
            s_pulse_cross = now_tsc + NS_TO_TSC(120000000ull);
            s_cd_jump = now_tsc + NS_TO_TSC(800000000ull);
            sense_haptic_pulse(0, 75, 160, 65);
            sense_haptic_pulse(1, 75, 160, 65);
        }
        /* Arm-swing run: L3 once a start, again only after the arms have rested */
        if (pumping && !s_trig[0] && !s_trig[1] &&
            (fabsf(aim.vel[0][1] - aim.vel[1][1]) > 1.75f || fabsf(aim.vel[0][2] - aim.vel[1][2]) > 1.75f))
        {
            if (now_tsc >= s_sprint_until)
                s_pulse_l3 = now_tsc + NS_TO_TSC(120000000ull);
            s_sprint_until = now_tsc + NS_TO_TSC(700000000ull);
        }
    }
    else
        s_face_l1_t = 0, s_mag = false, s_melee_t = 0, s_aim_until = 0, s_aim_r1_to = 0;
    g_sense_mag = s_mag;
    if (now_tsc < s_pulse_up)
        sb |= SB_UP;
    if (now_tsc < s_pulse_right)
        sb |= SB_RIGHT;
    if (now_tsc < s_pulse_left)
        sb |= SB_LEFT;
    if (now_tsc < s_pulse_circle)
        sb |= SENSE_KEY_CROUCH;
    if (now_tsc < s_pulse_triangle)
        sb |= SENSE_KEY_USE;
    if (now_tsc < s_pulse_square)
        sb |= SENSE_KEY_MELEE;
    if (now_tsc < s_pulse_cross)
        sb |= SENSE_KEY_JUMP;
    if (now_tsc < s_pulse_block)
        sb |= SENSE_KEY_BLOCK;
    if (now_tsc < s_pulse_l3)
        sb |= SENSE_KEY_RUN;
    if (now_tsc < s_pulse_grip[0] && !menu_open)
        sb |= SB_L1;
    if (now_tsc < s_pulse_grip[1] && !menu_open)
        sb |= SB_R1;
    if (now_tsc < s_pulse_tp)
        sb |= SB_TOUCHPAD;
    const bool made_aim = now_tsc < s_aim_until;
    if (made_aim)
    {
        sb |= SB_L2;
        sb = now_tsc >= s_aim_r1_from && now_tsc < s_aim_r1_to ? sb | SB_R1 : sb & ~SB_R1;
    }
    if (now_tsc < s_menu_chord_until)
        sb |= SB_L1 | SB_R1 | SB_TOUCHPAD;
    /* in the loadout circle drops the weapon and cross opens its parts: no gesture's press gets there */
    if (holster_now)
        sb = (sb & ~((now_tsc < s_pulse_circle ? SENSE_KEY_CROUCH : 0u) | (now_tsc < s_pulse_cross ? SENSE_KEY_JUMP : 0u) |
                     (now_tsc < s_pulse_square ? SENSE_KEY_MELEE : 0u))) | SB_L1;
    bool draw_stick = false;
    if (s_draw.t0)
    {
        const uint64_t ns = TSC_NS(s_draw.t0, now_tsc);
        if (!s_draw.up && ns > 60000000ull && ((*(const volatile uint8_t *)(uintptr_t)SENSE_VA_WHEEL & 4u) || ns > 450000000ull))
            s_draw.up = now_tsc;
        const uint64_t on = s_draw.up ? TSC_NS(s_draw.up, now_tsc) : 0u;
        const uint64_t let_go = 240000000ull;
        sb &= ~(SB_R1 | SB_L1 | SB_L2 | SB_R2 | SB_CIRCLE | SB_CROSS | SB_SQUARE | SB_TRIANGLE);
        if (!s_draw.up || on < let_go)
            sb |= SB_L1;
        draw_stick = s_draw.up != 0;
        if (s_draw.up && on > let_go + 60000000ull)
            s_draw.t0 = 0;
    }
    g_sense_drawing = s_draw.t0 != 0;
    /* SNAP TURN (vr.inc vr_snap_step): on foot, the menu shut, not flying, the right stick's x past 95 of 128 asks for
     * one step and must come back under 45 before the next (GTAVXR's thresholds); its y still goes to the game. In a
     * vehicle, the menu or the fly it is the game's right stick as before */
    static bool s_snap_armed = true;
    const bool snap = right_stick && s.ok[1] && g_vr_snap_deg > 0.0f && !menu_open && !vr_seated() && !g_vr_cf_flying &&
                      !s_holster && !s_draw.t0; /* the stick picks from the loadout */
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
            const bool own = !(car_aim && k) && !(grips && !seated_now && g_sense_armed == 0 && (k ? r1_held : l1_held));
            uint8_t &tr = d[k ? 9 : 8]; /* a gun's or a fist's trigger is not the pedal or the game's */
            tr = own && s.trig[k] > tr ? s.trig[k] : tr;
        }
    if (car_aim && s.ok[0])
    { /* the left stick is the pedals: up the accelerator, down the brake */
        const int y = (int)s.stick[0][1] - 128;
        const int p = y > 24 || y < -24 ? (abs(y) - 24) * 255 / 103 : 0;
        uint8_t &tr = d[y < 0 ? 9 : 8];
        tr = p > 255 ? 255 : p > tr ? (uint8_t)p : tr;
        if (p > (int)SENSE_TRIG_ON)
            b |= y < 0 ? SB_R2 : SB_L2;
    }
    if (made_aim)
        d[8] = 255;
    if (draw_stick)
        d[6] = (uint8_t)(128 + s_draw.at.x), d[7] = (uint8_t)(128 + s_draw.at.y);
    if (s_draw.t0)
        d[8] = d[9] = 0;
    memcpy(d, &b, 4);
    d[0x4c] = 1;
    __atomic_add_fetch(&g_sense_folds, 1u, __ATOMIC_RELAXED);
}

/* v turned by the unit quaternion q (xyzw) */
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
static bool sense_bore(float rua[3]); /* ik.inc: the held gun's muzzle from the palm - right, up, ahead (m) */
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
        memcpy(sa.pt[k], pos, 12);
        memcpy(sa.qt[k], q, 16);
        sense_qrot(ci, b.vel[k], sa.vel[k]);
        sense_qrot(ci, b.pk[k], sa.pk[k]);
    }
    sa.head_vy = b.head_vy;
    /* Latest button/trigger snapshot for the two-handed grip. */
    const uint32_t sn_seq = __atomic_load_n(&g_sense_seq, __ATOMIC_ACQUIRE);
    const sense_snap sn = sn_seq ? g_sense_s[sn_seq & 1u] : sense_snap{};
    const bool l1_down = sn.ok[0] && (sn.buttons[0] & SB_L1);
    /* Two-handed weapon stabilization when left grip is held with left hand ahead of right hand. */
    float raw_aim_t[3];
    float raw_aim[3] = {hdir[1][0], hdir[1][1], hdir[1][2]};
    /* the left hand on the gun: closed ahead of the right one and near it, and until it opens. Two fists are not that */
    static bool s_two = false, s_l1_was = false;
    const bool l1_new = l1_down && !s_l1_was;
    s_l1_was = l1_down;
    s_two = s_two && l1_down;
    if (sa.ok[0] && sa.ok[1] && l1_down && (s_two || l1_new) && g_sense_armed != 0 && !g_sense_mag && !g_sense_menu_open &&
        !vr_seated())
    {
        const float d[3] = {hc[0][0] - hc[1][0], hc[0][1] - hc[1][1], hc[0][2] - hc[1][2]};
        const float dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        const float fwd = d[0] * hdir[1][0] + d[1] * hdir[1][1] + d[2] * hdir[1][2];
        s_two = dist >= (s_two ? 0.12f : 0.18f) && dist <= (s_two ? 0.75f : 0.55f) && fwd > (s_two ? 0.10f : 0.15f); /* a long gun's; nearer it is a pistol's (below) */
        if (s_two)
        {
            sa.two_handed = true;
            raw_aim[0] = d[0] / dist;
            raw_aim[1] = d[1] / dist;
            raw_aim[2] = d[2] / dist;
        }
    }
    /* the left hand at the gun, closed or not, as a player holds a pistol: beside or under the right one, where "ahead of
     * it" above never is. The arm takes the game's own hold of the gun (ik.inc); the barrel still follows the right hand */
    static bool s_sup = false;
    if (sa.ok[0] && sa.ok[1] && g_sense_armed == 1 && !g_sense_prop && !g_sense_mag && !g_sense_menu_open && !vr_seated())
    {
        const float d[3] = {hc[0][0] - hc[1][0], hc[0][1] - hc[1][1], hc[0][2] - hc[1][2]};
        const float along = d[0] * hdir[1][0] + d[1] * hdir[1][1] + d[2] * hdir[1][2];
        const float off2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2] - along * along;
        const float side = s_sup ? 0.19f : 0.14f;
        s_sup = off2 < side * side && along > (s_sup ? -0.12f : -0.08f) && along < (s_sup ? 0.24f : 0.18f);
    }
    else
        s_sup = false;
    sa.support = s_sup || sa.two_handed;
    g_sense_support = sa.support;
    /* smoothed in the tracker's space: in the head's (until v33) the ray trailed every turn of the head */
    sense_qrot(render.quat, raw_aim, raw_aim_t);
    /* Exponential smoothing on right aim direction (stronger damping when two-handed or cheek-welded). */
    static float s_smooth_dir[3] = {0.0f, 0.0f, -1.0f};
    static bool s_smooth_init = false;
    if (sa.ok[1])
    {
        const bool cheek_weld = !g_sense_menu_open && !vr_seated() && hc[1][2] > -0.24f && hc[1][1] > -0.18f &&
                                fabsf(hc[1][0]) < 0.22f;
        /* steady while it is held on something, at once with the hand while that turns: 1.5 degrees behind and more is all but
         * the hand itself */
        const float steady = sa.two_handed || sa.support ? 0.18f : (cheek_weld ? 0.18f : 0.24f);
        const float cd[3] = {raw_aim_t[1] * s_smooth_dir[2] - raw_aim_t[2] * s_smooth_dir[1],
                             raw_aim_t[2] * s_smooth_dir[0] - raw_aim_t[0] * s_smooth_dir[2],
                             raw_aim_t[0] * s_smooth_dir[1] - raw_aim_t[1] * s_smooth_dir[0]};
        const float behind = sqrtf(cd[0] * cd[0] + cd[1] * cd[1] + cd[2] * cd[2]);
        const float alpha = !s_smooth_init ? 1.0f : steady + (0.85f - steady) * fminf(1.0f, behind / 0.026f);
        float sd[3] = {s_smooth_dir[0] + alpha * (raw_aim_t[0] - s_smooth_dir[0]),
                       s_smooth_dir[1] + alpha * (raw_aim_t[1] - s_smooth_dir[1]),
                       s_smooth_dir[2] + alpha * (raw_aim_t[2] - s_smooth_dir[2])};
        const float sl = sqrtf(sd[0] * sd[0] + sd[1] * sd[1] + sd[2] * sd[2]);
        if (sl > 1e-5f)
        {
            for (int i = 0; i < 3; i++)
                sd[i] /= sl;
            memcpy(s_smooth_dir, sd, 12);
            s_smooth_init = true;
        }
        memcpy(sa.aim_trk, s_smooth_dir, 12);
        sense_qrot(ci, s_smooth_dir, sa.aim_dir);
        memcpy(hdir[1], sa.aim_dir, 12);
    }
    else
        s_smooth_init = false;
    /* THE RAY LEAVES THE GUN'S BARREL (owner 2026-12-30: it came out of the index finger): where its muzzle lies from the
     * palm, along the ray, the controller's up and the right of both (ik.inc measures it on the gun drawn) */
    float bore[3] = {}; /* from the controller, in the head's axes */
    bool have_bore = false;
    memcpy(sa.ray_t, sa.pt[1], 12);
    if (sa.ok[1] && g_vr_ik_active && g_sense_armed == 1 && !g_sense_prop && !g_sense_menu_open)
    {
        float rua[3];
        if (sense_bore(rua))
        {
            static const float UP[3] = {0.0f, 0.96592583f, -0.25881905f};
            float u[3];
            sense_qrot(sa.qt[1], UP, u);
            const float *const f3 = sa.aim_trk;
            const float uf = u[0] * f3[0] + u[1] * f3[1] + u[2] * f3[2];
            for (int i = 0; i < 3; i++)
                u[i] -= uf * f3[i];
            const float ul = sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
            if (ul > 0.1f)
            {
                for (int i = 0; i < 3; i++)
                    u[i] /= ul;
                const float rt[3] = {f3[1] * u[2] - f3[2] * u[1], f3[2] * u[0] - f3[0] * u[2], f3[0] * u[1] - f3[1] * u[0]};
                float bt[3];
                for (int i = 0; i < 3; i++)
                    bt[i] = rua[0] * rt[i] + rua[1] * u[i] + rua[2] * f3[i];
                sense_qrot(ci, bt, bore);
                have_bore = true;
                for (int i = 0; i < 3; i++) /* vrstereo.comp counts from the capsule's near end, SENSE_POINTER_M behind the muzzle */
                    sa.ray_t[i] = sa.pt[1][i] + bt[i] - SENSE_POINTER_M * f3[i];
            }
        }
    }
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
        float from[3];
        for (int i = 0; i < 3; i++)
            from[i] = hc[k][i] + (k && have_bore ? bore[i] - SENSE_POINTER_M * hdir[k][i] : 0.0f);
        const float tip[3] = {from[0] + SENSE_POINTER_M * hdir[k][0], from[1] + SENSE_POINTER_M * hdir[k][1],
                              from[2] + SENSE_POINTER_M * hdir[k][2]};
        uint32_t *const h = w + 4 + 12 * k;
        memcpy(h, from, 12);
        memcpy(h + 3, &r, 4);
        memcpy(h + 4, tip, 12);
        memcpy(h + 7, &pr, 4);
        h[8] = COLOUR[k];
        w[0] |= 1u << k;
    }
    if (sa.ok[1] && !sw_on(SENSE_LASER_OFF_FLAG) && (menu_open || (g_vr_aim_mode == VR_AIM_SENSE && !(vr_seated() && (g_sense_wheel_drawn & 2u)) && !g_sense_prop && (g_sense_armed != 0 || vr_seated()))))
    {
        const float llen = sa.menu_hit ? sa.menu_dist : (menu_open ? 2.0f : 25.0f);
        /* a weapon's red laser; the menu's pointer apart from it (vrstereo.comp hands_at) */
        const uint32_t lcol = menu_open ? 0xffd62fffu : 0xff1808ffu;
        memcpy(&w[2], &llen, 4);
        w[3] = lcol;
        w[0] |= 4u | (menu_open ? 8u : 0u);
    }
    /* the arms are in the picture: the marker spheres go (the laser stays) */
    if (g_vr_ik_active && !menu_open && !sw_on(SENSE_SPHERES_FLAG))
        w[0] |= 16u;
}
/* with vr.inc's half-minute lines: what the hands did, so a session says which gesture was missed */
static void sense_log_line(void)
{
    flog(VR_LOG,
         "sense: punches L %u R %u, grabs %u, the wheel taken by grips %u, by open hands %u, reloads %u | fastest L %.1f R %.1f m/s, left on the gun %d | armed %d%s | from the eyes "
         "L %.2f %.2f %.2f R %.2f %.2f %.2f | the ray meets something at %.1f m | rumble %s, trigger effects %s on the Sense\n",
         (unsigned)g_sense_did[0], (unsigned)g_sense_did[1], (unsigned)g_sense_did[2], (unsigned)g_sense_did[3], (unsigned)g_sense_did[4],
         (unsigned)g_sense_did[5], (double)g_sense_top[0], (double)g_sense_top[1], (int)g_sense_support, (int)g_sense_armed,
         g_sense_prop ? " (a thing, no weapon: that arm and the HUD are the game's)" : "", (double)g_sense_at[0][0], (double)g_sense_at[0][1], (double)g_sense_at[0][2],
         (double)g_sense_at[1][0], (double)g_sense_at[1][1], (double)g_sense_at[1][2], (double)g_vr_aim_dist,
         sense_out_fresh(g_sense_vib_t) ? "is" : "NOT", sense_out_fresh(g_sense_trig_t) ? "are" : "NOT");
    flog(VR_LOG, "sense: the game's haptics: %u buffers seen, the loudest since the last line L %.3f R %.3f, its rumble %u / %u | fingers "
         "(thumb index grip) L %.2f %.2f %.2f R %.2f %.2f %.2f | from the holsters: pistol %u, long gun %u, explosives %u, second pistol %u, the loadout by hand %u\n",
         (unsigned)g_hap_seen, (double)g_hap_sense_top[0] * 0.001, (double)g_hap_sense_top[1] * 0.001, (unsigned)(g_game_vib & 0xffu),
         (unsigned)(g_game_vib >> 8 & 0xffu), (double)g_sense_curl[0][0], (double)g_sense_curl[0][1], (double)g_sense_curl[0][2],
         (double)g_sense_curl[1][0], (double)g_sense_curl[1][1], (double)g_sense_curl[1][2], (unsigned)g_sense_drew[0], (unsigned)g_sense_drew[1],
         (unsigned)g_sense_drew[2], (unsigned)g_sense_drew[3], (unsigned)g_sense_drew[4]);
    g_hap_sense_top[0] = 0.0f, g_hap_sense_top[1] = 0.0f;
    g_sense_top[0] = 0.0f, g_sense_top[1] = 0.0f;
}
