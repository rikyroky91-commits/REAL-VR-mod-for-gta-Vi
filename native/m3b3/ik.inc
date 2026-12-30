/* ik.inc: Phase 3 - Real 3D Game Arms, Hands & Held Weapon IK for EU PPSA01547 (RAGE 9 crSkeleton).
 *
 * Drives GTA VI's animated 3D player arms, forearm/wrist roll helpers, hands, fingers, PH_R_Hand/PH_L_Hand,
 * and held weapon CObject directly from PS VR2 Sense 6DoF poses.
 *
 * Hooked cleanly via .data.rel.ro vtable slots (EU PPSA01547, zero code patching):
 *   - Primary CPedDrawHandler   vtable 0x0a2a92e0 slot +2 (0x0a2a92f0 -> 0x06282b80)
 *   - Variant CPedDrawHandler   vtable 0x0a2a94c0 slot +2 (0x0a2a94d0 -> 0x010b2230)
 *   - CObject DrawHandler (x4)  0x0a2e7c28 / 0x0a2e8868 -> 0x007e55b0, 0x0a2e7a88 / 0x0a2e84e8 -> 0x007e1fa0
 *
 * Enabled by default on foot in first person whenever Sense controllers are tracked.
 * Optional flags:
 *   /data/vivr/ps5-fg-vr-ik-off          disable Skeleton IK (live, or menu: More head & ride -> Sense 3D arms)
 *   /data/vivr/ps5-fg-sense-spheres      keep the blue / orange marker spheres while the arms follow (to line them up)
 */
#include "arm_math.h" /* the solver, tested on the host: tests/arm_math_test.cpp */
#define VR_IK_OFF_FLAG VIVR_DIR "ps5-fg-vr-ik-off"

/* Disassembly-verified EU PPSA01547 ECS table (0x00010610), DrawHandler vtables & crSkeleton bone hashes */
#define IK_VA_ECS_TABLE     (GAME_BASE + 0x0e68be20ull)
#define IK_VA_FIND_BONE     (GAME_BASE + 0x015ed4b0ull) /* crSkeleton::ConvertBoneIdToIndex (leaf, read-only) */
#define IK_VA_PED_DH_SLOT   (GAME_BASE + 0x0a2a92f0ull) /* CPedDrawHandler vtable 0x0a2a92e0 slot +2 */
#define IK_VA_PED_DH_ORIG   (GAME_BASE + 0x06282b80ull) /* CPedDrawHandler::UpdateDrawData */
#define IK_VA_PED_DH2_SLOT  (GAME_BASE + 0x0a2a94d0ull) /* Variant CPedDrawHandler vtable 0x0a2a94c0 slot +2 */
#define IK_VA_PED_DH2_ORIG  (GAME_BASE + 0x010b2230ull) /* Variant CPedDrawHandler::UpdateDrawData */
#define IK_VA_OBJ_DH0_SLOT  (GAME_BASE + 0x0a2e7c28ull) /* CObject DrawHandler vtable 0x0a2e7c18 slot +2 */
#define IK_VA_OBJ_DH1_SLOT  (GAME_BASE + 0x0a2e8868ull) /* CObject DrawHandler vtable 0x0a2e8858 slot +2 */
#define IK_VA_OBJ_DH01_ORIG (GAME_BASE + 0x007e55b0ull)
#define IK_VA_OBJ_DH2_SLOT  (GAME_BASE + 0x0a2e7a88ull) /* CObject DrawHandler vtable 0x0a2e7a78 slot +2 */
#define IK_VA_OBJ_DH3_SLOT  (GAME_BASE + 0x0a2e84e8ull) /* CObject DrawHandler vtable 0x0a2e84d8 slot +2 */
#define IK_VA_OBJ_DH23_ORIG (GAME_BASE + 0x007e1fa0ull)

typedef uint8_t (*ik_find_bone_fn)(uintptr_t skel, uint32_t hash, int32_t *out_idx);
typedef uint64_t (*ik_ped_dh_fn)(void *self, void *entity, uint64_t frame_id, void *ctx, uint64_t a5, uint64_t a6);

#define IK_BONE_R_UPPERARM 0x0295d8f8u /* SKEL_R_UpperArm */
#define IK_BONE_R_FOREARM  0xb409b89du /* SKEL_R_Forearm  */
#define IK_BONE_R_HAND     0xb35aba83u /* SKEL_R_Hand     */
#define IK_BONE_R_PH       0x81d2d8beu /* PH_R_Hand       */
#define IK_BONE_L_UPPERARM 0x3363e579u /* SKEL_L_UpperArm */
#define IK_BONE_L_FOREARM  0x052ea8fau /* SKEL_L_Forearm  */
#define IK_BONE_L_HAND     0xa49bbd43u /* SKEL_L_Hand     */
#define IK_BONE_L_PH       0x3331f5d7u /* PH_L_Hand       */
#define IK_BONE_R_INDEX    0x74a5e8afu /* SKEL_R_Finger10: the knuckles, for the hand's own axes (ik_hand_axes) */
#define IK_BONE_R_MIDDLE   0x20103c31u /* SKEL_R_Finger20 */
#define IK_BONE_R_PINKY    0xd2b32788u /* SKEL_R_Finger40 */
#define IK_BONE_L_INDEX    0x089a8c20u /* SKEL_L_Finger10 */
#define IK_BONE_L_MIDDLE   0x9869aa6cu /* SKEL_L_Finger20 */
#define IK_BONE_L_PINKY    0x3ab77135u /* SKEL_L_Finger40 */
#define IK_MAX_SUB         192         /* Full topological arm subtree (rolls, twists, elbow, wrist, fingers, PH) */

struct ik_cache
{
    uintptr_t skel;
    uint32_t m_bones;
    int32_t ua[2], fa[2], h[2], ph[2]; /* 0 = left, 1 = right */
    int32_t kn[2][3];                  /* index, middle, little knuckles */
    int32_t sub[2][IK_MAX_SUB];        /* ALL descendants of UpperArm, sorted strictly by tree depth (parent first) */
    int n_sub[2];
};

static ik_cache g_ik_c = {};

static inline bool ik_heap(uintptr_t p)
{
    return p >= 0x100000000ull && p < 0x80000000000ull;
}

/* Entity -> crSkeleton* lookup (disassembly of CEntity::GetSkeleton 0x0005b2f0 + 0x00010610). */
static uintptr_t ik_entity_skeleton(uintptr_t ent)
{
    if (!ik_heap(ent))
        return 0;
    uintptr_t holder = 0;
    if ((*(const volatile uint8_t *)(ent + 0x30u) & 0xfeu) == 2u)
    {
        const uint32_t handle = *(const volatile uint32_t *)(ent + 0x9cu);
        const uint32_t bucket = (handle >> 17) & 0x1fu;
        const uintptr_t entry = IK_VA_ECS_TABLE + (uintptr_t)bucket * 0x238u;
        const uint32_t stride = *(const volatile uint32_t *)(entry + 0x14u);
        const uint8_t comp = *(const volatile uint8_t *)(entry + 0x61u);
        if (stride && comp != 0xffu)
        {
            const uintptr_t slots = (uintptr_t)*(const volatile uint64_t *)(entry + 0x20u);
            const uintptr_t pools = (uintptr_t)*(const volatile uint64_t *)(entry + 0x30u);
            if (ik_heap(slots) && ik_heap(pools))
            {
                const uint32_t sidx = (handle & 0x1ffffu) * stride + comp;
                const uint16_t slot = *(const volatile uint16_t *)(slots + (uintptr_t)sidx * 2u);
                if (slot != 0xffffu)
                {
                    const uintptr_t pbase = (uintptr_t)*(const volatile uint64_t *)(pools + (uintptr_t)comp * 16u);
                    const uint64_t psize = *(const volatile uint64_t *)(pools + (uintptr_t)comp * 16u + 8u);
                    if (ik_heap(pbase) && psize && psize <= 0x10000u)
                    {
                        const uintptr_t rec = pbase + (uintptr_t)slot * psize;
                        holder = (uintptr_t)*(const volatile uint64_t *)(rec + 0x18u);
                    }
                }
            }
        }
    }
    if (!ik_heap(holder) && (*(const volatile uint8_t *)(ent + 0xb0u) & 0x10u))
        holder = (uintptr_t)*(const volatile uint64_t *)(ent + 0x38u);
    if (ik_heap(holder))
    {
        const uintptr_t sub = (uintptr_t)*(const volatile uint64_t *)(holder + 0x160u);
        if (ik_heap(sub))
        {
            const uintptr_t sub_h = (uintptr_t)*(const volatile uint64_t *)(sub + 0x100u);
            if (ik_heap(sub_h))
            {
                const uintptr_t sk = (uintptr_t)*(const volatile uint64_t *)(sub_h + 0x190u);
                if (ik_heap(sk))
                    return sk;
            }
        }
        const uintptr_t sk = (uintptr_t)*(const volatile uint64_t *)(holder + 0x190u);
        if (ik_heap(sk))
            return sk;
    }
    const uintptr_t ext = (uintptr_t)*(const volatile uint64_t *)(ent + 0xf0u);
    if (ik_heap(ext))
    {
        const uintptr_t sk = (uintptr_t)*(const volatile uint64_t *)(ext + 0x10u);
        if (ik_heap(sk))
            return sk;
    }
    return 0;
}

static inline uintptr_t ik_ped_skeleton(uintptr_t ped)
{
    return ik_entity_skeleton(ped);
}

/* crSkeleton bone hash -> logical bone index via GTA VI's native leaf lookup (0x015ed4b0). */
static int32_t ik_find_bone(uintptr_t skel, uint32_t hash)
{
    if (!ik_heap(skel))
        return -1;
    int32_t idx = -1;
    const uint8_t ok = ((ik_find_bone_fn)(uintptr_t)IK_VA_FIND_BONE)(skel, hash, &idx);
    return (ok && idx >= 0) ? idx : -1;
}

/* Returns ancestor depth (1..24) of `bone` under `anc`, or 0 if not a descendant. */
static int ik_desc_depth(const int16_t *parent_idx, uint32_t m_bones, int32_t bone, int32_t anc)
{
    int32_t cur = bone;
    for (int depth = 1; depth <= 24 && cur >= 0 && (uint32_t)cur < m_bones; depth++)
    {
        cur = (int32_t)parent_idx[cur];
        if (cur == anc)
            return depth;
    }
    return 0;
}

static bool ik_bind(uintptr_t ped, uintptr_t skel, uint32_t m_bones, uint32_t n_slots, const int16_t *parent_idx)
{
    if (g_ik_c.skel == skel && g_ik_c.m_bones == m_bones)
        return true;
    memset(&g_ik_c, 0, sizeof(g_ik_c));
    g_ik_c.skel = skel;
    g_ik_c.m_bones = m_bones;
    g_ik_c.ua[0] = ik_find_bone(skel, IK_BONE_L_UPPERARM);
    g_ik_c.fa[0] = ik_find_bone(skel, IK_BONE_L_FOREARM);
    g_ik_c.h[0]  = ik_find_bone(skel, IK_BONE_L_HAND);
    g_ik_c.ph[0] = ik_find_bone(skel, IK_BONE_L_PH);
    g_ik_c.ua[1] = ik_find_bone(skel, IK_BONE_R_UPPERARM);
    g_ik_c.fa[1] = ik_find_bone(skel, IK_BONE_R_FOREARM);
    g_ik_c.h[1]  = ik_find_bone(skel, IK_BONE_R_HAND);
    g_ik_c.ph[1] = ik_find_bone(skel, IK_BONE_R_PH);

    static const uint32_t KN[2][3] = {{IK_BONE_L_INDEX, IK_BONE_L_MIDDLE, IK_BONE_L_PINKY},
                                      {IK_BONE_R_INDEX, IK_BONE_R_MIDDLE, IK_BONE_R_PINKY}};
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 3; i++)
            g_ik_c.kn[k][i] = ik_find_bone(skel, KN[k][i]);

    /* Collect ALL descendants of UpperArm (including upper-arm rolls, elbow helpers, forearm twists,
     * wrist helpers, hand, fingers, palm, and PH_*_Hand) sorted strictly by tree depth so FK is topological! */
    for (int k = 0; k < 2; k++)
    {
        if (g_ik_c.ua[k] < 0)
            continue;
        for (int target_d = 1; target_d <= 18 && g_ik_c.n_sub[k] < IK_MAX_SUB; target_d++)
        {
            for (uint32_t b = 0; b < m_bones && g_ik_c.n_sub[k] < IK_MAX_SUB; b++)
            {
                if ((int32_t)b == g_ik_c.ua[k])
                    continue;
                if (ik_desc_depth(parent_idx, m_bones, (int32_t)b, g_ik_c.ua[k]) == target_d)
                    g_ik_c.sub[k][g_ik_c.n_sub[k]++] = (int32_t)b;
            }
        }
    }
    const int32_t nsubs = *(const volatile int32_t *)(skel + 0x14u);
    const uint8_t *const buf = (const uint8_t *)(uintptr_t)*(const volatile uint64_t *)(skel + 0x00u);
    const uint32_t *const hbits = (const uint32_t *)(buf + 0x30u + 96u * (size_t)n_slots + 4u * (size_t)m_bones);
    auto hbit = [&](int32_t b) -> int {
        if (b < 0 || (uint32_t)b >= m_bones)
            return -1;
        return (int)((hbits[(uint32_t)b >> 5] >> ((uint32_t)b & 31u)) & 1u);
    };
    auto pof = [&](int32_t b) -> int {
        return (b >= 0 && (uint32_t)b < m_bones) ? (int)parent_idx[b] : -1;
    };
    flog(VR_LOG,
         "ik: bound ped=%#llx skel=%#llx nsubs=%d M=%u N=%u "
         "L(%d[%d],%d[%d],%d[%d],ph=%d[%d],sub=%d,hid=%d%d%d%d) "
         "R(%d[%d],%d[%d],%d[%d],ph=%d[%d],sub=%d,hid=%d%d%d%d)\n",
         (unsigned long long)ped, (unsigned long long)skel, (int)nsubs, m_bones, n_slots,
         g_ik_c.ua[0], pof(g_ik_c.ua[0]), g_ik_c.fa[0], pof(g_ik_c.fa[0]), g_ik_c.h[0], pof(g_ik_c.h[0]),
         g_ik_c.ph[0], pof(g_ik_c.ph[0]), g_ik_c.n_sub[0],
         hbit(g_ik_c.ua[0]), hbit(g_ik_c.fa[0]), hbit(g_ik_c.h[0]), hbit(g_ik_c.ph[0]),
         g_ik_c.ua[1], pof(g_ik_c.ua[1]), g_ik_c.fa[1], pof(g_ik_c.fa[1]), g_ik_c.h[1], pof(g_ik_c.h[1]),
         g_ik_c.ph[1], pof(g_ik_c.ph[1]), g_ik_c.n_sub[1],
         hbit(g_ik_c.ua[1]), hbit(g_ik_c.fa[1]), hbit(g_ik_c.h[1]), hbit(g_ik_c.ph[1]));
    return true;
}

static inline void ik_sync_local(ik_xform *local, const ik_xform *obj, const int16_t *b2s, const int16_t *par,
                                 uint32_t m_bones, uint32_t n_slots, int32_t bone)
{
    if (bone < 0 || (uint32_t)bone >= m_bones)
        return;
    const int16_t s = b2s[bone];
    if (s < 0 || (uint32_t)s >= n_slots)
        return;
    const int16_t pb = par[bone];
    const int16_t ps = (pb >= 0 && (uint32_t)pb < m_bones) ? b2s[pb] : (int16_t)-1;
    if (ps < 0 || (uint32_t)ps >= n_slots)
    {
        local[s] = obj[s];
        return;
    }
    float pqi[4];
    ik_qconj(obj[ps].quat, pqi);
    ik_qmul(pqi, obj[s].quat, local[s].quat);
    ik_qnorm(local[s].quat);
    const float dp[3] = {obj[s].pos[0] - obj[ps].pos[0], obj[s].pos[1] - obj[ps].pos[1], obj[s].pos[2] - obj[ps].pos[2]};
    ik_qrot(pqi, dp, local[s].pos);
    local[s].pos[3] = obj[s].pos[3];
}

static inline int16_t ik_slot(const int16_t *b2s, uint32_t m_bones, uint32_t n_slots, int32_t bone)
{
    if (bone < 0 || (uint32_t)bone >= m_bones)
        return -1;
    const int16_t s = b2s[bone];
    return s >= 0 && (uint32_t)s < n_slots ? s : (int16_t)-1;
}

/* The hand's own axes (ik_hand_axes) from the knuckles, in the hand's space. Through local[] up to the hand, as the
 * forward kinematics below: on the console (2026-12-30, v34) obj[] of the fingers gave no hand on the first frame
 * ("knuckles 0") although the game knows the bones - INFERENCE: it is not written yet when the arms are solved. The log
 * line says what was measured, once per arm: when it works, or after 300 tries. */
static uint64_t g_ik_axes_ok[2] = {}, g_ik_axes_miss[2] = {};
static bool ik_knuckle_axes(int side, const ik_xform *local, const int16_t *b2s, const int16_t *par, uint32_t m_bones,
                            uint32_t n_slots, float fing[3], float down[3])
{
    const int32_t bh = g_ik_c.h[side];
    float k[3][3] = {};
    int have = 0;
    for (int i = 0; i < 3; i++)
    {
        int32_t b = g_ik_c.kn[side][i];
        int16_t s = ik_slot(b2s, m_bones, n_slots, b);
        if (s < 0)
            continue;
        memcpy(k[i], local[s].pos, 12);
        for (int up = 0; up < 6; up++)
        {
            b = par[b];
            if (b == bh)
            {
                have |= 1 << i;
                break;
            }
            s = ik_slot(b2s, m_bones, n_slots, b);
            if (s < 0)
                break;
            float r[3];
            ik_qrot(local[s].quat, k[i], r);
            for (int c = 0; c < 3; c++)
                k[i][c] = r[c] + local[s].pos[c];
        }
    }
    static const float ID[4] = {0.0f, 0.0f, 0.0f, 1.0f}, ZERO[3] = {0.0f, 0.0f, 0.0f};
    bool ok = have == 7 && ik_hand_axes(ID, ZERO, k[0], k[1], k[2], fing, down);
    /* the console's hand has its knuckles on one point 6 cm along x when the arms are solved (2026-12-30: no spread to
     * tell the thumb's side by): the palm's side then, from where the hand holds things. INFERENCE that PH_*_Hand lies
     * toward the palm there, as in RAGE's older skeletons; the log line has its place and turn to check it by */
    const int32_t bp = g_ik_c.ph[side];
    const int16_t sp = ik_slot(b2s, m_bones, n_slots, bp);
    const bool ph_ok = sp >= 0 && par[bp] == bh;
    const bool palm = !ok && (have & 2) && ph_ok && ik_palm_axes(side, k[1], local[sp].pos, fing, down);
    ok = ok || palm;
    const uint64_t n = ok ? ++g_ik_axes_ok[side] : ++g_ik_axes_miss[side];
    static bool s_said[2][2] = {};
    if (!s_said[side][ok] && (ok || n == 300u))
    {
        s_said[side][ok] = true;
        flog(VR_LOG, "ik: hand %c axes %s after %llu misses: bones %d %d %d under %d (found %#x), index (%.3f,%.3f,%.3f) "
             "middle (%.3f,%.3f,%.3f) little (%.3f,%.3f,%.3f)%s | grip (%.3f,%.3f,%.3f) turn (%.3f,%.3f,%.3f,%.3f)\n", side ? 'R' : 'L', ok ? "ok" : "NOT found",
             (unsigned long long)g_ik_axes_miss[side], (int)g_ik_c.kn[side][0], (int)g_ik_c.kn[side][1],
             (int)g_ik_c.kn[side][2], (int)bh, (unsigned)have, (double)k[0][0], (double)k[0][1], (double)k[0][2],
             (double)k[1][0], (double)k[1][1], (double)k[1][2], (double)k[2][0], (double)k[2][1], (double)k[2][2],
             palm ? " - from the palm" : "", ph_ok ? (double)local[sp].pos[0] : 0.0,
             ph_ok ? (double)local[sp].pos[1] : 0.0, ph_ok ? (double)local[sp].pos[2] : 0.0,
             ph_ok ? (double)local[sp].quat[0] : 0.0, ph_ok ? (double)local[sp].quat[1] : 0.0,
             ph_ok ? (double)local[sp].quat[2] : 0.0, ph_ok ? (double)local[sp].quat[3] : 0.0);
    }
    return ok;
}

/* What the held weapon says about the hand (ik_obj_dh_wrap measures it, hand space): the barrel and the top, so the gun
 * itself - not just the fist round it - points along the Sense ray. Stale after IK_GRIP_NS: the hands are empty */
#define IK_GRIP_NS 300000000ull
struct ik_grip
{
    float barrel[3], top[3];
    bool have_top;
    uint64_t ts;
};
static ik_grip g_ik_grip[2] = {};
static uint32_t g_ik_grip_seq = 0;

/* one arm: its palm to `grip` (object space, where the controller is held), the hand's fingers along `fwd` and its thumb
 * side toward `up` */
static bool ik_solve_arm(int side, ik_xform *local, ik_xform *obj, const int16_t *b2s, const int16_t *par,
                         uint32_t m_bones, uint32_t n_slots, const float grip[3], const float fwd[3], const float up[3])
{
    const int32_t bua = g_ik_c.ua[side], bfa = g_ik_c.fa[side], bh = g_ik_c.h[side];
    const int16_t sua = ik_slot(b2s, m_bones, n_slots, bua), sfa = ik_slot(b2s, m_bones, n_slots, bfa),
                  sh = ik_slot(b2s, m_bones, n_slots, bh);
    if (sua < 0 || sfa < 0 || sh < 0)
    {
        g_vr_ik_slot_miss++;
        return false;
    }
    ik_arm_pose in;
    memcpy(in.s, obj[sua].pos, 12), memcpy(in.e, obj[sfa].pos, 12), memcpy(in.w, obj[sh].pos, 12);
    memcpy(in.q_ua, obj[sua].quat, 16), memcpy(in.q_fa, obj[sfa].quat, 16), memcpy(in.q_h, obj[sh].quat, 16);
    ik_qnorm(in.q_h);

    /* the hand's turn: its own axes (or the gun's in it) onto the controller's */
    const float down[3] = {-up[0], -up[1], -up[2]};
    float fing[3], fdown[3], qh[4];
    bool turned = false;
    if (ik_knuckle_axes(side, local, b2s, par, m_bones, n_slots, fing, fdown))
    {
        if (side == 1)
        {
            const uint32_t gn = __atomic_load_n(&g_ik_grip_seq, __ATOMIC_ACQUIRE);
            const ik_grip g = g_ik_grip[gn & 1u];
            if (gn && g.ts && TSC_NS(g.ts, tsc()) < IK_GRIP_NS)
            {
                memcpy(fing, g.barrel, 12);
                if (g.have_top)
                    for (int i = 0; i < 3; i++)
                        fdown[i] = -g.top[i];
            }
        }
        turned = ik_pair_quat(fing, fdown, fwd, down, qh);
    }
    if (!turned)
    { /* no knuckles in this skeleton: the forearm's direction swung onto the ray, the animation's roll */
        float fa[3] = {in.w[0] - in.e[0], in.w[1] - in.e[1], in.w[2] - in.e[2]}, sw[4];
        ik_norm3(fa);
        ik_qswing(fa, fwd, sw);
        ik_qmul(sw, in.q_h, qh);
        ik_qnorm(qh);
    }
    /* the controller sits in the palm, the wrist behind it: PH_*_Hand is where the game's hand holds things */
    float w_tgt[3] = {grip[0], grip[1], grip[2]};
    const int16_t sp = ik_slot(b2s, m_bones, n_slots, g_ik_c.ph[side]);
    if (sp >= 0)
    {
        const float dw[3] = {obj[sp].pos[0] - in.w[0], obj[sp].pos[1] - in.w[1], obj[sp].pos[2] - in.w[2]};
        float pl[3], po[3];
        ik_qrot_inv(in.q_h, dw, pl);
        if (ik_dot3(pl, pl) < 0.04f /* 20 cm */)
        {
            ik_qrot(qh, pl, po);
            for (int i = 0; i < 3; i++)
                w_tgt[i] -= po[i];
        }
    }
    ik_arm_pose out;
    if (!ik_arm_solve(in, side, w_tgt, qh, &out))
        return false;
    memcpy(obj[sua].pos, out.s, 12), memcpy(obj[sfa].pos, out.e, 12), memcpy(obj[sh].pos, out.w, 12);
    memcpy(obj[sua].quat, out.q_ua, 16), memcpy(obj[sfa].quat, out.q_fa, 16), memcpy(obj[sh].quat, out.q_h, 16);

    /* Sync local[] ONLY for the 3 solved joints so every other bone keeps its exact animated local[] offset! */
    ik_sync_local(local, obj, b2s, par, m_bones, n_slots, bua);
    ik_sync_local(local, obj, b2s, par, m_bones, n_slots, bfa);
    ik_sync_local(local, obj, b2s, par, m_bones, n_slots, bh);

    /* Exact topological Forward Kinematics over ALL descendants of UpperArm (rolls, twists, elbow, wrist,
     * palm, all 15 finger joints, sleeves, and PH_*_Hand) using GTA VI's untouched animated local[] transforms! */
    for (int i = 0; i < g_ik_c.n_sub[side]; i++)
    {
        const int32_t cb = g_ik_c.sub[side][i];
        if (cb == bfa || cb == bh || cb < 0 || (uint32_t)cb >= m_bones)
            continue;
        const int16_t cs = b2s[cb];
        const int16_t pb = par[cb];
        if (cs < 0 || (uint32_t)cs >= n_slots || pb < 0 || (uint32_t)pb >= m_bones)
            continue;
        const int16_t ps = b2s[pb];
        if (ps < 0 || (uint32_t)ps >= n_slots)
            continue;
        ik_qmul(obj[ps].quat, local[cs].quat, obj[cs].quat);
        ik_qnorm(obj[cs].quat);
        const float lp[3] = {local[cs].pos[0] * obj[ps].scale[0],
                             local[cs].pos[1] * obj[ps].scale[1],
                             local[cs].pos[2] * obj[ps].scale[2]};
        float rpos[3];
        ik_qrot(obj[ps].quat, lp, rpos);
        obj[cs].pos[0] = obj[ps].pos[0] + rpos[0];
        obj[cs].pos[1] = obj[ps].pos[1] + rpos[1];
        obj[cs].pos[2] = obj[ps].pos[2] + rpos[2];
    }

    static bool s_logged_len[2] = {false, false};
    if (!s_logged_len[side])
    {
        s_logged_len[side] = true;
        flog(VR_LOG, "ik: arm %c knuckles %d sub=%d shoulder (%.2f,%.2f,%.2f) animated wrist (%.2f,%.2f,%.2f) -> (%.2f,%.2f,%.2f) "
             "for a grip at (%.2f,%.2f,%.2f)\n",
             side ? 'R' : 'L', (int)turned, g_ik_c.n_sub[side], (double)in.s[0], (double)in.s[1], (double)in.s[2],
             (double)in.w[0], (double)in.w[1], (double)in.w[2], (double)out.w[0], (double)out.w[1], (double)out.w[2],
             (double)grip[0], (double)grip[1], (double)grip[2]);
    }
    return true;
}

/* Rigid world-space PH_R_Hand delta published by CPedDrawHandler for held-weapon CObject attachment. */
struct ik_wpn_delta
{
    float old_pos[3];
    float new_pos[3];
    float dq[4]; /* world-space rotation delta: new_q * conj(old_q) */
    float hand_q[4];          /* SKEL_R_Hand before the arms' solve, world */
    float fing[3], down[3];   /* the hand's own axes in it (ik_hand_axes) */
    bool have_axes;
    uint64_t ts;
};
static ik_wpn_delta g_ik_wpn_ring[4] = {};
static uint32_t g_ik_wpn_seq = 0;

struct ik_cam_snap
{
    float frame[16];
    vr_pose head; /* the head pose that frame was turned and moved by (the tracker's space) */
    uint64_t ts;
};

static ik_cam_snap g_ik_cam_ring[2] = {};
static uint32_t g_ik_cam_seq = 0;

static bool ik_read_ped_mtx(uintptr_t ped, uintptr_t skel, const float *cam_frame, float max_dist2, float mp[16],
                            bool *used_smtx)
{
    const uintptr_t smtx = skel ? (uintptr_t)*(const volatile uint64_t *)(skel + 0x08u) : 0;
    const uintptr_t cands[2] = {ik_heap(smtx) ? smtx : 0, ik_heap(ped) ? (ped + 0x40u) : 0};
    for (int c = 0; c < 2; c++)
    {
        if (!cands[c])
            continue;
        float tmp[16];
        for (int i = 0; i < 16; i++)
            tmp[i] = ((const volatile float *)cands[c])[i];
        const float dx = cam_frame[12] - tmp[12], dy = cam_frame[13] - tmp[13], dz = cam_frame[14] - tmp[14];
        if (isfinite(dx) && isfinite(dy) && isfinite(dz) && dx * dx + dy * dy + dz * dz <= max_dist2)
        {
            memcpy(mp, tmp, sizeof(tmp));
            if (used_smtx)
                *used_smtx = (c == 0);
            return true;
        }
    }
    return false;
}

/* Published by vr_cam_hook (before AER eye shift) so CPedDrawHandler::UpdateDrawData always has the latest head frame.
 * Strict 1.25 m guard prevents 3P->1P transition or reflection cameras from clobbering the FP head camera snapshot. */
static void ik_cam_publish(const float *cam_frame, const vr_pose &head)
{
    if (!cam_frame || !g_vr_ik_on || !g_vr_view_fp)
        return;
    const uintptr_t ped = (uintptr_t)*(const volatile uint64_t *)(uintptr_t)(GAME_BASE + VR_VA_PLAYER_PED);
    if (!ik_heap(ped))
        return;
    const uintptr_t skel = ik_ped_skeleton(ped);
    float mp_chk[16];
    if (!ik_read_ped_mtx(ped, skel, cam_frame, 1.56f /* 1.25 m */, mp_chk, nullptr))
        return;
    const uint32_t n = __atomic_load_n(&g_ik_cam_seq, __ATOMIC_RELAXED) + 1u;
    ik_cam_snap &dst = g_ik_cam_ring[n & 1u];
    memcpy(dst.frame, cam_frame, sizeof(dst.frame));
    dst.head = head;
    dst.ts = tsc();
    __atomic_store_n(&g_ik_cam_seq, n, __ATOMIC_RELEASE);
}

static bool ik_cam_read(ik_cam_snap *out)
{
    const uint32_t n = __atomic_load_n(&g_ik_cam_seq, __ATOMIC_ACQUIRE);
    if (!n)
        return false;
    const ik_cam_snap s = g_ik_cam_ring[n & 1u];
    if (!s.ts || TSC_NS(s.ts, tsc()) > 250000000ull)
        return false;
    *out = s;
    return true;
}

static inline void ik_obj_to_world(const float mp[16], const float p_obj[3], float p_w[3])
{
    for (int c = 0; c < 3; c++)
        p_w[c] = mp[12 + c] + p_obj[0] * mp[0 + c] + p_obj[1] * mp[4 + c] + p_obj[2] * mp[8 + c];
}

static void ik_apply_ped(uintptr_t ped)
{
    const bool seated = vr_seated();
    if (!g_vr_ik_on || !g_vr_view_fp || (seated && !g_vr_ik_seat) || g_vr_paused || g_vr_cf_flying || !vr_active())
    {
        g_vr_ik_active = false;
        return;
    }
    ik_cam_snap cam;
    if (!ik_cam_read(&cam))
    {
        g_vr_ik_active = false;
        return;
    }
    sense_aim_snap sa;
    if (!sense_aim_get_any(&sa))
    {
        g_vr_ik_active = false;
        return;
    }
    const uintptr_t skel = ik_ped_skeleton(ped);
    if (!skel)
    {
        g_vr_ik_skel_miss++;
        g_vr_ik_active = false;
        return;
    }
    const uint32_t m_bones = *(const volatile uint32_t *)(skel + 0x1d4u);
    const uint32_t n_slots = *(const volatile uint32_t *)(skel + 0x1d8u);
    uint8_t *const buf = (uint8_t *)(uintptr_t)*(const volatile uint64_t *)(skel + 0x00u);
    if (!ik_heap((uintptr_t)buf) || m_bones < 16u || m_bones > 2048u || n_slots < 16u || n_slots > 2048u)
    {
        g_vr_ik_skel_miss++;
        g_vr_ik_active = false;
        return;
    }
    ik_xform *const local = (ik_xform *)(buf + 0x30u);
    ik_xform *const obj = local + n_slots;
    const int16_t *const b2s = (const int16_t *)(obj + n_slots);
    const int16_t *const par = b2s + m_bones;
    ik_bind(ped, skel, m_bones, n_slots, par);

    float mp[16];
    bool used_smtx = false;
    const float *const cam_frame = cam.frame;
    if (!ik_read_ped_mtx(ped, skel, cam_frame, 1.56f /* 1.25 m */, mp, &used_smtx))
        return;
    const float cdx = cam_frame[12] - mp[12], cdy = cam_frame[13] - mp[13], cdz = cam_frame[14] - mp[14];

    /* Anti-double-apply guard within the same game frame (e.g. shadow + main pass before animation resets skel). */
    static uint32_t s_last_ms = 0;
    static float s_last_w[2][3] = {};
    static bool s_last_ok[2] = {};
    const uint32_t now_ms = *(const volatile uint32_t *)(uintptr_t)VR_CAM_TIME_MS;
    if (now_ms == s_last_ms)
    {
        for (int k = 0; k < 2; k++)
        {
            const int32_t bh = g_ik_c.h[k];
            if (s_last_ok[k] && bh >= 0 && (uint32_t)bh < m_bones)
            {
                const int16_t sh = b2s[bh];
                if (sh >= 0 && (uint32_t)sh < n_slots)
                {
                    const float dx = obj[sh].pos[0] - s_last_w[k][0];
                    const float dy = obj[sh].pos[1] - s_last_w[k][1];
                    const float dz = obj[sh].pos[2] - s_last_w[k][2];
                    if (dx * dx + dy * dy + dz * dz < 1e-8f)
                    {
                        g_vr_ik_active = true;
                        return;
                    }
                }
            }
        }
    }

    /* Compute shoulder-anchored eye origin H_obj in ped object space so hands are ALWAYS anatomically anchored
     * to the player's own shoulders (immune to 3P transition lag or ped root translation offset!). */
    float H_obj[3] = {
        cdx * mp[0] + cdy * mp[1] + cdz * mp[2],
        cdx * mp[4] + cdy * mp[5] + cdz * mp[6],
        cdx * mp[8] + cdy * mp[9] + cdz * mp[10],
    };
    if (g_ik_c.ua[0] >= 0 && g_ik_c.ua[1] >= 0 &&
        (uint32_t)g_ik_c.ua[0] < m_bones && (uint32_t)g_ik_c.ua[1] < m_bones)
    {
        const int16_t sl = b2s[g_ik_c.ua[0]], sr = b2s[g_ik_c.ua[1]];
        if (sl >= 0 && sr >= 0 && (uint32_t)sl < n_slots && (uint32_t)sr < n_slots)
        {
            const float Smid[3] = {
                0.5f * (obj[sl].pos[0] + obj[sr].pos[0]),
                0.5f * (obj[sl].pos[1] + obj[sr].pos[1]),
                0.5f * (obj[sl].pos[2] + obj[sr].pos[2]),
            };
            /* Anatomical eye anchor: ~4 cm forward, ~22 cm above shoulder midpoint. */
            const float h_anat[3] = {Smid[0], Smid[1] + 0.04f, Smid[2] + 0.22f};
            /* a lean moves the eyes off it and the hands with them; past 60 cm it is a camera that is not at the head */
            const float ev[3] = {H_obj[0] - h_anat[0], H_obj[1] - h_anat[1], H_obj[2] - h_anat[2]};
            const float el = sqrtf(ik_dot3(ev, ev));
            /* seated 15 cm: at speed the ped and the camera can be a frame apart, half a metre at 100 km/h */
            const float most = seated ? 0.15f : 0.60f;
            if (el > most)
                for (int i = 0; i < 3; i++)
                    H_obj[i] = h_anat[i] + ev[i] * (most / el);
        }
    }

    /* Record pre-IK world pose of PH_R_Hand (or SKEL_R_Hand) so held weapon CObject can follow rigidly! */
    const int32_t wpn_b = (g_ik_c.ph[1] >= 0 && (uint32_t)g_ik_c.ph[1] < m_bones) ? g_ik_c.ph[1] : g_ik_c.h[1];
    const int16_t wpn_s = (wpn_b >= 0 && (uint32_t)wpn_b < m_bones) ? b2s[wpn_b] : (int16_t)-1;
    const bool have_wpn_b = (wpn_s >= 0 && (uint32_t)wpn_s < n_slots);
    float ph_old_w[3] = {}, ph_old_q[4] = {0, 0, 0, 1}, ped_q[4] = {0, 0, 0, 1};
    if (have_wpn_b)
    {
        ik_mat_to_quat(mp, ped_q);
        ik_obj_to_world(mp, obj[wpn_s].pos, ph_old_w);
        ik_qmul(ped_q, obj[wpn_s].quat, ph_old_q);
        ik_qnorm(ph_old_q);
    }
    ik_wpn_delta wm = {};
    {
        const int16_t sh = ik_slot(b2s, m_bones, n_slots, g_ik_c.h[1]);
        if (sh >= 0)
        {
            float hq[4];
            memcpy(hq, obj[sh].quat, 16);
            ik_qnorm(hq);
            wm.have_axes = ik_knuckle_axes(1, local, b2s, par, m_bones, n_slots, wm.fing, wm.down);
            ik_qmul(ped_q, hq, wm.hand_q);
            ik_qnorm(wm.hand_q);
        }
    }

    bool any = false;
    float dbg_tgt[2][3] = {}, dbg_w[2][3] = {};
    for (int k = 0; k < 2; k++)
    {
        s_last_ok[k] = false;
        if (!sa.ok[k] || (seated && ((g_sense_wheel_hands >> k) & 1u)))
            continue; /* or it holds the wheel: the game's animation turns it with it */
        /* The controller seen from the head this camera was drawn for (x right, y up, -z ahead), then through the
         * camera's axes into the world and the ped's space. Not sa.c: that is from the last eye pair's head pose, and
         * a turning head dragged the hands along by the difference */
        float rel[3], hq[4], hc[4], f_h[3], u_h[3];
        ik_qconj(cam.head.quat, hc);
        const float dt[3] = {sa.pt[k][0] - cam.head.pos[0], sa.pt[k][1] - cam.head.pos[1], sa.pt[k][2] - cam.head.pos[2]};
        ik_qrot(hc, dt, rel);
        ik_qmul(hc, sa.qt[k], hq);
        static const float FWD[3] = {0.0f, -0.25881905f, -0.96592583f}, UP[3] = {0.0f, 0.96592583f, -0.25881905f};
        static_assert(SENSE_POINTER_DOWN == 15.0f, "FWD / UP are the controller's axes tipped by it");
        ik_qrot(hq, UP, u_h);
        if (k == 1)
            ik_qrot(hc, sa.aim_trk, f_h);
        else
            ik_qrot(hq, FWD, f_h);
        const float *const src[3] = {rel, f_h, u_h};
        float dst_o[3][3];
        for (int v = 0; v < 3; v++)
        {
            float wv[3];
            for (int c = 0; c < 3; c++)
                wv[c] = src[v][0] * cam_frame[c] - src[v][2] * cam_frame[4 + c] + src[v][1] * cam_frame[8 + c];
            for (int r = 0; r < 3; r++)
                dst_o[v][r] = ik_dot3(wv, &mp[r * 4]);
        }
        const float w_obj[3] = {H_obj[0] + dst_o[0][0], H_obj[1] + dst_o[0][1], H_obj[2] + dst_o[0][2]};
        dbg_tgt[k][0] = w_obj[0], dbg_tgt[k][1] = w_obj[1], dbg_tgt[k][2] = w_obj[2];
        if (ik_solve_arm(k, local, obj, b2s, par, m_bones, n_slots, w_obj, dst_o[1], dst_o[2]))
        {
            const int16_t sh = b2s[g_ik_c.h[k]];
            s_last_w[k][0] = obj[sh].pos[0], s_last_w[k][1] = obj[sh].pos[1], s_last_w[k][2] = obj[sh].pos[2];
            dbg_w[k][0] = obj[sh].pos[0], dbg_w[k][1] = obj[sh].pos[1], dbg_w[k][2] = obj[sh].pos[2];
            s_last_ok[k] = true;
            any = true;
        }
    }
    if (any)
    {
        if (have_wpn_b && s_last_ok[1])
        {
            float ph_new_w[3], ph_new_q[4], ph_old_qi[4], dq[4];
            ik_obj_to_world(mp, obj[wpn_s].pos, ph_new_w);
            ik_qmul(ped_q, obj[wpn_s].quat, ph_new_q);
            ik_qnorm(ph_new_q);
            ik_qconj(ph_old_q, ph_old_qi);
            ik_qmul(ph_new_q, ph_old_qi, dq);
            ik_qnorm(dq);
            const uint32_t wn = __atomic_load_n(&g_ik_wpn_seq, __ATOMIC_RELAXED) + 1u;
            ik_wpn_delta &wd = g_ik_wpn_ring[wn & 3u];
            wd = wm;
            memcpy(wd.old_pos, ph_old_w, 12);
            memcpy(wd.new_pos, ph_new_w, 12);
            memcpy(wd.dq, dq, 16);
            wd.ts = tsc();
            __atomic_store_n(&g_ik_wpn_seq, wn, __ATOMIC_RELEASE);
        }
        static bool s_logged_first = false;
        if (!s_logged_first)
        {
            s_logged_first = true;
            flog(VR_LOG,
                 "ik: first CPedDrawHandler frame applied (L=%d R=%d, 2h=%d, smtx=%d, "
                 "H_obj=(%.2f,%.2f,%.2f), R_tgt=(%.2f,%.2f,%.2f) -> R_w=(%.2f,%.2f,%.2f))\n",
                 (int)s_last_ok[0], (int)s_last_ok[1], (int)sa.two_handed, (int)used_smtx,
                 (double)H_obj[0], (double)H_obj[1], (double)H_obj[2],
                 (double)dbg_tgt[1][0], (double)dbg_tgt[1][1], (double)dbg_tgt[1][2],
                 (double)dbg_w[1][0], (double)dbg_w[1][1], (double)dbg_w[1][2]);
        }
        s_last_ms = now_ms;
        g_vr_ik_applied++;
    }
    g_vr_ik_active = any;
}

static uint64_t g_ik_dh_orig = 0, g_ik_dh2_orig = 0;
static volatile uint32_t g_ik_busy = 0;

static inline void ik_maybe_apply_entity(void *entity)
{
    if (!g_vr_ik_on || !entity)
        return;
    const uintptr_t ped = (uintptr_t)*(const volatile uint64_t *)(uintptr_t)(GAME_BASE + VR_VA_PLAYER_PED);
    if ((uintptr_t)entity != ped || !ik_heap(ped))
        return;
    __atomic_fetch_add(&g_vr_ik_ped_hits, 1u, __ATOMIC_RELAXED);
    /* one thread solves; another drawing the player at the same time waits for it (tens of microseconds) instead of
     * reading a half-moved arm. Bounded: a stuck holder costs a late arm, never the game */
    for (uint32_t spin = 0; __atomic_exchange_n(&g_ik_busy, 1u, __ATOMIC_ACQUIRE) != 0u; spin++)
    {
        if (spin > 20000u)
            return;
        __builtin_ia32_pause();
    }
    ik_apply_ped(ped);
    __atomic_store_n(&g_ik_busy, 0u, __ATOMIC_RELEASE);
}

static uint64_t ik_ped_dh_hook(void *self, void *entity, uint64_t frame_id, void *ctx, uint64_t a5, uint64_t a6)
{
    __atomic_fetch_add(&g_vr_ik_dh_calls, 1u, __ATOMIC_RELAXED);
    ik_maybe_apply_entity(entity);
    return ((ik_ped_dh_fn)(uintptr_t)g_ik_dh_orig)(self, entity, frame_id, ctx, a5, a6);
}

static uint64_t ik_ped_dh2_hook(void *self, void *entity, uint64_t frame_id, void *ctx, uint64_t a5, uint64_t a6)
{
    __atomic_fetch_add(&g_vr_ik_dh2_calls, 1u, __ATOMIC_RELAXED);
    ik_maybe_apply_entity(entity);
    return ((ik_ped_dh_fn)(uintptr_t)g_ik_dh2_orig)(self, entity, frame_id, ctx, a5, a6);
}

/* Held weapon CObject attachment: if a CObject (type == 4) sits within 25 cm of the player's pre-IK PH_R_Hand,
 * temporarily transform its world matrix by the exact PH_R_Hand rigid delta for draw-data extraction, then restore. */
/* Which drawn object comes nearest the hand the game animated, while the arms follow: the held weapon, if it passes here
 * at all (v33 3 hits in 4140 frames, v34 none, console 2026-12-30). Read and cleared by the VR log every 10 s. */
struct ik_near_obj
{
    float d2_old, d2_new; /* m^2 to the palm before / after the arms' solve */
    uint32_t type, calls, near2m, slot;
    uint64_t entity, age_ns;
};
static ik_near_obj g_ik_near = {1e9f, 1e9f, 0, 0, 0, 0, 0, 0};
static void ik_near_note(void *entity, uint32_t slot)
{ /* plain writes from the draw threads: a lost one costs a log line's accuracy, nothing else */
    const uint32_t wn = __atomic_load_n(&g_ik_wpn_seq, __ATOMIC_ACQUIRE);
    if (!wn || !ik_heap((uintptr_t)entity))
        return;
    const ik_wpn_delta wd = g_ik_wpn_ring[wn & 3u];
    g_ik_near.calls++;
    const volatile float *const m = (const volatile float *)((uintptr_t)entity + 0x40u);
    float o = 0.0f, n = 0.0f;
    for (int i = 0; i < 3; i++)
    {
        const float a = m[12 + i] - wd.old_pos[i], b = m[12 + i] - wd.new_pos[i];
        o += a * a, n += b * b;
    }
    if (!(o < 4.0f))
        return;
    g_ik_near.near2m++;
    if (o < g_ik_near.d2_old)
    {
        g_ik_near.d2_old = o, g_ik_near.d2_new = n;
        g_ik_near.slot = slot;
        g_ik_near.type = *(const volatile uint8_t *)((uintptr_t)entity + 0x30u);
        g_ik_near.entity = (uint64_t)(uintptr_t)entity;
        g_ik_near.age_ns = TSC_NS(wd.ts, tsc());
    }
}
static void ik_log(void)
{
    const ik_near_obj n = g_ik_near;
    g_ik_near = {1e9f, 1e9f, 0, 0, 0, 0, 0, 0};
    flog(VR_LOG, "ik: hand axes L %llu ok %llu missed, R %llu ok %llu missed | objects drawn %u, under 2 m of the palm %u",
         (unsigned long long)g_ik_axes_ok[0], (unsigned long long)g_ik_axes_miss[0], (unsigned long long)g_ik_axes_ok[1],
         (unsigned long long)g_ik_axes_miss[1], n.calls, n.near2m);
    if (n.near2m)
        flog(VR_LOG, ", nearest %#llx type %u handler %u at %.3f m (%.3f m from the moved palm), arms %.1f ms old",
             (unsigned long long)n.entity, n.type, n.slot, (double)sqrtf(n.d2_old), (double)sqrtf(n.d2_new), (double)n.age_ns / 1e6);
    flog(VR_LOG, "\n");
}

/* Every draw handler of an object (slot +2 of the vtables 0x0a2e7a78 .. 0x0a2e8a18, from the eboot's relocations): the
 * four hooked until v34 never saw the held gun - it floated off with the game's animation (console 2026-12-30). 4 and 7
 * end in the same code reading the object's own component (0x00161ef0) for a tint: the weapons' [INFERENCE, the VR
 * log's "handler" says which one drew it]. */
struct ik_obj_dh
{
    uint64_t slot, orig;
    bool weapon;
};
static const ik_obj_dh IK_OBJ_DH[] = {
    {IK_VA_OBJ_DH0_SLOT, IK_VA_OBJ_DH01_ORIG, false}, {IK_VA_OBJ_DH1_SLOT, IK_VA_OBJ_DH01_ORIG, false},
    {IK_VA_OBJ_DH2_SLOT, IK_VA_OBJ_DH23_ORIG, false}, {IK_VA_OBJ_DH3_SLOT, IK_VA_OBJ_DH23_ORIG, false},
    {GAME_BASE + 0x0a2e7de8ull, GAME_BASE + 0x030e51b0ull, true},
    {GAME_BASE + 0x0a2e7fa8ull, GAME_BASE + 0x0629e1b0ull, false},
    {GAME_BASE + 0x0a2e8168ull, GAME_BASE + 0x030e5390ull, false},
    {GAME_BASE + 0x0a2e8328ull, GAME_BASE + 0x01c6ef60ull, true},
    {GAME_BASE + 0x0a2e86a8ull, GAME_BASE + 0x01c6f0f0ull, false},
    {GAME_BASE + 0x0a2e8a28ull, GAME_BASE + 0x06281b20ull, false},
};
#define IK_OBJ_DHS (sizeof(IK_OBJ_DH) / sizeof(IK_OBJ_DH[0]))
static uint64_t g_ik_obj_orig[IK_OBJ_DHS] = {};

static uint64_t ik_obj_dh_wrap(ik_ped_dh_fn orig, void *self, void *entity, uint64_t frame_id, void *ctx, uint64_t a5,
                               uint64_t a6, uint32_t slot)
{
    float *patched_mtx[2] = {};
    float saved_mtx[2][16];
    if (g_vr_ik_on && g_vr_ik_active && entity)
        ik_near_note(entity, slot);
    if (g_vr_ik_on && g_vr_ik_active && entity && (*(const volatile uint8_t *)((uintptr_t)entity + 0x30u) == 4u))
    {
        { /* near the player: the arms first, if this frame's are not done yet (a weapon can be drawn before the ped) */
            const uintptr_t ped = (uintptr_t)*(const volatile uint64_t *)(uintptr_t)(GAME_BASE + VR_VA_PLAYER_PED);
            if (ik_heap(ped))
            {
                const volatile float *const a = (const volatile float *)((uintptr_t)entity + 0x70u);
                const volatile float *const b = (const volatile float *)(ped + 0x70u);
                const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
                if (x * x + y * y + z * z < 4.0f)
                    ik_maybe_apply_entity((void *)ped);
            }
        }
        const uint32_t wn = __atomic_load_n(&g_ik_wpn_seq, __ATOMIC_ACQUIRE);
        if (wn)
        {
            const ik_wpn_delta wd = g_ik_wpn_ring[wn & 3u];
            if (wd.ts && TSC_NS(wd.ts, tsc()) < 80000000ull)
            {
                const uintptr_t oskel = ik_entity_skeleton((uintptr_t)entity);
                const uintptr_t smtx = oskel ? (uintptr_t)*(const volatile uint64_t *)(oskel + 0x08u) : 0;
                const uintptr_t cands[2] = {ik_heap(smtx) ? smtx : 0, (uintptr_t)entity + 0x40u};
                for (int c = 0; c < 2; c++)
                {
                    if (!cands[c] || (c == 1 && cands[0] == cands[1]))
                        continue;
                    float m[16];
                    for (int i = 0; i < 16; i++)
                        m[i] = ((const volatile float *)cands[c])[i];
                    const float dx = m[12] - wd.old_pos[0], dy = m[13] - wd.old_pos[1], dz = m[14] - wd.old_pos[2];
                    const float d2 = dx * dx + dy * dy + dz * dz;
                    /* the gun lies in the palm; what is fitted to it (a silencer, a sight) is its own object further out,
                     * looked for only among the handlers that draw weapons */
                    if (isfinite(d2) && d2 < (IK_OBJ_DH[slot].weapon ? 0.36f /* 60 cm */ : 0.0625f /* 25 cm */))
                    {
                        memcpy(saved_mtx[c], m, sizeof(m));
                        if (wd.have_axes && d2 < 0.0625f)
                        { /* how the gun lies in the hand, for the next solve (within 37 degrees of the fingers) */
                            ik_grip g = {};
                            const float top[3] = {-wd.down[0], -wd.down[1], -wd.down[2]};
                            if (ik_object_axis(m, wd.hand_q, wd.fing, 0.80f, g.barrel))
                            {
                                g.have_top = ik_object_axis(m, wd.hand_q, top, 0.70f, g.top) &&
                                             fabsf(ik_dot3(g.top, g.barrel)) < 0.3f;
                                g.ts = tsc();
                                const uint32_t gn = __atomic_load_n(&g_ik_grip_seq, __ATOMIC_RELAXED) + 1u;
                                g_ik_grip[gn & 1u] = g;
                                __atomic_store_n(&g_ik_grip_seq, gn, __ATOMIC_RELEASE);
                            }
                        }
                        float nm[16];
                        memcpy(nm, m, sizeof(nm));
                        for (int r = 0; r < 3; r++)
                            ik_qrot(wd.dq, &m[r * 4], &nm[r * 4]);
                        const float rel[3] = {dx, dy, dz};
                        float rrel[3];
                        ik_qrot(wd.dq, rel, rrel);
                        nm[12] = wd.new_pos[0] + rrel[0];
                        nm[13] = wd.new_pos[1] + rrel[1];
                        nm[14] = wd.new_pos[2] + rrel[2];
                        patched_mtx[c] = (float *)cands[c];
                        memcpy(patched_mtx[c], nm, sizeof(nm));
                        const uint64_t wh = __atomic_fetch_add(&g_vr_ik_wpn_hits, 1u, __ATOMIC_RELAXED);
                        if (wh == 0u)
                            flog(VR_LOG, "ik: weapon attached obj=%#llx handler %u smtx=%d dist=%.3f\n",
                                 (unsigned long long)(uintptr_t)entity, slot, (int)(c == 0), (double)sqrtf(d2));
                    }
                }
            }
        }
    }
    const uint64_t r = orig(self, entity, frame_id, ctx, a5, a6);
    for (int c = 0; c < 2; c++)
        if (patched_mtx[c])
            memcpy(patched_mtx[c], saved_mtx[c], sizeof(saved_mtx[c]));
    return r;
}

template <uint32_t N>
static uint64_t ik_obj_dh_hook(void *self, void *entity, uint64_t frame_id, void *ctx, uint64_t a5, uint64_t a6)
{
    return ik_obj_dh_wrap((ik_ped_dh_fn)(uintptr_t)g_ik_obj_orig[N], self, entity, frame_id, ctx, a5, a6, N);
}
static const ik_ped_dh_fn IK_OBJ_HOOKS[] = {ik_obj_dh_hook<0>, ik_obj_dh_hook<1>, ik_obj_dh_hook<2>, ik_obj_dh_hook<3>,
                                            ik_obj_dh_hook<4>, ik_obj_dh_hook<5>, ik_obj_dh_hook<6>, ik_obj_dh_hook<7>,
                                            ik_obj_dh_hook<8>, ik_obj_dh_hook<9>};
static_assert(sizeof(IK_OBJ_HOOKS) / sizeof(IK_OBJ_HOOKS[0]) == IK_OBJ_DHS, "a hook each");

static bool ik_patch_vslot(uint64_t slot, uint64_t expected, uint64_t hook_fn, uint64_t *out_orig)
{
    const uint64_t cur = *(const volatile uint64_t *)(uintptr_t)slot;
    if (cur != expected)
        return false;
    const uint64_t page = slot & ~0x3fffull;
    if (mprotect((void *)(uintptr_t)page, 0x4000, 0x3 /* PROT_READ|PROT_WRITE */) != 0)
        return false;
    *out_orig = cur;
    __atomic_store_n((volatile uint64_t *)(uintptr_t)slot, hook_fn, __ATOMIC_RELEASE);
    (void)mprotect((void *)(uintptr_t)page, 0x4000, 0x1 /* PROT_READ: RELRO back */);
    return true;
}

/* Installs the CPedDrawHandler and CObject DrawHandler .data.rel.ro vtable hooks once per session. */
static void ik_hook_install(void)
{
    static bool s_tried = false;
    if (s_tried)
        return;
    s_tried = true;
    const bool p1 = ik_patch_vslot(IK_VA_PED_DH_SLOT, IK_VA_PED_DH_ORIG, (uint64_t)(uintptr_t)&ik_ped_dh_hook,
                                   &g_ik_dh_orig);
    const bool p2 = ik_patch_vslot(IK_VA_PED_DH2_SLOT, IK_VA_PED_DH2_ORIG, (uint64_t)(uintptr_t)&ik_ped_dh2_hook,
                                   &g_ik_dh2_orig);
    uint32_t objs = 0;
    for (uint32_t i = 0; i < IK_OBJ_DHS; i++)
        objs |= (uint32_t)ik_patch_vslot(IK_OBJ_DH[i].slot, IK_OBJ_DH[i].orig, (uint64_t)(uintptr_t)IK_OBJ_HOOKS[i],
                                         &g_ik_obj_orig[i]) << i;
    flog(VR_LOG, "ik: DrawHandlers hooked (ped=%d/%d obj=%#x of %#x)\n", (int)p1, (int)p2, (unsigned)objs,
         (unsigned)((1u << IK_OBJ_DHS) - 1u));
}
