/* ik.inc: Phase 3 - Real 3D Game Arms & Weapon Skeleton IK for EU PPSA01547 (RAGE 9 crSkeleton).
 *
 * Drives GTA VI's animated 3D player arms, hands, fingers, and weapon attachment bones (PH_R_Hand / PH_L_Hand)
 * directly from PS VR2 Sense 6DoF poses using an analytical 2-bone IK solver on the flat crSkeleton pose buffer.
 *
 * Hooked cleanly via .data.rel.ro vtable slot of CPedDrawHandler::UpdateDrawData (entity_type == 3, EU PPSA01547):
 *   - Primary CPedDrawHandler vtable 0x0a2a92e0 slot +2 (0x0a2a92f0 -> 0x06282b80)
 *   - Variant CPedDrawHandler vtable 0x0a2a94c0 slot +2 (0x0a2a94d0 -> 0x010b2230)
 * Applying IK immediately before CPedDrawHandler copies crSkeleton->object[] to the GPU skinning palette
 * (0x062859a0 / 0x010b4020) guarantees the animated pose cannot be overwritten before draw submission.
 *
 * Enabled by default on foot in first person whenever Sense controllers are tracked.
 * Optional flags:
 *   /data/vivr/ps5-fg-vr-ik-off          disable Skeleton IK (live, or menu: More head & ride -> Sense 3D arms)
 *   /data/vivr/ps5-fg-sense-spheres-off  hide placeholder blue/orange Sense spheres while IK is active
 */
#define VR_IK_OFF_FLAG VIVR_DIR "ps5-fg-vr-ik-off"

/* Disassembly-verified EU PPSA01547 ECS table (0x00010610), CPedDrawHandler vtables & crSkeleton bone hashes */
#define IK_VA_ECS_TABLE     (GAME_BASE + 0x0e68be20ull)
#define IK_VA_FIND_BONE     (GAME_BASE + 0x015ed4b0ull) /* crSkeleton::ConvertBoneIdToIndex (leaf, read-only) */
#define IK_VA_PED_DH_SLOT   (GAME_BASE + 0x0a2a92f0ull) /* CPedDrawHandler vtable 0x0a2a92e0 slot +2 */
#define IK_VA_PED_DH_ORIG   (GAME_BASE + 0x06282b80ull) /* CPedDrawHandler::UpdateDrawData */
#define IK_VA_PED_DH2_SLOT  (GAME_BASE + 0x0a2a94d0ull) /* Variant CPedDrawHandler vtable 0x0a2a94c0 slot +2 */
#define IK_VA_PED_DH2_ORIG  (GAME_BASE + 0x010b2230ull) /* Variant CPedDrawHandler::UpdateDrawData */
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
#define IK_MAX_DESC        64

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
    int32_t desc[2][IK_MAX_DESC];
    int n_desc[2];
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

/* Ped -> crSkeleton* lookup (disassembly of 0x00010610 + 0x015eeaa1). */
static uintptr_t ik_ped_skeleton(uintptr_t ped)
{
    if (!ik_heap(ped))
        return 0;
    if ((*(const volatile uint8_t *)(ped + 0x30u) & 0xfeu) != 2u)
        return 0;
    const uint32_t handle = *(const volatile uint32_t *)(ped + 0x9cu);
    const uint32_t bucket = (handle >> 17) & 0x1fu;
    const uintptr_t entry = IK_VA_ECS_TABLE + (uintptr_t)bucket * 0x238u;
    const uint32_t stride = *(const volatile uint32_t *)(entry + 0x14u);
    const uint8_t comp = *(const volatile uint8_t *)(entry + 0x61u);
    if (!stride || comp == 0xffu)
        return 0;
    const uintptr_t slots = (uintptr_t)*(const volatile uint64_t *)(entry + 0x20u);
    const uintptr_t pools = (uintptr_t)*(const volatile uint64_t *)(entry + 0x30u);
    if (!ik_heap(slots) || !ik_heap(pools))
        return 0;
    const uint32_t sidx = (handle & 0x1ffffu) * stride + comp;
    const uint16_t slot = *(const volatile uint16_t *)(slots + (uintptr_t)sidx * 2u);
    if (slot == 0xffffu)
        return 0;
    const uintptr_t pbase = (uintptr_t)*(const volatile uint64_t *)(pools + (uintptr_t)comp * 16u);
    const uint64_t psize = *(const volatile uint64_t *)(pools + (uintptr_t)comp * 16u + 8u);
    if (!ik_heap(pbase) || !psize || psize > 0x10000u)
        return 0;
    const uintptr_t rec = pbase + (uintptr_t)slot * psize;
    uintptr_t holder = (uintptr_t)*(const volatile uint64_t *)(rec + 0x18u);
    if (!ik_heap(holder))
        return 0;
    const uintptr_t sub = (uintptr_t)*(const volatile uint64_t *)(holder + 0x160u);
    if (ik_heap(sub))
    {
        const uintptr_t sub_h = (uintptr_t)*(const volatile uint64_t *)(sub + 0x100u);
        if (ik_heap(sub_h))
            holder = sub_h;
    }
    const uintptr_t skel = (uintptr_t)*(const volatile uint64_t *)(holder + 0x190u);
    return ik_heap(skel) ? skel : 0;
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

static bool ik_is_descendant(const int16_t *parent_idx, uint32_t m_bones, int32_t bone, int32_t anc)
{
    int32_t cur = bone;
    for (int depth = 0; depth < 32 && cur >= 0 && (uint32_t)cur < m_bones; depth++)
    {
        cur = (int32_t)parent_idx[cur];
        if (cur == anc)
            return true;
    }
    return false;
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
    for (int k = 0; k < 2; k++)
    {
        if (g_ik_c.h[k] < 0)
            continue;
        for (uint32_t b = 0; b < m_bones && g_ik_c.n_desc[k] < IK_MAX_DESC; b++)
        {
            if ((int32_t)b == g_ik_c.h[k])
                continue;
            if (ik_is_descendant(parent_idx, m_bones, (int32_t)b, g_ik_c.h[k]))
                g_ik_c.desc[k][g_ik_c.n_desc[k]++] = (int32_t)b;
        }
        /* Explicitly include PH_*_Hand if attached directly to forearm instead of hand. */
        if (g_ik_c.ph[k] >= 0 && g_ik_c.ph[k] != g_ik_c.h[k] && g_ik_c.n_desc[k] < IK_MAX_DESC)
        {
            bool seen = false;
            for (int i = 0; i < g_ik_c.n_desc[k]; i++)
                if (g_ik_c.desc[k][i] == g_ik_c.ph[k])
                    seen = true;
            if (!seen)
                g_ik_c.desc[k][g_ik_c.n_desc[k]++] = g_ik_c.ph[k];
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
    flog(VR_LOG,
         "ik: bound ped=%#llx skel=%#llx nsubs=%d M=%u N=%u L(%d,%d,%d,ph=%d,d=%d,hid=%d%d%d%d) "
         "R(%d,%d,%d,ph=%d,d=%d,hid=%d%d%d%d)\n",
         (unsigned long long)ped, (unsigned long long)skel, (int)nsubs, m_bones, n_slots,
         g_ik_c.ua[0], g_ik_c.fa[0], g_ik_c.h[0], g_ik_c.ph[0], g_ik_c.n_desc[0],
         hbit(g_ik_c.ua[0]), hbit(g_ik_c.fa[0]), hbit(g_ik_c.h[0]), hbit(g_ik_c.ph[0]),
         g_ik_c.ua[1], g_ik_c.fa[1], g_ik_c.h[1], g_ik_c.ph[1], g_ik_c.n_desc[1],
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
                         uint32_t m_bones, uint32_t n_slots, const float w_tgt[3], const float aim_obj[3],
                         const float cam_fwd_obj[3])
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
    const float d_max = (L1 + L2) * 0.995f;
    const float d = raw_d < d_min ? d_min : (raw_d > d_max ? d_max : raw_d);

    /* Anatomical pole vector in ped object space (+X right, +Y forward, +Z up): elbows out, back, down. */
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

    float q_hand_old[4], q_hand_old_inv[4], q_aim[4], q_hand_new[4], dq[4];
    memcpy(q_hand_old, obj[sh].quat, 16);
    ik_qnorm(q_hand_old);
    ik_qswing(cam_fwd_obj, aim_obj, q_aim);
    ik_qmul(q_aim, q_hand_old, q_hand_new);
    ik_qnorm(q_hand_new);
    if (!isfinite(E_new[0]) || !isfinite(E_new[1]) || !isfinite(E_new[2]) ||
        !isfinite(W_new[0]) || !isfinite(W_new[1]) || !isfinite(W_new[2]) ||
        !isfinite(q_hand_new[0]) || !isfinite(q_hand_new[3]))
        return false;

    ik_qmul(q_ua_d, obj[sua].quat, tmp);
    ik_qnorm(tmp);
    memcpy(obj[sua].quat, tmp, 16);

    ik_qmul(q_fa_d, obj[sfa].quat, tmp);
    ik_qnorm(tmp);
    memcpy(obj[sfa].quat, tmp, 16);
    obj[sfa].pos[0] = E_new[0], obj[sfa].pos[1] = E_new[1], obj[sfa].pos[2] = E_new[2];

    memcpy(obj[sh].quat, q_hand_new, 16);
    obj[sh].pos[0] = W_new[0], obj[sh].pos[1] = W_new[1], obj[sh].pos[2] = W_new[2];

    ik_qconj(q_hand_old, q_hand_old_inv);
    ik_qmul(q_hand_new, q_hand_old_inv, dq);
    ik_qnorm(dq);

    /* Rigidly move all fingers, palm & PH_*_Hand weapon bones with the hand. */
    for (int i = 0; i < g_ik_c.n_desc[side]; i++)
    {
        const int32_t cb = g_ik_c.desc[side][i];
        if (cb < 0 || (uint32_t)cb >= m_bones)
            continue;
        const int16_t cs = b2s[cb];
        if (cs < 0 || (uint32_t)cs >= n_slots)
            continue;
        const float rel[3] = {obj[cs].pos[0] - W0[0], obj[cs].pos[1] - W0[1], obj[cs].pos[2] - W0[2]};
        float rrel[3];
        ik_qrot(dq, rel, rrel);
        obj[cs].pos[0] = W_new[0] + rrel[0];
        obj[cs].pos[1] = W_new[1] + rrel[1];
        obj[cs].pos[2] = W_new[2] + rrel[2];
        ik_qmul(dq, obj[cs].quat, tmp);
        ik_qnorm(tmp);
        memcpy(obj[cs].quat, tmp, 16);
    }

    ik_sync_local(local, obj, b2s, par, m_bones, n_slots, bua);
    ik_sync_local(local, obj, b2s, par, m_bones, n_slots, bfa);
    ik_sync_local(local, obj, b2s, par, m_bones, n_slots, bh);
    for (int i = 0; i < g_ik_c.n_desc[side]; i++)
        ik_sync_local(local, obj, b2s, par, m_bones, n_slots, g_ik_c.desc[side][i]);
    static bool s_logged_len[2] = {false, false};
    if (!s_logged_len[side])
    {
        s_logged_len[side] = true;
        flog(VR_LOG, "ik: arm %c L1=%.3f L2=%.3f d=%.3f desc=%d\n",
             side ? 'R' : 'L', (double)L1, (double)L2, (double)d, g_ik_c.n_desc[side]);
    }
    return true;
}

struct ik_cam_snap
{
    float frame[16];
    float base_fwd[3];
    uint64_t ts;
};

static ik_cam_snap g_ik_cam_ring[2] = {};
static uint32_t g_ik_cam_seq = 0;

static bool ik_read_ped_mtx(uintptr_t ped, uintptr_t skel, const float *cam_frame, float mp[16], bool *used_smtx)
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
        if (isfinite(dx) && isfinite(dy) && isfinite(dz) && dx * dx + dy * dy + dz * dz <= 9.0f)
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
 * Filters out reflection/secondary cameras (> 3 m from player ped) so they never clobber the player camera snapshot. */
static void ik_cam_publish(const float *cam_frame, const float *base_fwd)
{
    if (!cam_frame || !g_vr_ik_on || !g_vr_view_fp)
        return;
    const uintptr_t ped = (uintptr_t)*(const volatile uint64_t *)(uintptr_t)(GAME_BASE + VR_VA_PLAYER_PED);
    if (!ik_heap(ped))
        return;
    const uintptr_t skel = ik_ped_skeleton(ped);
    float mp_chk[16];
    if (!ik_read_ped_mtx(ped, skel, cam_frame, mp_chk, nullptr))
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

    /* Prefer unpacked crSkeleton parent Mat34V ([skel + 0x08], read directly by CPedDrawHandler at 0x06282c68),
     * falling back to ped + 0x40 if needed; requires <= 3 m from the published player head camera. */
    float mp[16];
    bool used_smtx = false;
    const float *const cam_frame = cam.frame;
    if (!ik_read_ped_mtx(ped, skel, cam_frame, mp, &used_smtx))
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
    /* Transform unturned game-camera baseline forward into ped object space. */
    const float *const bf = cam.base_fwd;
    float cam_fwd_obj[3];
    for (int r = 0; r < 3; r++)
        cam_fwd_obj[r] = bf[0] * mp[r * 4] + bf[1] * mp[r * 4 + 1] + bf[2] * mp[r * 4 + 2];
    if (ik_norm3(cam_fwd_obj) < 1e-4f)
        return;

    bool any = false;
    float dbg_tgt[2][3] = {}, dbg_w[2][3] = {};
    for (int k = 0; k < 2; k++)
    {
        s_last_ok[k] = false;
        if (!sa.ok[k])
            continue;
        /* Sense head-local (+x right, +y up, -z fwd) -> world -> ped object space. */
        float pw[3], aim_w[3];
        for (int c = 0; c < 3; c++)
        {
            pw[c] = cam_frame[12 + c] + sa.c[k][0] * cam_frame[c] + (-sa.c[k][2]) * cam_frame[4 + c] +
                    sa.c[k][1] * cam_frame[8 + c];
            const float *ad = k == 1 ? sa.aim_dir : (sa.two_handed ? sa.aim_dir : sa.hf[0]);
            aim_w[c] = ad[0] * cam_frame[c] + (-ad[2]) * cam_frame[4 + c] + ad[1] * cam_frame[8 + c];
        }
        float w_obj[3], aim_obj[3];
        const float rel[3] = {pw[0] - mp[12], pw[1] - mp[13], pw[2] - mp[14]};
        for (int r = 0; r < 3; r++)
        {
            w_obj[r] = rel[0] * mp[r * 4] + rel[1] * mp[r * 4 + 1] + rel[2] * mp[r * 4 + 2];
            aim_obj[r] = aim_w[0] * mp[r * 4] + aim_w[1] * mp[r * 4 + 1] + aim_w[2] * mp[r * 4 + 2];
        }
        if (ik_norm3(aim_obj) < 1e-4f)
            continue;
        dbg_tgt[k][0] = w_obj[0], dbg_tgt[k][1] = w_obj[1], dbg_tgt[k][2] = w_obj[2];
        if (ik_solve_arm(k, local, obj, b2s, par, m_bones, n_slots, w_obj, aim_obj, cam_fwd_obj))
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
        static bool s_logged_first = false;
        if (!s_logged_first)
        {
            s_logged_first = true;
            flog(VR_LOG,
                 "ik: first CPedDrawHandler frame applied (L=%d R=%d, two_handed=%d, smtx=%d, "
                 "cam_rel=(%.2f,%.2f,%.2f), R_tgt=(%.2f,%.2f,%.2f) -> R_w=(%.2f,%.2f,%.2f))\n",
                 (int)s_last_ok[0], (int)s_last_ok[1], (int)sa.two_handed, (int)used_smtx,
                 (double)cdx, (double)cdy, (double)cdz,
                 (double)dbg_tgt[1][0], (double)dbg_tgt[1][1], (double)dbg_tgt[1][2],
                 (double)dbg_w[1][0], (double)dbg_w[1][1], (double)dbg_w[1][2]);
        }
        s_last_ms = now_ms;
        g_vr_ik_applied++;
    }
    g_vr_ik_active = any;
}

static uint64_t g_ik_dh_orig = 0;
static uint64_t g_ik_dh2_orig = 0;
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

/* Installs the CPedDrawHandler::UpdateDrawData .data.rel.ro vtable hooks once per session (zero code patching). */
static void ik_hook_install(void)
{
    static bool s_tried = false;
    if (s_tried)
        return;
    s_tried = true;
    const uint64_t cur1 = *(const volatile uint64_t *)(uintptr_t)IK_VA_PED_DH_SLOT;
    const uint64_t cur2 = *(const volatile uint64_t *)(uintptr_t)IK_VA_PED_DH2_SLOT;
    const bool ok1 = (cur1 == IK_VA_PED_DH_ORIG);
    const bool ok2 = (cur2 == IK_VA_PED_DH2_ORIG);
    if (!ok1 && !ok2)
    {
        flog(VR_LOG, "ik: CPedDrawHandler vtable mismatch (slot1=%#llx exp=%#llx, slot2=%#llx exp=%#llx) - hook skipped\n",
             (unsigned long long)cur1, (unsigned long long)IK_VA_PED_DH_ORIG,
             (unsigned long long)cur2, (unsigned long long)IK_VA_PED_DH2_ORIG);
        return;
    }
    const uint64_t page1 = IK_VA_PED_DH_SLOT & ~0x3fffull;
    const uint64_t page2 = IK_VA_PED_DH2_SLOT & ~0x3fffull;
    if (mprotect((void *)(uintptr_t)page1, 0x4000, 0x3 /* PROT_READ|PROT_WRITE */) != 0)
    {
        flog(VR_LOG, "ik: mprotect RW refused for CPedDrawHandler vtable page %#llx\n", (unsigned long long)page1);
        return;
    }
    if (page2 != page1 && ok2)
        (void)mprotect((void *)(uintptr_t)page2, 0x4000, 0x3);
    if (ok1)
    {
        g_ik_dh_orig = cur1;
        __atomic_store_n((volatile uint64_t *)(uintptr_t)IK_VA_PED_DH_SLOT, (uint64_t)(uintptr_t)&ik_ped_dh_hook,
                         __ATOMIC_RELEASE);
    }
    if (ok2)
    {
        g_ik_dh2_orig = cur2;
        __atomic_store_n((volatile uint64_t *)(uintptr_t)IK_VA_PED_DH2_SLOT, (uint64_t)(uintptr_t)&ik_ped_dh2_hook,
                         __ATOMIC_RELEASE);
    }
    const int rc1 = mprotect((void *)(uintptr_t)page1, 0x4000, 0x1 /* PROT_READ: RELRO back */);
    if (page2 != page1 && ok2)
        (void)mprotect((void *)(uintptr_t)page2, 0x4000, 0x1);
    flog(VR_LOG, "ik: CPedDrawHandler hooked (primary=%d variant=%d relro_rc=%d)\n", (int)ok1, (int)ok2, rc1);
}
