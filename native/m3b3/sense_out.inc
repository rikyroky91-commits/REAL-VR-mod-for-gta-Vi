/* ---- THE GAME'S RUMBLE AND TRIGGER EFFECTS, ON THE SENSE CONTROLLERS (2026-12-30) ----
 * Included before vr.inc: sense.inc sends (the VR thread), vib.inc hears the game and quiets the DualSense (its threads).
 * libScePad 14.42, read from its code: scePadSetVibration and scePadSetTriggerEffect look the handle's port type up and
 * turn types 3 and 4 - the Sense controllers - away (0x80920003 / 0x80920001). Until v36 the mod called the first of
 * them and dropped the answer: nothing ever reached a Sense. Theirs are
 *   scePadVrControllerSetVibration(handle, intensity 0..255)       one motor, the byte itself, not a pointer
 *   scePadVrControllerSetVibrationMode(handle, mode)               1 the haptics audio, 2 the strengths above
 *   scePadVrControllerSetTriggerEffect(handle, const effect *)     56 bytes: {u32 mode; u32 0; u8 command[48]}
 * and that effect is one half of the DualSense's parameter, which is {u8 mask (L2 1, R2 2); u8 0[7]; effect l2, r2}. */
extern "C" int32_t scePadVrControllerSetVibration(int32_t handle, uint8_t intensity);
extern "C" int32_t scePadVrControllerSetVibrationMode(int32_t handle, uint32_t mode);
extern "C" int32_t scePadVrControllerSetTriggerEffect(int32_t handle, const void *effect);
extern "C" int32_t scePadSetVibrationMode(int32_t handle, uint32_t mode); /* the DualSense's: 1 haptics audio, 2 strengths */
static volatile int32_t g_game_pad = -1;             /* the handle the game sends its rumble to (vib.inc) */
static volatile uint32_t g_hap_seen = 0;             /* haptics buffers the game played since the start */
static volatile float g_hap_sense_top[2] = {};       /* for the log: the loudest of them, x1000 */
#define TRIG_FX_BYTES 56u
#define TRIG_PARAM_BYTES 0x78u
struct trig_param
{
    uint8_t mask, zero[7];
    uint8_t fx[2][TRIG_FX_BYTES]; /* L2, R2 */
};
static_assert(sizeof(trig_param) == TRIG_PARAM_BYTES, "scePadSetTriggerEffect's parameter");
static volatile uint32_t g_hap_sense_milli[2] = {0u, 0u}; /* the haptics port's loudest sample since the last tick, left / right */
static volatile bool g_hap_audio_hooked = false;
static volatile uint32_t g_game_vib = 0; /* scePadSetVibration's latest: large | small << 8 */
static volatile uint64_t g_game_vib_t = 0;
alignas(8) static trig_param g_trig_game = {}; /* the game's effects as last asked for, both triggers */
static volatile uint32_t g_trig_seq = 0;       /* even: stable */
static volatile int32_t g_trig_handle = -1;    /* the DualSense's */
static uint64_t g_trig_orig = 0;               /* the library's scePadSetTriggerEffect */
/* when a Sense last took a vibration / an effect: the DualSense is still while that is fresh, and has its own back
 * when the Sense are off, refuse, or VR ends */
static volatile uint64_t g_sense_vib_t = 0, g_sense_trig_t = 0;
static bool sense_out_fresh(const volatile uint64_t &t)
{
    const uint64_t v = __atomic_load_n(&t, __ATOMIC_ACQUIRE);
    return v && TSC_NS(v, tsc()) < 500000000ull;
}
static bool trig_game_get(trig_param *out)
{
    for (int i = 0; i < 4; i++)
    {
        const uint32_t a = __atomic_load_n(&g_trig_seq, __ATOMIC_ACQUIRE);
        if (a & 1u)
            continue;
        memcpy(out, &g_trig_game, sizeof(*out));
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (a == __atomic_load_n(&g_trig_seq, __ATOMIC_RELAXED))
            return true;
    }
    return false;
}
/* the DualSense's triggers: off when the Sense take the effects over, the game's again when they are given back */
static void trig_dualsense(bool quiet)
{
    const int32_t h = g_trig_handle;
    if (h < 0 || !g_trig_orig)
        return;
    alignas(8) trig_param p = {};
    if (!quiet && !trig_game_get(&p))
        return;
    p.mask = 3;
    ((int32_t(*)(int32_t, const void *))(uintptr_t)g_trig_orig)(h, &p);
}
