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
 *   /data/truevr/ps5-fg-vr-ik-off          disable Skeleton IK (live, or menu: More head & ride -> Sense 3D arms)
 *   /data/truevr/ps5-fg-sense-spheres      keep the blue / orange marker spheres while the arms follow (to line them up)
 */
#include "arm_math.h" /* the solver, tested on the host: tests/arm_math_test.cpp */
#define VR_IK_OFF_FLAG TRUEVR_DIR "ps5-fg-vr-ik-off"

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
/* SKEL_?_Finger<finger><bone>, thumb to little finger: bone 0 of a finger lies inside the palm, 1 is the knuckle's; of the
 * thumb 0 is its first */
static const uint32_t IK_FINGERS[2][5][4] = {
    {{0xdcdeb1d9u, 0xcb058e27u, 0x369b6551u, 0x2778c70cu}, {0x089a8c20u, 0x19e22eabu, 0x05280537u, 0x3684e7f0u},
     {0x9869aa6cu, 0x8ea496e2u, 0x9643261bu, 0x8a010d97u}, {0x98072d43u, 0x866389fcu, 0x4a5811e6u, 0x68824e3au},
     {0x3ab77135u, 0x297a4ebbu, 0xd69a28fcu, 0xc4540470u}},
    {{0xd70d3104u, 0xf3d56a94u, 0xe1974618u, 0x106523b3u}, {0x74a5e8afu, 0x664f4c02u, 0x48509005u, 0x3f3e7de1u},
     {0x20103c31u, 0xf60d682cu, 0xc8638cd9u, 0xd9922f36u}, {0xb5a06cffu, 0xbfa6810bu, 0xd21b25f4u, 0xfc3c7a36u},
     {0xd2b32788u, 0xbd22fc68u, 0x8b5518cdu, 0x998a3537u}}};
#define IK_MAX_SUB         192         /* Full topological arm subtree (rolls, twists, elbow, wrist, fingers, PH) */

struct ik_cache
{
    uintptr_t skel;
    uint32_t m_bones;
    int32_t ua[2], fa[2], h[2], ph[2]; /* 0 = left, 1 = right */
    int32_t kn[2][3];                  /* index, middle, little: the bone the hash names, inside the palm (below) */
    int32_t fb[2][3][8];               /* that bone and what hangs from it, nearest first: the knuckle is one of these */
    int n_fb[2][3];
    int32_t sub[2][IK_MAX_SUB];        /* ALL descendants of UpperArm, sorted strictly by tree depth (parent first) */
    int n_sub[2];
    int32_t fg[2][5][4];               /* the fingers' bones by name, -1: none */
    int fg_ok[2];                      /* how many of a hand's fingers have at least two past the palm */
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
    for (int k = 0; k < 2; k++)
        for (int f = 0; f < 5; f++)
        {
            for (int j = 0; j < 4; j++)
                g_ik_c.fg[k][f][j] = ik_find_bone(skel, IK_FINGERS[k][f][j]);
            g_ik_c.fg_ok[k] += g_ik_c.fg[k][f][1] >= 0 && g_ik_c.fg[k][f][2] >= 0;
        }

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
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 3; i++)
        {
            int &n = g_ik_c.n_fb[k][i];
            if (g_ik_c.kn[k][i] < 0)
                continue;
            g_ik_c.fb[k][i][n++] = g_ik_c.kn[k][i];
            for (int j = 0; j < g_ik_c.n_sub[k] && n < 8; j++) /* sub[]: parents first */
                if (ik_desc_depth(parent_idx, m_bones, g_ik_c.sub[k][j], g_ik_c.kn[k][i]))
                    g_ik_c.fb[k][i][n++] = g_ik_c.sub[k][j];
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
    flog(VR_LOG, "ik: fingers that close with the controllers: L %d R %d of 5 (last bones named L %d %d %d %d %d R %d %d %d %d %d)\n",
         g_ik_c.fg_ok[0], g_ik_c.fg_ok[1], g_ik_c.fg[0][0][3], g_ik_c.fg[0][1][3], g_ik_c.fg[0][2][3], g_ik_c.fg[0][3][3],
         g_ik_c.fg[0][4][3], g_ik_c.fg[1][0][3], g_ik_c.fg[1][1][3], g_ik_c.fg[1][2][3], g_ik_c.fg[1][3][3], g_ik_c.fg[1][4][3]);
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

static float g_ik_seen[2][4][3] = {}; /* for the log: per side, the index finger's first bones in the hand's space */
static uint64_t g_ik_posed[2] = {}, g_ik_unposed[2] = {}, g_ik_again[2] = {};
static float g_ik_sh_jump = 0.0f; /* for the log: the furthest a shoulder would have jumped in a frame, m */
static float g_ik_bend[2] = {}, g_ik_roll[2] = {}; /* for the log: the most a wrist was asked for, degrees */

/* An arm as the game posed it, kept before it is moved. When the game draws again without posing it anew, obj[] still
 * holds what was put there: the arm goes from the game's pose every time, never from its own last one */
struct ik_kept
{
    const ik_xform *obj; /* the skeleton it is of; null: none */
    int n;
    int16_t slot[IK_MAX_SUB + 1];
    ik_xform was_obj[IK_MAX_SUB + 1], was_local[IK_MAX_SUB + 1];
    float put[2][3]; /* the wrist and the middle knuckle as they were left */
};
static ik_kept g_ik_kept[2] = {};
static void ik_keep(int side, const ik_xform *local, const ik_xform *obj, const int16_t *b2s, uint32_t m_bones, uint32_t n_slots)
{
    ik_kept &k = g_ik_kept[side];
    k.n = 0;
    k.obj = obj;
    for (int i = -1; i < g_ik_c.n_sub[side] && k.n <= IK_MAX_SUB; i++)
    {
        const int16_t s = ik_slot(b2s, m_bones, n_slots, i < 0 ? g_ik_c.ua[side] : (int32_t)g_ik_c.sub[side][i]);
        if (s < 0)
            continue;
        k.slot[k.n] = s, k.was_obj[k.n] = obj[s], k.was_local[k.n++] = local[s];
    }
}
static void ik_kept_put(int side, const ik_xform *obj, const int16_t *b2s, uint32_t m_bones, uint32_t n_slots)
{
    const int16_t sh = ik_slot(b2s, m_bones, n_slots, g_ik_c.h[side]), sk = ik_slot(b2s, m_bones, n_slots, g_ik_c.kn[side][1]);
    if (sh < 0 || sk < 0)
        g_ik_kept[side].obj = nullptr;
    else
        memcpy(g_ik_kept[side].put[0], obj[sh].pos, 12), memcpy(g_ik_kept[side].put[1], obj[sk].pos, 12);
}
static void ik_restore(int side, ik_xform *local, ik_xform *obj, const int16_t *b2s, uint32_t m_bones, uint32_t n_slots)
{
    ik_kept &k = g_ik_kept[side];
    const int16_t sh = ik_slot(b2s, m_bones, n_slots, g_ik_c.h[side]), sk = ik_slot(b2s, m_bones, n_slots, g_ik_c.kn[side][1]);
    if (k.obj != obj || sh < 0 || sk < 0 || memcmp(obj[sh].pos, k.put[0], 12) || memcmp(obj[sk].pos, k.put[1], 12))
        return;
    for (int i = 0; i < k.n; i++)
        if ((uint32_t)k.slot[i] < n_slots)
            obj[k.slot[i]] = k.was_obj[i], local[k.slot[i]] = k.was_local[i];
    g_ik_again[side]++;
}

/* The hand's own axes, from the knuckles as the game posed them: obj[], which it draws from. (local[] has the fingers
 * straight and on one line when the arms are moved: a hand built from it was open and flat, console 2026-12-30.) False:
 * no hand there, and the arm is left as the game has it */
static bool ik_obj_posed(int side, const ik_xform *obj, const int16_t *b2s, uint32_t m_bones, uint32_t n_slots,
                         float fing[3], float down[3])
{
    const int16_t sh = ik_slot(b2s, m_bones, n_slots, g_ik_c.h[side]);
    if (sh < 0)
        return false;
    float hq[4];
    memcpy(hq, obj[sh].quat, 16);
    ik_qnorm(hq);
    /* the bones the hashes name begin 2.3 cm from the wrist, inside the palm (index, console 2026-12-30): the knuckle is
     * the first one along the finger that is a knuckle's distance out */
    int16_t s[3] = {-1, -1, -1};
    for (int i = 0; i < 3; i++)
        for (int n = 0; n < g_ik_c.n_fb[side][i]; n++)
        {
            const int16_t b = ik_slot(b2s, m_bones, n_slots, g_ik_c.fb[side][i][n]);
            if (b < 0)
                continue;
            const float d[3] = {obj[b].pos[0] - obj[sh].pos[0], obj[b].pos[1] - obj[sh].pos[1],
                                obj[b].pos[2] - obj[sh].pos[2]};
            const float l2 = ik_dot3(d, d);
            if (i == 0 && n < 4)
                ik_qrot_inv(hq, d, g_ik_seen[side][n]);
            if (s[i] < 0 && l2 > 0.055f * 0.055f && l2 < 0.14f * 0.14f)
                s[i] = b;
        }
    if (s[0] < 0 || s[1] < 0 || s[2] < 0)
        return false;
    return ik_hand_axes(hq, obj[sh].pos, obj[s[0]].pos, obj[s[1]].pos, obj[s[2]].pos, fing, down);
}

/* THE HELD WEAPON: the object drawn in the palm. The game names it by an entity handle, no pointer in the ped leads to it
 * (looked for through 0x3000 bytes of it and what they point to: nothing, console 2026-12-30 21:04), but its draw handler
 * passes ik_obj_dh_wrap every frame 3 to 6 cm from the hand the game animates. The one that lies there still, in the hand's
 * own axes, for IK_PALM_FRAMES frames is held; from then on its own place says until when, drawn or not. */
struct ik_palm
{
    uint64_t entity;
    float rel[3], d2;
    uint32_t ms;
};
#define IK_PALM_R2 (0.09f * 0.09f)      /* a gun in a hip holster lies further from the hanging hand */
#define IK_PALM_KEEP2 (0.12f * 0.12f)
#define IK_PALM_FRAMES 5u
/* A GUN ONCE HELD IS KNOWN: where it lay in the hand. Another animation has it up to 11 cm from the palm (standing with it
 * lowered), over the 9 above: ten seconds on end it counted as an empty hand - the fingers opened round nothing, no laser, the
 * trigger a fist's (console 2026-12-31). That one gun is held as far as this, its barrel along the fingers, near where it lay */
#define IK_PALM_KNOWN2 (0.16f * 0.16f)
#define IK_PALM_SHIFT2 (0.11f * 0.11f)
static volatile uint64_t g_ik_known = 0;
static float g_ik_known_rel[3] = {};
static ik_palm g_ik_palm_now = {}, g_ik_palm_was = {}; /* this frame's nearest so far, the last whole frame's */
static uint32_t g_ik_palm_seq = 0, g_ik_palm_busy = 0;
static volatile uint64_t g_ik_held = 0; /* the object in the right hand now, 0 none */
static uint64_t g_ik_held_draws = 0;
static uint32_t g_ik_held_new = 0;      /* times an object was taken into the hand */
static float g_ik_held_ax[3] = {};      /* for the log: its axes along the fingers (1 = the barrel is that one) */
struct ik_map
{
    uint64_t start, end;
    uint32_t prot;
};
static ik_map g_ik_maps[16] = {};
static uint32_t g_ik_nmaps = 0, g_ik_asked = 0;
static bool ik_mapped(uint64_t p, uint64_t n)
{
    if (!&sceKernelQueryMemoryProtection || !ik_heap((uintptr_t)p) || (p & 7u))
        return false;
    const uint32_t have = g_ik_nmaps < 16u ? g_ik_nmaps : 16u;
    for (uint32_t i = 0; i < have; i++)
        if (g_ik_maps[i].start <= p && p < g_ik_maps[i].end)
            return (g_ik_maps[i].prot & 1u) != 0 && p + n <= g_ik_maps[i].end;
    if (g_ik_asked >= 96u)
        return false; /* the rest at the next look */
    g_ik_asked++;
    void *a = nullptr, *b = nullptr;
    uint32_t prot = 0;
    if (sceKernelQueryMemoryProtection((void *)(uintptr_t)p, &a, &b, &prot) != 0)
        return false;
    const ik_map m = {(uint64_t)(uintptr_t)a, (uint64_t)(uintptr_t)b, prot};
    if (!(m.start <= p && p < m.end))
        return false;
    g_ik_maps[g_ik_nmaps++ & 15u] = m;
    return (prot & 1u) != 0 && p + n <= m.end;
}

/* What the held weapon says about the hand (ik_obj_dh_wrap measures it, hand space): the barrel and the top, so the gun
 * itself - not just the fist round it - points along the Sense ray. Stale after IK_GRIP_NS: the hands are empty */
#define IK_GRIP_NS 300000000ull
struct ik_grip
{
    float barrel[3], top[3];
    float bore[3]; /* the muzzle from the palm, hand space */
    bool have_top, have_bore;
    uint64_t ts;
};
static ik_grip g_ik_grip[2] = {};
static uint32_t g_ik_grip_seq = 0;
static bool ik_grip_get(ik_grip *g)
{
    const uint32_t gn = __atomic_load_n(&g_ik_grip_seq, __ATOMIC_ACQUIRE);
    *g = g_ik_grip[gn & 1u];
    return gn && g->ts && TSC_NS(g->ts, tsc()) < IK_GRIP_NS;
}
/* sense.inc: the ray's start on the gun, metres from the palm to the right, up (the controller's) and ahead (the ray) */
static bool sense_bore(float rua[3])
{
    ik_grip g;
    if (!ik_grip_get(&g))
        return false;
    rua[0] = 0.0f, rua[1] = 0.065f, rua[2] = 0.14f; /* a pistol's, until the gun drawn has said its own */
    if (!g.have_bore)
        return true;
    if (!g.have_top)
    { /* how high is known, which way is not: up */
        rua[2] = ik_dot3(g.bore, g.barrel);
        const float r2 = ik_dot3(g.bore, g.bore) - rua[2] * rua[2];
        rua[1] = r2 > 0.0f ? sqrtf(r2) : 0.0f;
        return true;
    }
    float right[3];
    ik_cross3(g.barrel, g.top, right);
    ik_norm3(right);
    rua[0] = ik_dot3(g.bore, right), rua[1] = ik_dot3(g.bore, g.top), rua[2] = ik_dot3(g.bore, g.barrel);
    return true;
}
/* the gun's muzzle: the bone of its skeleton furthest along the barrel. m: the object's matrix as the game has it */
static bool ik_find_bore(uintptr_t skel, const float m[16], const float palm[3], const float hand_q[4], const float barrel[3],
                         float bore[3])
{
    if (!skel)
        return false;
    const uint32_t bones = *(const volatile uint32_t *)(skel + 0x1d4u), slots = *(const volatile uint32_t *)(skel + 0x1d8u);
    const uintptr_t buf = (uintptr_t)*(const volatile uint64_t *)(skel + 0x00u);
    if (!ik_heap(buf) || bones < 1u || bones > 128u || slots < 1u || slots > 128u )
        return false;
    /* asked of the system here and now (5 times a second): ik_mapped's memory of answers is the tick thread's */
    void *lo = nullptr, *hi = nullptr;
    uint32_t prot = 0;
    if (sceKernelQueryMemoryProtection((void *)buf, &lo, &hi, &prot) != 0 || !(prot & 1u) ||
        (uint64_t)(uintptr_t)hi < buf + 0x30u + 2ull * slots * sizeof(ik_xform))
        return false;
    const ik_xform *const obj = (const ik_xform *)(buf + 0x30u) + slots;
    float best = 0.05f;
    bool got = false;
    for (uint32_t i = 0; i < slots; i++)
    {
        const float *const p = obj[i].pos;
        float w[3], r[3];
        for (int c = 0; c < 3; c++)
            w[c] = m[12 + c] + p[0] * m[0 + c] + p[1] * m[4 + c] + p[2] * m[8 + c] - palm[c];
        ik_qrot_inv(hand_q, w, r);
        const float along = ik_dot3(r, barrel), l2 = ik_dot3(r, r);
        if (isfinite(l2) && along > best && along < 1.2f && l2 - along * along < 0.15f * 0.15f)
            best = along, got = true, memcpy(bore, r, 12);
    }
    return got;
}

/* one arm: its palm to `grip` (object space, where the controller is held), the hand's fingers along `fwd` and its thumb
 * side toward `up` */
static bool ik_solve_arm(int side, ik_xform *local, ik_xform *obj, const int16_t *b2s, const int16_t *par,
                         uint32_t m_bones, uint32_t n_slots, const float grip[3], const float fwd[3], const float up[3],
                         const float shift[3], const float *mp)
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
    if (!ik_obj_posed(side, obj, b2s, m_bones, n_slots, fing, fdown))
    {
        g_ik_unposed[side]++;
        return false;
    }
    g_ik_posed[side]++;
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
        if (!ik_pair_quat(fing, fdown, fwd, down, qh))
            return false;
    }
    /* the controller sits in the palm, the wrist behind it: PH_*_Hand is where the game's hand holds things */
    float pl[3] = {};
    const int16_t sp = ik_slot(b2s, m_bones, n_slots, g_ik_c.ph[side]);
    if (sp >= 0)
    {
        const float dw[3] = {obj[sp].pos[0] - in.w[0], obj[sp].pos[1] - in.w[1], obj[sp].pos[2] - in.w[2]};
        ik_qrot_inv(in.q_h, dw, pl);
        if (!(ik_dot3(pl, pl) < 0.04f /* 20 cm */))
            pl[0] = pl[1] = pl[2] = 0.0f;
    }
    ik_arm_pose out;
    float po[3];
    ik_qrot(qh, pl, po);
    const float w_tgt[3] = {grip[0] - po[0], grip[1] - po[1], grip[2] - po[2]};
    static float s_side[2][3] = {};
    static uint64_t s_side_t[2] = {};
    const uint64_t now = tsc();
    const float dt = s_side_t[side] ? (float)((double)TSC_NS(s_side_t[side], now) / 1e9) : 1.0f;
    s_side_t[side] = now;
    if (dt > 0.5f)
        s_side[side][0] = s_side[side][1] = s_side[side][2] = 0.0f; /* the arms were away: straight to the best place */
    /* kept in the world's axes: a ped that turns on the spot under a still hand does not take the elbow round */
    float hold[3];
    for (int r = 0; r < 3; r++)
        hold[r] = ik_dot3(s_side[side], &mp[r * 4]);
    const bool solved = ik_arm_solve(in, side, w_tgt, qh, &out, hold, dt, shift);
    for (int c = 0; c < 3; c++)
        s_side[side][c] = hold[0] * mp[c] + hold[1] * mp[4 + c] + hold[2] * mp[8 + c];
    if (!solved)
        return false;
    g_ik_bend[side] = fmaxf(g_ik_bend[side], out.bend * 57.2958f);
    g_ik_roll[side] = fmaxf(g_ik_roll[side], fabsf(out.roll) * 57.2958f);
    ik_keep(side, local, obj, b2s, m_bones, n_slots);
    const ik_xform was[3] = {obj[sua], obj[sfa], obj[sh]};
    memcpy(obj[sua].pos, out.s, 12), memcpy(obj[sfa].pos, out.e, 12), memcpy(obj[sh].pos, out.w, 12);
    memcpy(obj[sua].quat, out.q_ua, 16), memcpy(obj[sfa].quat, out.q_fa, 16), memcpy(obj[sh].quat, out.q_h, 16);

    /* Sync local[] ONLY for the 3 solved joints so every other bone keeps its exact animated local[] offset! */
    ik_sync_local(local, obj, b2s, par, m_bones, n_slots, bua);
    ik_sync_local(local, obj, b2s, par, m_bones, n_slots, bfa);
    ik_sync_local(local, obj, b2s, par, m_bones, n_slots, bh);

    /* every bone below, as the game posed it, moved with the joint it hangs from: fingers, sleeve, twist bones, grip */
    float fdir[3] = {out.w[0] - out.e[0], out.w[1] - out.e[1], out.w[2] - out.e[2]};
    const float flen = ik_norm3(fdir);
    /* a bone along the forearm takes its share of the hand's roll, none at the elbow and all at the wrist: a forearm's
     * skin turns so, and with the roll left at the wrist it tore there (console 2026-12-30) */
    auto share_roll = [&](ik_xform &x) {
        const float r[3] = {x.pos[0] - out.e[0], x.pos[1] - out.e[1], x.pos[2] - out.e[2]};
        const float f = fmaxf(0.0f, fminf(1.0f, ik_dot3(r, fdir) / flen)), h = 0.5f * out.roll * f, sn = sinf(h);
        const float q[4] = {fdir[0] * sn, fdir[1] * sn, fdir[2] * sn, cosf(h)};
        float nq[4], nr[3];
        ik_qmul(q, x.quat, nq);
        ik_qnorm(nq);
        memcpy(x.quat, nq, 16);
        ik_qrot(q, r, nr);
        for (int c = 0; c < 3; c++)
            x.pos[c] = out.e[c] + nr[c];
    };
    for (int i = 0; i < g_ik_c.n_sub[side]; i++)
    {
        const int32_t cb = g_ik_c.sub[side][i];
        if (cb == bfa || cb == bh || cb < 0 || (uint32_t)cb >= m_bones)
            continue;
        const int16_t cs = b2s[cb];
        const int16_t pb = par[cb];
        if (cs < 0 || (uint32_t)cs >= n_slots || pb < 0 || (uint32_t)pb >= m_bones)
            continue;
        int a = 0;
        for (int32_t up = pb, d = 0; d < 24 && up >= 0 && (uint32_t)up < m_bones && up != bua; d++, up = par[up])
            if (up == bh || up == bfa)
            {
                a = up == bh ? 2 : 1;
                break;
            }
        const ik_xform &to = obj[a == 2 ? sh : a == 1 ? sfa : sua];
        float qi[4], rq[4], rp[3], np[3];
        ik_qconj(was[a].quat, qi);
        ik_qmul(qi, obj[cs].quat, rq);
        const float d[3] = {obj[cs].pos[0] - was[a].pos[0], obj[cs].pos[1] - was[a].pos[1],
                            obj[cs].pos[2] - was[a].pos[2]};
        ik_qrot(qi, d, rp);
        ik_qmul(to.quat, rq, obj[cs].quat);
        ik_qnorm(obj[cs].quat);
        ik_qrot(to.quat, rp, np);
        for (int c = 0; c < 3; c++)
            obj[cs].pos[c] = to.pos[c] + np[c];
        if (a == 1)
            share_roll(obj[cs]);
        ik_sync_local(local, obj, b2s, par, m_bones, n_slots, cb);
    }
    ik_kept_put(side, obj, b2s, m_bones, n_slots);
    static bool s_logged_len[2] = {false, false};
    if (!s_logged_len[side])
    {
        s_logged_len[side] = true;
        flog(VR_LOG, "ik: arm %c sub=%d shoulder (%.2f,%.2f,%.2f) animated wrist (%.2f,%.2f,%.2f) -> (%.2f,%.2f,%.2f) "
             "for a grip at (%.2f,%.2f,%.2f)\n",
             side ? 'R' : 'L', g_ik_c.n_sub[side], (double)in.s[0], (double)in.s[1], (double)in.s[2],
             (double)in.w[0], (double)in.w[1], (double)in.w[2], (double)out.w[0], (double)out.w[1], (double)out.w[2],
             (double)grip[0], (double)grip[1], (double)grip[2]);
    }
    return true;
}

/* THE FINGERS, closed as the player's are on the controller (sense.inc g_sense_curl): every bone turned to where it points
 * in a hand that far shut, what hangs from it carried along. In the game's pose they stood open whatever the player did
 * (console 2026-12-30). After ik_solve_arm, whose ik_keep has the game's pose of them; not a hand that holds something */
static void ik_fingers(int side, const float curl[3], ik_xform *local, ik_xform *obj, const int16_t *b2s, const int16_t *par,
                       uint32_t m_bones, uint32_t n_slots)
{
    float along[3], down[3], palm[3];
    if (g_ik_c.fg_ok[side] < 3 || !ik_obj_posed(side, obj, b2s, m_bones, n_slots, along, down))
        return;
    { /* from the hand's space into the skeleton's, where the bones are turned */
        const int16_t sh = ik_slot(b2s, m_bones, n_slots, g_ik_c.h[side]);
        float hq[4], v[3];
        memcpy(hq, obj[sh].quat, 16);
        ik_qnorm(hq);
        ik_qrot(hq, along, v), memcpy(along, v, 12);
        ik_qrot(hq, down, v), memcpy(down, v, 12);
    }
    /* out of the palm: the right hand's fingers ahead and its thumb up, that is to the left; the left one's mirrored */
    const float up[3] = {-down[0], -down[1], -down[2]};
    ik_cross3(up, along, palm);
    if (side == 0)
        for (int i = 0; i < 3; i++)
            palm[i] = -palm[i];
    ik_norm3(palm);
    for (int f = 0; f < 5; f++)
    {
        const int32_t *const b = g_ik_c.fg[side][f] + (f ? 1 : 0);
        const int most = f ? 3 : 4;
        float axis[3] = {}; /* the last bone's own way along itself, for the tip, which has no bone after it */
        bool have_axis = false;
        for (int j = 0; j < most && j < 3; j++)
        {
            const int16_t s = ik_slot(b2s, m_bones, n_slots, b[j]);
            if (s < 0)
                break;
            const int16_t nx = j + 1 < most ? ik_slot(b2s, m_bones, n_slots, b[j + 1]) : (int16_t)-1;
            float q[4], now[3], want[3], sw[4];
            memcpy(q, obj[s].quat, 16);
            ik_qnorm(q);
            if (nx >= 0)
            {
                for (int i = 0; i < 3; i++)
                    now[i] = obj[nx].pos[i] - obj[s].pos[i];
                const float l = ik_norm3(now);
                if (!(l > 0.008f && l < 0.08f))
                    break; /* not a finger's bone */
                ik_qrot_inv(q, now, axis);
                have_axis = true;
            }
            else if (have_axis)
                ik_qrot(q, axis, now);
            else
                break;
            ik_finger_way(f, j, curl[f == 0 ? 0 : f == 1 ? 1 : 2], along, down, palm, want);
            ik_qswing(now, want, sw);
            const float at[3] = {obj[s].pos[0], obj[s].pos[1], obj[s].pos[2]};
            for (int n = 0; n < g_ik_c.n_sub[side]; n++)
            {
                const int32_t cb = g_ik_c.sub[side][n];
                if (cb != b[j] && ik_desc_depth(par, m_bones, cb, b[j]) <= 0)
                    continue;
                const int16_t cs = ik_slot(b2s, m_bones, n_slots, cb);
                if (cs < 0)
                    continue;
                const float d[3] = {obj[cs].pos[0] - at[0], obj[cs].pos[1] - at[1], obj[cs].pos[2] - at[2]};
                float r[3], nq[4];
                ik_qrot(sw, d, r);
                ik_qmul(sw, obj[cs].quat, nq);
                ik_qnorm(nq);
                memcpy(obj[cs].quat, nq, 16);
                for (int i = 0; i < 3; i++)
                    obj[cs].pos[i] = at[i] + r[i];
            }
        }
    }
    const int32_t bh = g_ik_c.h[side];
    for (int n = 0; n < g_ik_c.n_sub[side]; n++)
        if (ik_desc_depth(par, m_bones, g_ik_c.sub[side][n], bh) > 0)
            ik_sync_local(local, obj, b2s, par, m_bones, n_slots, g_ik_c.sub[side][n]);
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

/* A THING, NO WEAPON: every gun lies with one of its axes along the fingers (0.96 .. 0.98, the pistol, console 2026-12-30);
 * the phone lies across them (0.53 0.35 0.77). under IK_PROP_AXIS in every draw for IK_PROP_NS and it is one */
#define IK_PROP_AXIS 0.80f
#define IK_PROP_NS 250000000ull
static volatile uint64_t g_ik_prop_ent = 0;
static void ik_prop_note(uint64_t entity, float most)
{
    static uint64_t s_ent = 0;
    static uint64_t s_since = 0;
    static uint32_t s_said = 0;
    const uint64_t now = tsc();
    if (entity != s_ent || most >= IK_PROP_AXIS)
        s_ent = entity, s_since = now;
    const bool prop = TSC_NS(s_since, now) > IK_PROP_NS;
    if (prop && !g_sense_prop && s_said++ < 20u)
        flog(VR_LOG, "ik: %#llx is a thing, no weapon (its axes at most %.2f along the fingers): that arm is the game's\n",
             (unsigned long long)entity, (double)most);
    if (prop)
        g_ik_prop_ent = entity;
    g_sense_prop = prop;
}
#define IK_VT_LO (GAME_BASE + 0x09000000ull) /* the eboot's read-only data, where every vtable is (its program headers: 0x8ecc000 .. 0xa34c000) */
#define IK_VT_HI (GAME_BASE + 0x0a34c000ull)
/* an object (entity type 4) whose place is known: its position */
static bool ik_is_object(uint64_t p, float at[3])
{
    if (!ik_mapped(p, 0x100u))
        return false;
    const uint64_t vt = *(const volatile uint64_t *)(uintptr_t)p;
    if (vt < IK_VT_LO || vt >= IK_VT_HI || *(const volatile uint8_t *)(uintptr_t)(p + 0x30u) != 4u)
        return false;
    for (int i = 0; i < 3; i++)
        at[i] = ((const volatile float *)(uintptr_t)(p + 0x70u))[i];
    return isfinite(at[0]) && isfinite(at[1]) && isfinite(at[2]);
}
/* the draw threads: an object at `at`, `d2` from the animated palm */
static void ik_palm_note(uint64_t entity, const float at[3], float d2, const ik_wpn_delta &wd)
{
    if (__atomic_exchange_n(&g_ik_palm_busy, 1u, __ATOMIC_ACQUIRE))
        return; /* another thread is at it: the next frame will do */
    const uint32_t ms = *(const volatile uint32_t *)(uintptr_t)VR_CAM_TIME_MS;
    if (ms != g_ik_palm_now.ms)
    {
        if (g_ik_palm_now.entity)
            g_ik_palm_was = g_ik_palm_now, __atomic_fetch_add(&g_ik_palm_seq, 1u, __ATOMIC_RELEASE);
        g_ik_palm_now = {0, {}, 1e9f, ms};
    }
    if (d2 < g_ik_palm_now.d2)
    {
        const float d[3] = {at[0] - wd.old_pos[0], at[1] - wd.old_pos[1], at[2] - wd.old_pos[2]};
        g_ik_palm_now.entity = entity, g_ik_palm_now.d2 = d2;
        ik_qrot_inv(wd.hand_q, d, g_ik_palm_now.rel);
    }
    __atomic_store_n(&g_ik_palm_busy, 0u, __ATOMIC_RELEASE);
}
/* the gun last held (g_ik_known), further from the palm than a gun is taken at: still in the hand? */
static bool ik_known_lies(uint64_t entity, const ik_wpn_delta &wd)
{
    float at[3];
    if (!entity || entity != g_ik_known || (g_sense_stow_t && TSC_NS(g_sense_stow_t, tsc()) < 3000000000ull) || !wd.have_axes || !ik_is_object(entity, at))
        return false;
    const float d[3] = {at[0] - wd.old_pos[0], at[1] - wd.old_pos[1], at[2] - wd.old_pos[2]};
    float r[3], most = 0.0f;
    ik_qrot_inv(wd.hand_q, d, r);
    const float s[3] = {r[0] - g_ik_known_rel[0], r[1] - g_ik_known_rel[1], r[2] - g_ik_known_rel[2]};
    if (!(ik_dot3(d, d) < IK_PALM_KNOWN2 && ik_dot3(s, s) < IK_PALM_SHIFT2))
        return false;
    for (int a = 0; a < 3; a++)
    {
        float m[3], ax[3];
        for (int i = 0; i < 3; i++)
            m[i] = ((const volatile float *)(uintptr_t)(entity + 0x40u))[a * 4 + i];
        ik_qrot_inv(wd.hand_q, m, ax);
        most = fmaxf(most, fabsf(ik_dot3(ax, wd.fing)));
    }
    return most >= IK_PROP_AXIS;
}
/* once a refresh, the VR thread */
static void ik_held_tick(void)
{
    static ik_palm s_c = {};
    static uint32_t s_seq = 0, s_n = 0;
    static uint64_t s_seen = 0;
    const uint64_t now = tsc();
    const uint32_t wn = __atomic_load_n(&g_ik_wpn_seq, __ATOMIC_ACQUIRE);
    const ik_wpn_delta wd = g_ik_wpn_ring[wn & 3u];
    if (!g_vr_ik_on || !g_vr_ik_active || !wn || !wd.ts || TSC_NS(wd.ts, now) > 80000000ull)
    { /* no arms, no palm to go by */
        g_ik_held = 0;
        g_sense_prop = false;
        g_sense_armed = -1;
        s_n = 0, s_seen = now;
        return;
    }
    g_ik_nmaps = g_ik_asked = 0;
    const uint32_t seq = __atomic_load_n(&g_ik_palm_seq, __ATOMIC_ACQUIRE);
    if (seq != s_seq && !__atomic_exchange_n(&g_ik_palm_busy, 1u, __ATOMIC_ACQUIRE))
    {
        const ik_palm p = g_ik_palm_was;
        __atomic_store_n(&g_ik_palm_busy, 0u, __ATOMIC_RELEASE);
        s_seq = seq;
        const float x = p.rel[0] - s_c.rel[0], y = p.rel[1] - s_c.rel[1], z = p.rel[2] - s_c.rel[2];
        s_n = p.entity == s_c.entity && x * x + y * y + z * z < 0.015f * 0.015f ? s_n + 1u : 1u;
        s_c = p;
        if (s_n >= IK_PALM_FRAMES && p.d2 < IK_PALM_R2 && !(g_sense_prop && p.entity == g_ik_prop_ent))
            memcpy(g_ik_known_rel, p.rel, 12), g_ik_known = p.entity;
        if (s_n >= IK_PALM_FRAMES && p.entity != g_ik_held && (p.d2 < IK_PALM_R2 || ik_known_lies(p.entity, wd)))
        {
            g_ik_held = p.entity;
            s_seen = now;
            if (g_ik_held_new++ < 12u)
                flog(VR_LOG, "ik: in the hand now: object %#llx, %.3f m from the palm at (%.3f,%.3f,%.3f)\n",
                     (unsigned long long)p.entity, (double)sqrtf(p.d2), (double)p.rel[0], (double)p.rel[1], (double)p.rel[2]);
        }
    }
    float at[3];
    if (g_ik_held && ik_is_object(g_ik_held, at))
    {
        const float x = at[0] - wd.old_pos[0], y = at[1] - wd.old_pos[1], z = at[2] - wd.old_pos[2];
        if (x * x + y * y + z * z < IK_PALM_KEEP2 || ik_known_lies(g_ik_held, wd))
            s_seen = now;
    }
    else
        g_ik_held = 0;
    if (TSC_NS(s_seen, now) > 400000000ull)
        g_ik_held = 0;
    if (!g_ik_held || g_ik_held != g_ik_prop_ent)
        g_sense_prop = false;
    if (g_ik_held)
        g_sense_armed = g_sense_prop ? 0 : 1;
    else if (TSC_NS(s_seen, now) > 400000000ull)
        g_sense_armed = 0;
}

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

    ik_restore(0, local, obj, b2s, m_bones, n_slots);
    ik_restore(1, local, obj, b2s, m_bones, n_slots);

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
            wm.have_axes = ik_obj_posed(1, obj, b2s, m_bones, n_slots, wm.fing, wm.down);
            ik_qmul(ped_q, hq, wm.hand_q);
            ik_qnorm(wm.hand_q);
        }
    }

    /* THE GAME'S OWN TWO-HANDED HOLD of the gun, whenever its animation shows one (it aims so): the left palm and hand in the
     * right hand's space. The player's left hand at the gun takes it (sense.inc sa.support), before that a pistol's */
    static struct
    {
        uint64_t gun;
        float p[3], q[4];
    } s_hold = {};
    ik_grip gg;
    const bool have_gg = ik_grip_get(&gg);
    const int16_t shl = ik_slot(b2s, m_bones, n_slots, g_ik_c.h[0]), shr = ik_slot(b2s, m_bones, n_slots, g_ik_c.h[1]);
    const int16_t spl = ik_slot(b2s, m_bones, n_slots, g_ik_c.ph[0]);
    float rp[3] = {}; /* the right palm in the right hand's space */
    if (shl >= 0 && shr >= 0)
    {
        float rq[4], rqi[4], d[3], v[3];
        memcpy(rq, obj[shr].quat, 16);
        ik_qnorm(rq);
        const float *const lp = obj[spl >= 0 ? spl : shl].pos, *const pp = obj[have_wpn_b ? wpn_s : shr].pos;
        for (int i = 0; i < 3; i++)
            d[i] = pp[i] - obj[shr].pos[i];
        ik_qrot_inv(rq, d, rp);
        for (int i = 0; i < 3; i++)
            d[i] = lp[i] - pp[i];
        ik_qrot_inv(rq, d, v);
        const float along = have_gg ? ik_dot3(v, gg.barrel) : 9.0f;
        if (g_ik_held && !g_sense_prop && along > -0.06f && along < 0.60f && ik_dot3(v, v) - along * along < 0.10f * 0.10f)
        {
            if (s_hold.gun != g_ik_held)
                flog(VR_LOG, "ik: the game's two-handed hold of %#llx: the left palm %.3f along the barrel, %.3f off it\n",
                     (unsigned long long)g_ik_held, (double)along, (double)sqrtf(fmaxf(0.0f, ik_dot3(v, v) - along * along)));
            s_hold.gun = g_ik_held;
            for (int i = 0; i < 3; i++)
                s_hold.p[i] = rp[i] + v[i];
            ik_qconj(rq, rqi);
            ik_qmul(rqi, obj[shl].quat, s_hold.q);
            ik_qnorm(s_hold.q);
        }
    }
    static float s_on = 0.0f; /* how far the left hand is over to the gun, 0 .. 1 */
    static uint64_t s_on_t = 0;
    const uint64_t t_now = tsc();
    const float on_dt = s_on_t ? fminf(0.1f, (float)((double)TSC_NS(s_on_t, t_now) / 1e9)) : 0.0f;
    s_on_t = t_now;
    float want_w[2][3] = {}, want_f[2][3] = {}, want_u[2][3] = {};
    bool want[2] = {};
    /* in a seat a hand goes over to the wheel and back in a fifth of a second (0: the game's own) */
    static float s_free[2] = {1.0f, 1.0f};
    const uint32_t on_wheel = seated ? g_sense_wheel_drawn : 0u;

    bool any = false;
    float dbg_tgt[2][3] = {}, dbg_w[2][3] = {};
    for (int k = 0; k < 2; k++)
    {
        s_last_ok[k] = false;
        if (k == 1 && g_sense_prop)
            continue; /* the phone: its screen is drawn where the game's own hand holds it */
        s_free[k] = seated ? fmaxf(0.0f, fminf(1.0f, s_free[k] + ((on_wheel >> k & 1u) ? -on_dt : on_dt) / 0.2f)) : 1.0f;
        if (!sa.ok[k] || s_free[k] <= 0.0f)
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
        for (int i = 0; i < 3; i++)
            want_w[k][i] = H_obj[i] + dst_o[0][i], want_f[k][i] = dst_o[1][i], want_u[k][i] = dst_o[2][i];
        const int16_t own_h = k ? shr : shl, own_p = ik_slot(b2s, m_bones, n_slots, g_ik_c.ph[k]);
        float lf[3], ld[3];
        if (s_free[k] < 1.0f && own_h >= 0 && ik_obj_posed(k, obj, b2s, m_bones, n_slots, lf, ld))
        {
            float q[4], gf[3], gd[3];
            memcpy(q, obj[own_h].quat, 16), ik_qnorm(q);
            ik_qrot(q, lf, gf), ik_qrot(q, ld, gd);
            const float a = 1.0f - s_free[k] * s_free[k] * (3.0f - 2.0f * s_free[k]);
            const float *const gp = obj[own_p >= 0 ? own_p : own_h].pos;
            for (int i = 0; i < 3; i++)
                want_w[k][i] += a * (gp[i] - want_w[k][i]), want_f[k][i] += a * (gf[i] - want_f[k][i]),
                    want_u[k][i] += a * (-gd[i] - want_u[k][i]);
            ik_norm3(want_f[k]), ik_norm3(want_u[k]);
        }
        want[k] = true;
    }
    /* THE PLAYER'S SHOULDERS, not the stance's: aiming, the game stands side on, its left shoulder far forward, and the
     * left forearm came in from the side with the wrist bent up to 98 degrees (console 2026-12-30). They go where a person
     * facing the way of the head and the hands has them, 20 cm at most; they are out of the picture themselves */
    float shift[2][3] = {};
    if (!seated && (want[0] || want[1]))
    {
        const int16_t us[2] = {ik_slot(b2s, m_bones, n_slots, g_ik_c.ua[0]), ik_slot(b2s, m_bones, n_slots, g_ik_c.ua[1])};
        float f[2] = {}, h[2] = {};
        for (int r = 0; r < 2; r++) /* the camera's ahead over the ground; looking down, its up is that */
            f[r] = ik_dot3(&cam_frame[4], &mp[r * 4]) - cam_frame[6] * ik_dot3(&cam_frame[8], &mp[r * 4]);
        for (int k = 0; k < 2; k++)
            for (int r = 0; want[k] && r < 2; r++)
                h[r] += want_w[k][r] - H_obj[r];
        const float fl = sqrtf(f[0] * f[0] + f[1] * f[1]), hl = sqrtf(h[0] * h[0] + h[1] * h[1]);
        if (us[0] >= 0 && us[1] >= 0 && fl > 0.2f)
        {
            for (int r = 0; r < 2; r++)
                f[r] = f[r] / fl + (hl > 0.15f ? h[r] / hl : 0.0f);
            const float l = sqrtf(f[0] * f[0] + f[1] * f[1]);
            float half = 0.0f;
            for (int i = 0; i < 3; i++)
                half += (obj[us[0]].pos[i] - obj[us[1]].pos[i]) * (obj[us[0]].pos[i] - obj[us[1]].pos[i]);
            half = 0.5f * sqrtf(half);
            for (int k = 0; l > 0.3f && half > 0.10f && half < 0.30f && k < 2; k++)
            {
                const float sd = k ? half : -half, fx = f[0] / l, fy = f[1] / l;
                const float at[3] = {H_obj[0] + sd * fy - 0.04f * fx, H_obj[1] - sd * fx - 0.04f * fy, H_obj[2] - 0.22f};
                for (int i = 0; i < 3; i++)
                    shift[k][i] = at[i] - obj[us[k]].pos[i];
                const float n = sqrtf(ik_dot3(shift[k], shift[k]));
                for (int i = 0; n > 0.20f && i < 3; i++)
                    shift[k][i] *= 0.20f / n;
            }
        }
    }
    { /* and they glide there (ik_shoulder_follow), seen from the eyes in the world's axes */
        static float s_sh[2][3] = {}, s_look[2] = {};
        static bool s_have[2] = {};
        const float cl = sqrtf(cam_frame[4] * cam_frame[4] + cam_frame[5] * cam_frame[5]);
        const bool cut = on_dt <= 0.0f || on_dt >= 0.1f ||
                         (cl > 0.3f && (s_look[0] * cam_frame[4] + s_look[1] * cam_frame[5]) / cl < 0.94f); /* a snap turn */
        if (cl > 0.3f)
            s_look[0] = cam_frame[4] / cl, s_look[1] = cam_frame[5] / cl;
        for (int k = 0; k < 2; k++)
        {
            const int16_t su = ik_slot(b2s, m_bones, n_slots, g_ik_c.ua[k]);
            if (seated || !want[k] || su < 0)
            {
                s_have[k] = false;
                continue;
            }
            float o[3], w[3];
            for (int i = 0; i < 3; i++)
                o[i] = obj[su].pos[i] + shift[k][i] - H_obj[i];
            for (int c = 0; c < 3; c++)
                w[c] = o[0] * mp[c] + o[1] * mp[4 + c] + o[2] * mp[8 + c];
            if (!s_have[k] || cut)
                memcpy(s_sh[k], w, 12);
            else
            {
                float d[3] = {w[0] - s_sh[k][0], w[1] - s_sh[k][1], w[2] - s_sh[k][2]};
                g_ik_sh_jump = fmaxf(g_ik_sh_jump, sqrtf(ik_dot3(d, d)));
                ik_shoulder_follow(s_sh[k], w, on_dt);
            }
            s_have[k] = true;
            for (int i = 0; i < 3; i++)
                shift[k][i] = H_obj[i] + ik_dot3(s_sh[k], &mp[i * 4]) - obj[su].pos[i];
            const float n = sqrtf(ik_dot3(shift[k], shift[k]));
            for (int i = 0; n > 0.35f && i < 3; i++)
                shift[k][i] *= 0.35f / n;
        }
    }
    for (int k = 1; k >= 0; k--) /* the right one first: the left may hold on to what it holds */
    {
        if (!want[k])
            continue;
        if (k == 0)
        {
            const bool known = s_hold.gun && s_hold.gun == g_ik_held;
            const bool on = sa.support && s_last_ok[1] && have_gg && shr >= 0 && (known || !sa.two_handed);
            s_on = fmaxf(0.0f, fminf(1.0f, s_on + (on ? on_dt : -on_dt) / 0.12f));
            if (s_on > 0.0f && s_last_ok[1] && have_gg && shr >= 0)
            {
                float rq[4], p[3], o[3];
                memcpy(rq, obj[shr].quat, 16);
                ik_qnorm(rq);
                if (known)
                    memcpy(p, s_hold.p, 12);
                else
                { /* round the other hand: ahead of its palm, under it and to its left */
                    float right[3] = {};
                    if (gg.have_top)
                        ik_cross3(gg.barrel, gg.top, right), ik_norm3(right);
                    for (int i = 0; i < 3; i++)
                        p[i] = rp[i] + 0.015f * gg.barrel[i] - (gg.have_top ? 0.03f * gg.top[i] : 0.0f) - 0.035f * right[i];
                }
                ik_qrot(rq, p, o);
                for (int i = 0; i < 3; i++)
                    want_w[0][i] += s_on * (obj[shr].pos[i] + o[i] - want_w[0][i]);
                float lf[3], ld[3], q[4], tf[3], td[3];
                if (known && ik_obj_posed(0, obj, b2s, m_bones, n_slots, lf, ld))
                {
                    ik_qmul(rq, s_hold.q, q);
                    ik_qrot(q, lf, tf), ik_qrot(q, ld, td);
                    for (int i = 0; i < 3; i++)
                        want_f[0][i] += s_on * (tf[i] - want_f[0][i]), want_u[0][i] += s_on * (-td[i] - want_u[0][i]);
                    ik_norm3(want_f[0]), ik_norm3(want_u[0]);
                }
            }
        }
        const float *const w_obj = want_w[k];
        dbg_tgt[k][0] = w_obj[0], dbg_tgt[k][1] = w_obj[1], dbg_tgt[k][2] = w_obj[2];
        if (ik_solve_arm(k, local, obj, b2s, par, m_bones, n_slots, w_obj, want_f[k], want_u[k], shift[k], mp))
        {
            if (k == 0 ? s_on <= 0.0f && !g_sense_prop : g_sense_armed == 0 && !g_ik_held && !g_sense_prop)
            {
                const float curl[3] = {g_sense_curl[k][0], g_sense_curl[k][1], g_sense_curl[k][2]};
                ik_fingers(k, curl, local, obj, b2s, par, m_bones, n_slots);
            }
            const int16_t sh = b2s[g_ik_c.h[k]];
            s_last_w[k][0] = obj[sh].pos[0], s_last_w[k][1] = obj[sh].pos[1], s_last_w[k][2] = obj[sh].pos[2];
            dbg_w[k][0] = obj[sh].pos[0], dbg_w[k][1] = obj[sh].pos[1], dbg_w[k][2] = obj[sh].pos[2];
            s_last_ok[k] = true;
            any = true;
        }
    }
    if (g_sense_prop && have_wpn_b)
    { /* nothing moved: only so that what is held goes on being known */
        const uint32_t wn = __atomic_load_n(&g_ik_wpn_seq, __ATOMIC_RELAXED) + 1u;
        ik_wpn_delta &wd = g_ik_wpn_ring[wn & 3u];
        wd = wm;
        memcpy(wd.old_pos, ph_old_w, 12), memcpy(wd.new_pos, ph_old_w, 12);
        wd.dq[0] = wd.dq[1] = wd.dq[2] = 0.0f, wd.dq[3] = 1.0f;
        wd.ts = tsc();
        __atomic_store_n(&g_ik_wpn_seq, wn, __ATOMIC_RELEASE);
        any = true;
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
    /* vehicles and peds stand close too: they are not what is looked for */
    const uint8_t type = *(const volatile uint8_t *)((uintptr_t)entity + 0x30u);
    if ((type & 0xfeu) == 2u)
        return;
    const volatile float *const at = (const volatile float *)((uintptr_t)entity + 0x70u);
    float o = 0.0f, n = 0.0f;
    for (int i = 0; i < 3; i++)
    {
        const float a = at[i] - wd.old_pos[i], b = at[i] - wd.new_pos[i];
        o += a * a, n += b * b;
    }
    if (!(o < 4.0f))
        return;
    g_ik_near.near2m++;
    if (o < g_ik_near.d2_old)
    {
        g_ik_near.d2_old = o, g_ik_near.d2_new = n;
        g_ik_near.slot = slot;
        g_ik_near.type = type;
        g_ik_near.entity = (uint64_t)(uintptr_t)entity;
        g_ik_near.age_ns = TSC_NS(wd.ts, tsc());
    }
}
static void ik_log(void)
{
    const ik_near_obj n = g_ik_near;
    g_ik_near = {1e9f, 1e9f, 0, 0, 0, 0, 0, 0};
    flog(VR_LOG, "ik: hands posed by the game L %llu R %llu, not posed (its own arm shown) L %llu R %llu, drawn again L %llu R %llu",
         (unsigned long long)g_ik_posed[0], (unsigned long long)g_ik_posed[1], (unsigned long long)g_ik_unposed[0],
         (unsigned long long)g_ik_unposed[1], (unsigned long long)g_ik_again[0], (unsigned long long)g_ik_again[1]);
    flog(VR_LOG, " | right index (%.3f,%.3f,%.3f) (%.3f,%.3f,%.3f) (%.3f,%.3f,%.3f) (%.3f,%.3f,%.3f) | wrist at most L %.0f / %.0f R %.0f / %.0f deg (bend / roll) | objects drawn %u, "
         "under 2 m of the palm %u", 
         (double)g_ik_seen[1][0][0], (double)g_ik_seen[1][0][1], (double)g_ik_seen[1][0][2],
         (double)g_ik_seen[1][1][0], (double)g_ik_seen[1][1][1], (double)g_ik_seen[1][1][2],
         (double)g_ik_seen[1][2][0], (double)g_ik_seen[1][2][1], (double)g_ik_seen[1][2][2],
         (double)g_ik_seen[1][3][0], (double)g_ik_seen[1][3][1], (double)g_ik_seen[1][3][2],
         (double)g_ik_bend[0], (double)g_ik_roll[0], (double)g_ik_bend[1], (double)g_ik_roll[1], n.calls, n.near2m);
    flog(VR_LOG, "ik: shoulders: the game's stance put one up to %.1f cm from where it was drawn\n", (double)g_ik_sh_jump * 100.0);
    g_ik_sh_jump = 0.0f;
    g_ik_bend[0] = g_ik_bend[1] = g_ik_roll[0] = g_ik_roll[1] = 0.0f;
    flog(VR_LOG, " | held %#llx (armed %d, taken %u times) drawn %llu, its axes along the fingers %.2f %.2f %.2f",
         (unsigned long long)g_ik_held, (int)g_sense_armed, g_ik_held_new, (unsigned long long)g_ik_held_draws,
         (double)g_ik_held_ax[0], (double)g_ik_held_ax[1], (double)g_ik_held_ax[2]);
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
    /* 10 .. 28, the rest of the family (vtables 0x0a114088 .. 0x0a115b08, 0x0a2a8810 .. 0x0a2a9c08, the same arguments):
     * with only the ten above the held pistol passed none of them within 1.5 m of the hand (console 2026-12-30) */
    {GAME_BASE + 0x0a114098ull, GAME_BASE + 0x007eb7d0ull, false},
    {GAME_BASE + 0x0a114238ull, GAME_BASE + 0x06251730ull, false},
    {GAME_BASE + 0x0a1143f0ull, GAME_BASE + 0x007eb940ull, false},
    {GAME_BASE + 0x0a114588ull, GAME_BASE + 0x007eb940ull, false},
    {GAME_BASE + 0x0a114728ull, GAME_BASE + 0x007e7eb0ull, false},
    {GAME_BASE + 0x0a1148c8ull, GAME_BASE + 0x007eb940ull, false},
    {GAME_BASE + 0x0a114a68ull, GAME_BASE + 0x007e7eb0ull, false},
    {GAME_BASE + 0x0a114c08ull, GAME_BASE + 0x007f0e30ull, false},
    {GAME_BASE + 0x0a114dc8ull, GAME_BASE + 0x007f1430ull, false},
    {GAME_BASE + 0x0a114f68ull, GAME_BASE + 0x03217aa0ull, false},
    {GAME_BASE + 0x0a115108ull, GAME_BASE + 0x062ba2e0ull, false},
    {GAME_BASE + 0x0a1152a8ull, GAME_BASE + 0x007f2130ull, false},
    {GAME_BASE + 0x0a115b18ull, GAME_BASE + 0x007f06a0ull, false},
    {GAME_BASE + 0x0a2a8820ull, GAME_BASE + 0x007f7ed0ull, false},
    {GAME_BASE + 0x0a2a89c0ull, GAME_BASE + 0x0627f160ull, false},
    {GAME_BASE + 0x0a2a8d00ull, GAME_BASE + 0x007f7e90ull, false},
    {GAME_BASE + 0x0a2a96b0ull, GAME_BASE + 0x007eb940ull, false},
    {GAME_BASE + 0x0a2a9a58ull, GAME_BASE + 0x007e9740ull, false},
    {GAME_BASE + 0x0a2a9c18ull, GAME_BASE + 0x007e82d0ull, false},
};
#define IK_OBJ_DHS (sizeof(IK_OBJ_DH) / sizeof(IK_OBJ_DH[0]))
static uint64_t g_ik_obj_orig[IK_OBJ_DHS] = {};

/* THE GUN STAYS IN THE PALM it settled in: putting it away, swapping it or stumbling, the game's animation takes it out of
 * the animated hand while the player's own goes on holding nothing beside a gun in the air (console 2026-12-30). How it
 * lay in the hand while that did not change is kept - ONE hold for as long as it is this gun: standing, aiming and running
 * the game has it 3 cm and some degrees elsewhere each, and the gun, its barrel and the laser with it shifted in a hand that
 * did not move (console 2026-12-31). Taken once, and once more at the first aim, which lays it best; up to IK_GLUE_FAR from
 * the animated palm, from there on it is where the game has it. m: as the game has it, changed in place */
#define IK_GLUE_FAR2 (0.30f * 0.30f)
struct ik_glue
{
    uint64_t entity;
    uint32_t ms, same; /* the last game frame looked at; frames it has lain still */
    bool have, aimed; /* how it lies is known; and from an aim */
    float at[3], ax[3][3], was[3], was_x[3], was_z[3];
};
static ik_glue g_ik_glue[2] = {};
static uint32_t g_ik_glue_busy = 0;
static volatile uint32_t g_ik_glued = 0;
static bool ik_glue_hold(int c, uint64_t entity, const ik_wpn_delta &wd, float most, float m[16])
{
    float r[3], ax[3][3];
    const float to[3] = {m[12] - wd.old_pos[0], m[13] - wd.old_pos[1], m[14] - wd.old_pos[2]};
    ik_qrot_inv(wd.hand_q, to, r);
    for (int a = 0; a < 3; a++)
        ik_qrot_inv(wd.hand_q, &m[a * 4], ax[a]);
    for (uint32_t spin = 0; __atomic_exchange_n(&g_ik_glue_busy, 1u, __ATOMIC_ACQUIRE) != 0u; spin++)
    {
        if (spin > 2000u)
            return true;
        __builtin_ia32_pause();
    }
    ik_glue &g = g_ik_glue[c];
    if (g.entity != entity)
        g = {}, g.entity = entity;
    const auto off = [](const float *a, const float *b) {
        const float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
        return ik_dot3(d, d);
    };
    const float r2 = ik_dot3(r, r);
    const uint32_t ms = *(const volatile uint32_t *)(uintptr_t)VR_CAM_TIME_MS;
    if (ms != g.ms)
    {
        g.same = off(r, g.was) < 0.004f * 0.004f && ik_dot3(ax[0], g.was_x) > 0.9986f && ik_dot3(ax[2], g.was_z) > 0.9986f ? g.same + 1u : 0u;
        memcpy(g.was, r, 12), memcpy(g.was_x, ax[0], 12), memcpy(g.was_z, ax[2], 12);
        g.ms = ms;
        const bool aims = tsc() < __atomic_load_n(&g_vr_aim_until, __ATOMIC_RELAXED);
        if (g.same >= 8u && r2 < 0.10f * 0.10f && most >= IK_PROP_AXIS && (!g.have || (aims && !g.aimed)))
            memcpy(g.at, r, 12), memcpy(g.ax, ax, sizeof(ax)), g.have = true, g.aimed = aims;
    }
    bool with_hand = r2 < IK_GLUE_FAR2;
    if (g.have && with_hand)
    {
        float w[3];
        ik_qrot(wd.hand_q, g.at, w);
        for (int i = 0; i < 3; i++)
            m[12 + i] = wd.old_pos[i] + w[i];
        for (int a = 0; a < 3; a++)
            ik_qrot(wd.hand_q, g.ax[a], &m[a * 4]);
        __atomic_fetch_add(&g_ik_glued, 1u, __ATOMIC_RELAXED);
    }
    __atomic_store_n(&g_ik_glue_busy, 0u, __ATOMIC_RELEASE);
    return with_hand;
}

static uint64_t ik_obj_dh_wrap(ik_ped_dh_fn orig, void *self, void *entity, uint64_t frame_id, void *ctx, uint64_t a5,
                               uint64_t a6, uint32_t slot)
{
    float *patched_mtx[2] = {};
    float saved_mtx[2][16];
    if (g_vr_ik_on && g_vr_ik_active && entity)
        ik_near_note(entity, slot);
    const bool held = entity && (uint64_t)(uintptr_t)entity == g_ik_held;
    if (held)
        __atomic_fetch_add(&g_ik_held_draws, 1u, __ATOMIC_RELAXED);
    const bool weapon = held || IK_OBJ_DH[slot].weapon;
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
                const float *const own = (const float *)((uintptr_t)entity + 0x40u);
                const float to[3] = {own[12] - wd.old_pos[0], own[13] - wd.old_pos[1], own[14] - wd.old_pos[2]};
                const float to2 = ik_dot3(to, to);
                if (to2 < ((uint64_t)(uintptr_t)entity == g_ik_known ? IK_PALM_KNOWN2 : IK_PALM_R2))
                    ik_palm_note((uint64_t)(uintptr_t)entity, own + 12, to2, wd);
                /* what is fitted to the held gun (a silencer, a sight) lies along its barrel; anything else near the hand
                 * - a second gun in its holster - stays where it is */
                bool fitted = false, known = false;
                if (g_ik_held && !held)
                {
                    const ik_grip g = g_ik_grip[__atomic_load_n(&g_ik_grip_seq, __ATOMIC_ACQUIRE) & 1u];
                    if (g.ts && TSC_NS(g.ts, tsc()) < IK_GRIP_NS)
                    {
                        float r[3];
                        ik_qrot_inv(wd.hand_q, to, r);
                        const float along = ik_dot3(r, g.barrel);
                        known = true;
                        fitted = along > -0.30f && along < 0.90f && to2 - along * along < 0.12f * 0.12f;
                    }
                }
                const float reach = known ? (fitted ? 1.0f : 0.0f) : weapon ? 0.36f /* 60 cm */ : 0.0625f /* 25 cm */;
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
                    if (isfinite(d2) && d2 < reach)
                    {
                        memcpy(saved_mtx[c], m, sizeof(m));
                        float most = 0.0f;
                        for (int a = 0; held && wd.have_axes && a < 3; a++)
                        {
                            float ax[3];
                            ik_qrot_inv(wd.hand_q, &m[a * 4], ax);
                            g_ik_held_ax[a] = ik_dot3(ax, wd.fing);
                            most = fmaxf(most, fabsf(g_ik_held_ax[a]));
                        }
                        if (held && wd.have_axes && (c == 1 || !patched_mtx[0]))
                            ik_prop_note((uint64_t)(uintptr_t)entity, most);
                        /* first how it lies in the hand, then the barrel and the muzzle of the gun as it is drawn */
                        if (held && !g_sense_prop && !ik_glue_hold(c, (uint64_t)(uintptr_t)entity, wd, most, m))
                            continue; /* the game has it somewhere else by now */
                        if (wd.have_axes && (held || (!g_ik_held && d2 < 0.0625f)))
                        { /* how the gun lies in the hand, for the next solve (within 37 degrees of the fingers) */
                            ik_grip g = {};
                            const float top[3] = {-wd.down[0], -wd.down[1], -wd.down[2]};
                            if (ik_object_axis(m, wd.hand_q, wd.fing, 0.80f, g.barrel))
                            {
                                g.have_top = ik_object_axis(m, wd.hand_q, top, 0.70f, g.top) &&
                                             fabsf(ik_dot3(g.top, g.barrel)) < 0.3f;
                                static uint64_t s_said = 0, s_bore_t = 0;
                                static float s_bore[3];
                                static bool s_have = false;
                                if (held && (s_said != g_ik_held || TSC_NS(s_bore_t, tsc()) > 200000000ull))
                                    s_have = ik_find_bore(oskel, m, wd.old_pos, wd.hand_q, g.barrel, s_bore), s_bore_t = tsc();
                                g.have_bore = held && s_have;
                                memcpy(g.bore, s_bore, 12);
                                if (held && s_said != g_ik_held)
                                {
                                    s_said = g_ik_held;
                                    flog(VR_LOG, "ik: the gun's muzzle %s, %.3f %.3f %.3f from the palm (hand space), %.3f along the barrel\n",
                                         g.have_bore ? "found" : "NOT found (a pistol's taken)", (double)g.bore[0],
                                         (double)g.bore[1], (double)g.bore[2], (double)ik_dot3(g.bore, g.barrel));
                                }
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
                        const float rel[3] = {m[12] - wd.old_pos[0], m[13] - wd.old_pos[1], m[14] - wd.old_pos[2]};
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
static const ik_ped_dh_fn IK_OBJ_HOOKS[] = {
    ik_obj_dh_hook<0>, ik_obj_dh_hook<1>, ik_obj_dh_hook<2>, ik_obj_dh_hook<3>, ik_obj_dh_hook<4>,
    ik_obj_dh_hook<5>, ik_obj_dh_hook<6>, ik_obj_dh_hook<7>, ik_obj_dh_hook<8>, ik_obj_dh_hook<9>,
    ik_obj_dh_hook<10>, ik_obj_dh_hook<11>, ik_obj_dh_hook<12>, ik_obj_dh_hook<13>, ik_obj_dh_hook<14>,
    ik_obj_dh_hook<15>, ik_obj_dh_hook<16>, ik_obj_dh_hook<17>, ik_obj_dh_hook<18>, ik_obj_dh_hook<19>,
    ik_obj_dh_hook<20>, ik_obj_dh_hook<21>, ik_obj_dh_hook<22>, ik_obj_dh_hook<23>, ik_obj_dh_hook<24>,
    ik_obj_dh_hook<25>, ik_obj_dh_hook<26>, ik_obj_dh_hook<27>, ik_obj_dh_hook<28>,
};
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
