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
 *   /data/vivr/ps5-fg-sense-spheres-off  hide placeholder blue/orange Sense spheres while IK is active
 */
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
#define IK_MAX_SUB         192         /* Full topological arm subtree (rolls, twists, elbow, wrist, fingers, PH) */

struct ik_xform
{
    float quat[4];  /* xyzw */
    float pos[4];   /* xyz, pad */
    float scale[4]; /* xyz, pad */
};
static_assert(sizeof(ik_xform) == 48, "RAGE 9 TransformV is 48 bytes");

struct ik_cache
{
    uintptr_t skel;
    uint32_t m_bones;
    int32_t ua[2], fa[2], h[2], ph[2]; /* 0 = left, 1 = right */
    int32_t sub[2][IK_MAX_SUB];        /* ALL descendants of UpperArm, sorted strictly by tree depth (parent first) */
    int n_sub[2];
};

static ik_cache g_ik_c = {};

static inline bool ik_heap(uintptr_t p)
{
    return p >= 0x100000000ull && p < 0x80000000000ull;
}

static inline float ik_dot3(const float a[3], const float b[3])
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
static inline void ik_cross3(const float a[3], const float b[3], float o[3])
{
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}
static inline float ik_norm3(float v[3])
{
    const float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 1e-6f)
        v[0] /= l, v[1] /= l, v[2] /= l;
    return l;
}
static inline void ik_qnorm(float q[4])
{
    const float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (l > 1e-6f)
        for (int i = 0; i < 4; i++)
            q[i] /= l;
    else
        q[0] = q[1] = q[2] = 0.0f, q[3] = 1.0f;
}
static inline void ik_qconj(const float q[4], float o[4])
{
    o[0] = -q[0], o[1] = -q[1], o[2] = -q[2], o[3] = q[3];
}
static inline void ik_qmul(const float a[4], const float b[4], float o[4])
{
    const float x = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    const float y = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    const float z = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    const float w = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    o[0] = x, o[1] = y, o[2] = z, o[3] = w;
}
static inline void ik_qrot(const float q[4], const float v[3], float o[3])
{
    const float tx = 2.0f * (q[1] * v[2] - q[2] * v[1]);
    const float ty = 2.0f * (q[2] * v[0] - q[0] * v[2]);
    const float tz = 2.0f * (q[0] * v[1] - q[1] * v[0]);
    o[0] = v[0] + q[3] * tx + (q[1] * tz - q[2] * ty);
    o[1] = v[1] + q[3] * ty + (q[2] * tx - q[0] * tz);
    o[2] = v[2] + q[3] * tz + (q[0] * ty - q[1] * tx);
}
/* Shortest-arc rotation quaternion taking unit vector a to unit vector b (handles near-antiparallel safely). */
static void ik_qswing(const float a[3], const float b[3], float q[4])
{
    const float d = ik_dot3(a, b);
    if (d < -0.9999f)
    {
        float axis[3] = {1.0f, 0.0f, 0.0f};
        float tmp[3];
        ik_cross3(a, axis, tmp);
        if (ik_norm3(tmp) < 1e-4f)
        {
            axis[0] = 0.0f, axis[1] = 1.0f, axis[2] = 0.0f;
            ik_cross3(a, axis, tmp);
            ik_norm3(tmp);
        }
        q[0] = tmp[0], q[1] = tmp[1], q[2] = tmp[2], q[3] = 0.0f;
        return;
    }
    float c[3];
    ik_cross3(a, b, c);
    q[0] = c[0], q[1] = c[1], q[2] = c[2], q[3] = 1.0f + d;
    ik_qnorm(q);
}
/* Bounded shortest-arc swing: limits rotation angle to max_rad so the wrist can never invert or pinch 180 deg. */
static void ik_qswing_clamped(const float a[3], const float b[3], float max_rad, float q[4])
{
    const float d = fmaxf(-1.0f, fminf(1.0f, ik_dot3(a, b)));
    const float ang = acosf(d);
    if (ang < 1e-4f)
    {
        q[0] = q[1] = q[2] = 0.0f;
        q[3] = 1.0f;
        return;
    }
    float axis[3];
    ik_cross3(a, b, axis);
    if (ik_norm3(axis) < 1e-4f)
    {
        q[0] = q[1] = q[2] = 0.0f;
        q[3] = 1.0f;
        return;
    }
    const float h = 0.5f * (ang > max_rad ? max_rad : ang);
    const float s = sinf(h);
    q[0] = axis[0] * s;
    q[1] = axis[1] * s;
    q[2] = axis[2] * s;
    q[3] = cosf(h);
}
/* Extract unit quaternion from orthonormal RAGE Mat34V (rows = right, fwd, up in mp[0..10]). */
static void ik_mat_to_quat(const float mp[16], float q[4])
{
    /* RAGE Mat34V columns are mp[0..2], mp[4..6], mp[8..10] -> m[row][col] = mp[col*4 + row]. */
    const float m00 = mp[0], m10 = mp[1], m20 = mp[2];
    const float m01 = mp[4], m11 = mp[5], m21 = mp[6];
    const float m02 = mp[8], m12 = mp[9], m22 = mp[10];
    const float tr = m00 + m11 + m22;
    if (tr > 0.0f)
    {
        const float s = sqrtf(tr + 1.0f) * 2.0f;
        q[3] = 0.25f * s;
        q[0] = (m21 - m12) / s;
        q[1] = (m02 - m20) / s;
        q[2] = (m10 - m01) / s;
    }
    else if (m00 > m11 && m00 > m22)
    {
        const float s = sqrtf(1.0f + m00 - m11 - m22) * 2.0f;
        q[3] = (m21 - m12) / s;
        q[0] = 0.25f * s;
        q[1] = (m01 + m10) / s;
        q[2] = (m02 + m20) / s;
    }
    else if (m11 > m22)
    {
        const float s = sqrtf(1.0f + m11 - m00 - m22) * 2.0f;
        q[3] = (m02 - m20) / s;
        q[0] = (m01 + m10) / s;
        q[1] = 0.25f * s;
        q[2] = (m12 + m21) / s;
    }
    else
    {
        const float s = sqrtf(1.0f + m22 - m00 - m11) * 2.0f;
        q[3] = (m10 - m01) / s;
        q[0] = (m02 + m20) / s;
        q[1] = (m12 + m21) / s;
        q[2] = 0.25f * s;
    }
    ik_qnorm(q);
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

static bool ik_solve_arm(int side, ik_xform *local, ik_xform *obj, const int16_t *b2s, const int16_t *par,
                         uint32_t m_bones, uint32_t n_slots, const float w_tgt[3], const float aim_obj[3])
{
    const int32_t bua = g_ik_c.ua[side], bfa = g_ik_c.fa[side], bh = g_ik_c.h[side];
    if (bua < 0 || bfa < 0 || bh < 0 || (uint32_t)bua >= m_bones || (uint32_t)bfa >= m_bones || (uint32_t)bh >= m_bones)
        return false;
    const int16_t sua = b2s[bua], sfa = b2s[bfa], sh = b2s[bh];
    if (sua < 0 || sfa < 0 || sh < 0 || (uint32_t)sua >= n_slots || (uint32_t)sfa >= n_slots || (uint32_t)sh >= n_slots)
    {
        g_vr_ik_slot_miss++;
        return false;
    }
    const float S[3]  = {obj[sua].pos[0], obj[sua].pos[1], obj[sua].pos[2]};
    const float E0[3] = {obj[sfa].pos[0], obj[sfa].pos[1], obj[sfa].pos[2]};
    const float W0[3] = {obj[sh].pos[0],  obj[sh].pos[1],  obj[sh].pos[2]};
    if (!isfinite(w_tgt[0]) || !isfinite(w_tgt[1]) || !isfinite(w_tgt[2]) ||
        !isfinite(S[0]) || !isfinite(E0[0]) || !isfinite(W0[0]))
        return false;
    float d1_old[3] = {E0[0] - S[0], E0[1] - S[1], E0[2] - S[2]};
    float d2_old[3] = {W0[0] - E0[0], W0[1] - E0[1], W0[2] - E0[2]};
    const float L1 = ik_norm3(d1_old);
    const float L2 = ik_norm3(d2_old);
    if (L1 < 0.12f || L1 > 0.55f || L2 < 0.12f || L2 > 0.55f)
        return false;

    float to_w[3] = {w_tgt[0] - S[0], w_tgt[1] - S[1], w_tgt[2] - S[2]};
    const float raw_d = ik_norm3(to_w);
    if (raw_d < 1e-4f)
        return false;
    const float d_min = fabsf(L1 - L2) + 0.02f;
    const float d_max = (L1 + L2) * 0.992f;
    const float d = raw_d < d_min ? d_min : (raw_d > d_max ? d_max : raw_d);

    /* Anatomical pole vector in ped object space (+X right, +Y forward, +Z up): elbows out, slightly back & down. */
    float pole[3] = {side ? 0.65f : -0.65f, -0.45f, -0.70f};
    const float pdot = ik_dot3(pole, to_w);
    float bend[3] = {pole[0] - pdot * to_w[0], pole[1] - pdot * to_w[1], pole[2] - pdot * to_w[2]};
    if (ik_norm3(bend) < 1e-4f)
    {
        bend[0] = side ? 1.0f : -1.0f;
        bend[1] = 0.0f;
        bend[2] = 0.0f;
    }

    const float cos_a = fmaxf(-1.0f, fminf(1.0f, (L1 * L1 + d * d - L2 * L2) / (2.0f * L1 * d)));
    const float sin_a = sqrtf(fmaxf(0.0f, 1.0f - cos_a * cos_a));
    const float E_new[3] = {S[0] + L1 * (cos_a * to_w[0] + sin_a * bend[0]),
                            S[1] + L1 * (cos_a * to_w[1] + sin_a * bend[1]),
                            S[2] + L1 * (cos_a * to_w[2] + sin_a * bend[2])};
    const float W_new[3] = {S[0] + d * to_w[0], S[1] + d * to_w[1], S[2] + d * to_w[2]};
    float u1_new[3] = {E_new[0] - S[0], E_new[1] - S[1], E_new[2] - S[2]};
    float u2_new[3] = {W_new[0] - E_new[0], W_new[1] - E_new[1], W_new[2] - E_new[2]};
    ik_norm3(u1_new);
    ik_norm3(u2_new);

    float q_ua_d[4], q_fa_d[4], tmp[4];
    ik_qswing(d1_old, u1_new, q_ua_d);
    ik_qswing(d2_old, u2_new, q_fa_d);

    /* Hand orientation: carry the forearm's exact IK swing first (zero 180 deg wrist twist/pinch!),
     * then apply a bounded anatomical wrist bend (<= 55 deg) from the new forearm axis toward aim_obj. */
    float q_hand_old[4], q_hand_base[4], q_wrist[4], q_hand_new[4];
    memcpy(q_hand_old, obj[sh].quat, 16);
    ik_qnorm(q_hand_old);
    ik_qmul(q_fa_d, q_hand_old, q_hand_base);
    ik_qnorm(q_hand_base);
    ik_qswing_clamped(u2_new, aim_obj, 0.96f /* ~55 deg */, q_wrist);
    ik_qmul(q_wrist, q_hand_base, q_hand_new);
    ik_qnorm(q_hand_new);
    if (!isfinite(E_new[0]) || !isfinite(E_new[1]) || !isfinite(E_new[2]) ||
        !isfinite(W_new[0]) || !isfinite(W_new[1]) || !isfinite(W_new[2]) ||
        !isfinite(q_hand_new[0]) || !isfinite(q_hand_new[3]))
        return false;

    /* Update the 3 primary IK bones (UpperArm, Forearm, Hand). */
    ik_qmul(q_ua_d, obj[sua].quat, tmp);
    ik_qnorm(tmp);
    memcpy(obj[sua].quat, tmp, 16);

    ik_qmul(q_fa_d, obj[sfa].quat, tmp);
    ik_qnorm(tmp);
    memcpy(obj[sfa].quat, tmp, 16);
    obj[sfa].pos[0] = E_new[0], obj[sfa].pos[1] = E_new[1], obj[sfa].pos[2] = E_new[2];

    memcpy(obj[sh].quat, q_hand_new, 16);
    obj[sh].pos[0] = W_new[0], obj[sh].pos[1] = W_new[1], obj[sh].pos[2] = W_new[2];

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
        flog(VR_LOG, "ik: arm %c L1=%.3f L2=%.3f d=%.3f sub=%d S=(%.2f,%.2f,%.2f) W0=(%.2f,%.2f,%.2f)\n",
             side ? 'R' : 'L', (double)L1, (double)L2, (double)d, g_ik_c.n_sub[side],
             (double)S[0], (double)S[1], (double)S[2], (double)W0[0], (double)W0[1], (double)W0[2]);
    }
    return true;
}

/* Rigid world-space PH_R_Hand delta published by CPedDrawHandler for held-weapon CObject attachment. */
struct ik_wpn_delta
{
    float old_pos[3];
    float new_pos[3];
    float dq[4]; /* world-space rotation delta: new_q * conj(old_q) */
    uint64_t ts;
};
static ik_wpn_delta g_ik_wpn_ring[2] = {};
static uint32_t g_ik_wpn_seq = 0;

struct ik_cam_snap
{
    float frame[16];
    float base_fwd[3];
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
static void ik_cam_publish(const float *cam_frame, const float *base_fwd)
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
    if (base_fwd)
        memcpy(dst.base_fwd, base_fwd, sizeof(dst.base_fwd));
    else
        memcpy(dst.base_fwd, cam_frame + 4, sizeof(dst.base_fwd));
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
    if (!g_vr_ik_on || !g_vr_view_fp || vr_seated() || g_vr_paused || g_vr_cf_flying || !vr_active())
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
            const float ex = H_obj[0] - h_anat[0], ey = H_obj[1] - h_anat[1], ez = H_obj[2] - h_anat[2];
            if (ex * ex + ey * ey + ez * ez > 0.12f /* > 35 cm off anatomical eyes */)
                memcpy(H_obj, h_anat, sizeof(H_obj));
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

    bool any = false;
    float dbg_tgt[2][3] = {}, dbg_w[2][3] = {};
    for (int k = 0; k < 2; k++)
    {
        s_last_ok[k] = false;
        if (!sa.ok[k])
            continue;
        /* Sense head-local (+x right, +y up, -z fwd) -> world direction -> ped object space relative to H_obj. */
        float rel_w[3], aim_w[3];
        for (int c = 0; c < 3; c++)
        {
            rel_w[c] = sa.c[k][0] * cam_frame[c] + (-sa.c[k][2]) * cam_frame[4 + c] + sa.c[k][1] * cam_frame[8 + c];
            const float *ad = k == 1 ? sa.aim_dir : (sa.two_handed ? sa.aim_dir : sa.hf[0]);
            aim_w[c] = ad[0] * cam_frame[c] + (-ad[2]) * cam_frame[4 + c] + ad[1] * cam_frame[8 + c];
        }
        float w_obj[3], aim_obj[3];
        for (int r = 0; r < 3; r++)
        {
            w_obj[r] = H_obj[r] + rel_w[0] * mp[r * 4] + rel_w[1] * mp[r * 4 + 1] + rel_w[2] * mp[r * 4 + 2];
            aim_obj[r] = aim_w[0] * mp[r * 4] + aim_w[1] * mp[r * 4 + 1] + aim_w[2] * mp[r * 4 + 2];
        }
        if (ik_norm3(aim_obj) < 1e-4f)
            continue;
        dbg_tgt[k][0] = w_obj[0], dbg_tgt[k][1] = w_obj[1], dbg_tgt[k][2] = w_obj[2];
        if (ik_solve_arm(k, local, obj, b2s, par, m_bones, n_slots, w_obj, aim_obj))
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
            ik_wpn_delta &wd = g_ik_wpn_ring[wn & 1u];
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
static uint64_t g_ik_obj_orig01 = 0, g_ik_obj_orig23 = 0;
static volatile uint32_t g_ik_busy = 0;

static inline void ik_maybe_apply_entity(void *entity)
{
    if (!g_vr_ik_on || !entity)
        return;
    const uintptr_t ped = (uintptr_t)*(const volatile uint64_t *)(uintptr_t)(GAME_BASE + VR_VA_PLAYER_PED);
    if ((uintptr_t)entity != ped || !ik_heap(ped))
        return;
    __atomic_fetch_add(&g_vr_ik_ped_hits, 1u, __ATOMIC_RELAXED);
    if (__atomic_exchange_n(&g_ik_busy, 1u, __ATOMIC_ACQUIRE) == 0u)
    {
        ik_apply_ped(ped);
        __atomic_store_n(&g_ik_busy, 0u, __ATOMIC_RELEASE);
    }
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
static uint64_t ik_obj_dh_wrap(ik_ped_dh_fn orig, void *self, void *entity, uint64_t frame_id, void *ctx, uint64_t a5,
                               uint64_t a6)
{
    float *patched_mtx = nullptr;
    float saved_mtx[16];
    if (g_vr_ik_on && g_vr_ik_active && entity && (*(const volatile uint8_t *)((uintptr_t)entity + 0x30u) == 4u))
    {
        const uint32_t wn = __atomic_load_n(&g_ik_wpn_seq, __ATOMIC_ACQUIRE);
        if (wn)
        {
            const ik_wpn_delta wd = g_ik_wpn_ring[wn & 1u];
            if (wd.ts && TSC_NS(wd.ts, tsc()) < 80000000ull)
            {
                const uintptr_t oskel = ik_entity_skeleton((uintptr_t)entity);
                const uintptr_t smtx = oskel ? (uintptr_t)*(const volatile uint64_t *)(oskel + 0x08u) : 0;
                const uintptr_t cands[2] = {ik_heap(smtx) ? smtx : 0, (uintptr_t)entity + 0x40u};
                for (int c = 0; c < 2; c++)
                {
                    if (!cands[c])
                        continue;
                    float m[16];
                    for (int i = 0; i < 16; i++)
                        m[i] = ((const volatile float *)cands[c])[i];
                    const float dx = m[12] - wd.old_pos[0], dy = m[13] - wd.old_pos[1], dz = m[14] - wd.old_pos[2];
                    const float d2 = dx * dx + dy * dy + dz * dz;
                    if (isfinite(d2) && d2 < 0.0625f /* 25 cm */)
                    {
                        memcpy(saved_mtx, m, sizeof(saved_mtx));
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
                        patched_mtx = (float *)cands[c];
                        memcpy(patched_mtx, nm, sizeof(nm));
                        const uint64_t wh = __atomic_fetch_add(&g_vr_ik_wpn_hits, 1u, __ATOMIC_RELAXED);
                        if (wh == 0u)
                            flog(VR_LOG, "ik: weapon attached obj=%#llx smtx=%d dist=%.3f\n",
                                 (unsigned long long)(uintptr_t)entity, (int)(c == 0), (double)sqrtf(d2));
                        break;
                    }
                }
            }
        }
    }
    const uint64_t r = orig(self, entity, frame_id, ctx, a5, a6);
    if (patched_mtx)
        memcpy(patched_mtx, saved_mtx, sizeof(saved_mtx));
    return r;
}

static uint64_t ik_obj_dh01_hook(void *self, void *entity, uint64_t frame_id, void *ctx, uint64_t a5, uint64_t a6)
{
    return ik_obj_dh_wrap((ik_ped_dh_fn)(uintptr_t)g_ik_obj_orig01, self, entity, frame_id, ctx, a5, a6);
}
static uint64_t ik_obj_dh23_hook(void *self, void *entity, uint64_t frame_id, void *ctx, uint64_t a5, uint64_t a6)
{
    return ik_obj_dh_wrap((ik_ped_dh_fn)(uintptr_t)g_ik_obj_orig23, self, entity, frame_id, ctx, a5, a6);
}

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
    const bool o0 = ik_patch_vslot(IK_VA_OBJ_DH0_SLOT, IK_VA_OBJ_DH01_ORIG, (uint64_t)(uintptr_t)&ik_obj_dh01_hook,
                                   &g_ik_obj_orig01);
    const bool o1 = ik_patch_vslot(IK_VA_OBJ_DH1_SLOT, IK_VA_OBJ_DH01_ORIG, (uint64_t)(uintptr_t)&ik_obj_dh01_hook,
                                   &g_ik_obj_orig01);
    const bool o2 = ik_patch_vslot(IK_VA_OBJ_DH2_SLOT, IK_VA_OBJ_DH23_ORIG, (uint64_t)(uintptr_t)&ik_obj_dh23_hook,
                                   &g_ik_obj_orig23);
    const bool o3 = ik_patch_vslot(IK_VA_OBJ_DH3_SLOT, IK_VA_OBJ_DH23_ORIG, (uint64_t)(uintptr_t)&ik_obj_dh23_hook,
                                   &g_ik_obj_orig23);
    flog(VR_LOG, "ik: DrawHandlers hooked (ped=%d/%d obj=%d%d%d%d)\n",
         (int)p1, (int)p2, (int)o0, (int)o1, (int)o2, (int)o3);
}
