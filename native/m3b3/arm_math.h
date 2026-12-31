/* arm_math.h: the arithmetic of the VR arms (ik.inc) and nothing else - no game memory, no globals - so the host test
 * (tests/arm_math_test.cpp) runs the very code the console does. Quaternions are xyzw; object space is the ped's
 * (+x right, +y forward, +z up, metres). */
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

struct ik_xform
{
    float quat[4];  /* xyzw */
    float pos[4];   /* xyz, pad */
    float scale[4]; /* xyz, pad */
};
static_assert(sizeof(ik_xform) == 48, "RAGE 9 TransformV is 48 bytes");

static inline float ik_dot3(const float a[3], const float b[3])
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
static inline void ik_cross3(const float a[3], const float b[3], float o[3])
{
    const float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
    o[0] = x, o[1] = y, o[2] = z;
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
    const float x = v[0] + q[3] * tx + (q[1] * tz - q[2] * ty);
    const float y = v[1] + q[3] * ty + (q[2] * tx - q[0] * tz);
    const float z = v[2] + q[3] * tz + (q[0] * ty - q[1] * tx);
    o[0] = x, o[1] = y, o[2] = z;
}
/* v turned by q's inverse: a world direction into q's own axes */
static inline void ik_qrot_inv(const float q[4], const float v[3], float o[3])
{
    float c[4];
    ik_qconj(q, c);
    ik_qrot(c, v, o);
}
/* Shortest-arc rotation quaternion taking unit vector a to unit vector b (handles near-antiparallel safely). */
static inline void ik_qswing(const float a[3], const float b[3], float q[4])
{
    const float d = ik_dot3(a, b);
    if (d < -0.9999f)
    {
        float axis[3] = {1.0f, 0.0f, 0.0f};
        float tmp[3];
        ik_cross3(a, axis, tmp);
        if (ik_norm3(tmp) < 1e-3f)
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
/* the unit quaternion of a rotation whose columns (the images of x, y, z) are mp[0..2], mp[4..6], mp[8..10] */
static inline void ik_mat_to_quat(const float mp[16], float q[4])
{
    const float m00 = mp[0], m10 = mp[1], m20 = mp[2];
    const float m01 = mp[4], m11 = mp[5], m21 = mp[6];
    const float m02 = mp[8], m12 = mp[9], m22 = mp[10];
    const float tr = m00 + m11 + m22;
    if (tr > 0.0f)
    {
        const float s = sqrtf(tr + 1.0f) * 2.0f;
        q[3] = 0.25f * s, q[0] = (m21 - m12) / s, q[1] = (m02 - m20) / s, q[2] = (m10 - m01) / s;
    }
    else if (m00 > m11 && m00 > m22)
    {
        const float s = sqrtf(1.0f + m00 - m11 - m22) * 2.0f;
        q[3] = (m21 - m12) / s, q[0] = 0.25f * s, q[1] = (m01 + m10) / s, q[2] = (m02 + m20) / s;
    }
    else if (m11 > m22)
    {
        const float s = sqrtf(1.0f + m11 - m00 - m22) * 2.0f;
        q[3] = (m02 - m20) / s, q[0] = (m01 + m10) / s, q[1] = 0.25f * s, q[2] = (m12 + m21) / s;
    }
    else
    {
        const float s = sqrtf(1.0f + m22 - m00 - m11) * 2.0f;
        q[3] = (m10 - m01) / s, q[0] = (m02 + m20) / s, q[1] = (m12 + m21) / s, q[2] = 0.25f * s;
    }
    ik_qnorm(q);
}
/* the rotation taking the pair (f0, d0) onto (f1, d1): f0 lands on f1 exactly, d0 as near d1 as that leaves. False when
 * either pair is (nearly) parallel */
static inline bool ik_pair_quat(const float f0[3], const float d0[3], const float f1[3], const float d1[3], float q[4])
{
    float b[2][3][3];
    const float *const f[2] = {f0, f1}, *const d[2] = {d0, d1};
    for (int s = 0; s < 2; s++)
    {
        memcpy(b[s][0], f[s], 12);
        if (ik_norm3(b[s][0]) < 1e-5f)
            return false;
        const float p = ik_dot3(b[s][0], d[s]);
        for (int i = 0; i < 3; i++)
            b[s][1][i] = d[s][i] - p * b[s][0][i];
        if (ik_norm3(b[s][1]) < 1e-3f)
            return false;
        ik_cross3(b[s][0], b[s][1], b[s][2]);
    }
    float m[16] = {}; /* sum over the axes of b1 b0^T, by columns */
    for (int c = 0; c < 3; c++)
        for (int r = 0; r < 3; r++)
            m[c * 4 + r] = b[1][0][r] * b[0][0][c] + b[1][1][r] * b[0][1][c] + b[1][2][r] * b[0][2][c];
    ik_mat_to_quat(m, q);
    return true;
}
/* a hand's own axes, in its bone's space, from where its knuckles are: `fing` from the wrist to the middle knuckle,
 * `down` from the index knuckle to the little finger's, square to it. Read off the skeleton instead of assumed, so the
 * bone's axis convention and the left hand's mirroring do not matter. False when the points make no hand */
static inline bool ik_hand_axes(const float hq[4], const float hp[3], const float index[3], const float middle[3],
                                const float pinky[3], float fing[3], float down[3])
{
    float f[3], d[3];
    for (int i = 0; i < 3; i++)
        f[i] = middle[i] - hp[i], d[i] = pinky[i] - index[i];
    const float lf = ik_norm3(f);
    if (!(lf > 0.03f && lf < 0.20f))
        return false;
    const float p = ik_dot3(f, d);
    for (int i = 0; i < 3; i++)
        d[i] -= p * f[i];
    const float ld = ik_norm3(d);
    if (!(ld > 0.015f && ld < 0.15f))
        return false;
    ik_qrot_inv(hq, f, fing);
    ik_qrot_inv(hq, d, down);
    return true;
}
/* A finger's bones as a hand closes (2026-12-30): the way bone j of finger f (0 thumb .. 4 little) points, in the space of
 * the hand's axes: `along` the fingers, `down` to the little finger's side, `palm` out of the palm. curl 0 open .. 1 shut.
 * Angles from the back of the hand, a grown hand's: 6 / 16 / 21 degrees open, 80 / 182 / 236 shut */
static inline void ik_finger_way(int f, int j, float curl, const float along[3], const float down[3], const float palm[3], float o[3])
{
    const float c = curl < 0.0f ? 0.0f : curl > 1.0f ? 1.0f : curl;
    float a, d, p;
    if (f == 0)
    { /* the thumb: beside the hand when open, across the shut fingers when closed */
        static const float OPEN[3][3] = {{0.72f, -0.62f, 0.30f}, {0.86f, -0.46f, 0.22f}, {0.92f, -0.34f, 0.18f}},
                           SHUT[3][3] = {{0.70f, -0.30f, 0.65f}, {0.66f, 0.30f, 0.69f}, {0.40f, 0.78f, 0.48f}};
        const int k = j > 2 ? 2 : j;
        a = OPEN[k][0] + c * (SHUT[k][0] - OPEN[k][0]);
        d = OPEN[k][1] + c * (SHUT[k][1] - OPEN[k][1]);
        p = OPEN[k][2] + c * (SHUT[k][2] - OPEN[k][2]);
    }
    else
    {
        static const float AT0[3] = {6.0f, 16.0f, 21.0f}, AT1[3] = {80.0f, 182.0f, 236.0f};
        static const float SPREAD[5] = {0.0f, -0.07f, 0.0f, 0.06f, 0.13f};
        const int k = j > 2 ? 2 : j;
        const float t = (AT0[k] + c * (AT1[k] - AT0[k])) * 0.0174532925f;
        a = cosf(t), p = sinf(t), d = SPREAD[f] * (1.0f - c);
    }
    for (int i = 0; i < 3; i++)
        o[i] = a * along[i] + d * down[i] + p * palm[i];
    ik_norm3(o);
}
/* of a held object's three world axes (rows of m, unit), the one along `want` (hand space, unit), signed, in the hand's
 * space: a gun's barrel along the fingers' axis, its top along the thumb's side. False when none is within min_dot */
static inline bool ik_object_axis(const float m[16], const float hand_w[4], const float want[3], float min_dot, float o[3])
{
    float best = min_dot;
    bool any = false;
    for (int a = 0; a < 3; a++)
    {
        float r[3] = {m[a * 4], m[a * 4 + 1], m[a * 4 + 2]}, l[3];
        if (!(ik_norm3(r) > 0.5f))
            continue;
        ik_qrot_inv(hand_w, r, l);
        const float d = ik_dot3(l, want);
        if (fabsf(d) > best)
        {
            best = fabsf(d);
            for (int i = 0; i < 3; i++)
                o[i] = d < 0.0f ? -l[i] : l[i];
            any = true;
        }
    }
    return any;
}

#define IK_ELBOW_PICK 6.0f  /* how sharply the more natural elbow wins */
#define IK_ELBOW_RATE 3.5f  /* radians a second round the shoulder - wrist line */
#define IK_CLAV_REACH 0.12f /* m: how far the shoulder follows a hand past the arm's length */

struct ik_arm_pose
{
    float s[3], e[3], w[3];        /* shoulder, elbow, wrist */
    float q_ua[4], q_fa[4], q_h[4]; /* upper arm, forearm, hand */
    float roll, bend;               /* out: the hand's turn about the forearm, for the bones along it, and off it; radians */
};
/* The arm from the animated pose `in` to one whose wrist is at `tgt` with the hand turned as q_hand (side 0 left, 1
 * right). Bone lengths are kept. The elbow is a hinge: both bones turn with the plane the arm bends in (each swung by
 * itself, until 2026-12-30, they had a twist between them that wrung the skin there). Of the places round the shoulder -
 * wrist line it can take, it goes where the wrist bends and rolls least, not above the shoulder, and out and down when
 * that says little: a fixed side bent the wrist up to 118 degrees with the hands near the face. The places are averaged
 * by how natural each is, so the elbow glides. A target past the arm's length first takes the shoulder up to
 * IK_CLAV_REACH along, as a real one goes; past that the hand stops. `held` (3 floats, zero at first) keeps the elbow's
 * side from call to call: it swings to a new one at IK_ELBOW_RATE at most, dt seconds on. False: `out` untouched */
struct ik_elbow
{ /* one place of the elbow, and what it asks of the wrist */
    float u1[3], u2[3], s1[4], s2[4], carried[4], sw[4], roll, bend;
};
static inline bool ik_elbow_at(const ik_arm_pose &in, const float d1[3], const float d2[3], const float n0[3],
                               const float dir[3], const float bend[3], float L1, float L2, float d, const float q_hand[4],
                               ik_elbow *r)
{
    const float ca = fmaxf(-1.0f, fminf(1.0f, (L1 * L1 + d * d - L2 * L2) / (2.0f * L1 * d)));
    const float sa = sqrtf(fmaxf(0.0f, 1.0f - ca * ca));
    for (int i = 0; i < 3; i++)
    {
        r->u1[i] = ca * dir[i] + sa * bend[i];
        r->u2[i] = d * dir[i] - L1 * r->u1[i];
    }
    ik_norm3(r->u2);
    float n1[3];
    ik_cross3(bend, dir, n1);
    if (!ik_pair_quat(d1, n0, r->u1, n1, r->s1) || !ik_pair_quat(d2, n0, r->u2, n1, r->s2))
        return false;
    /* the hand's turn past what the forearm gives it: a roll about the forearm, then a bend at the wrist */
    float ci[4], rel[4], ti[4];
    ik_qmul(r->s2, in.q_h, r->carried);
    ik_qconj(r->carried, ci);
    ik_qmul(q_hand, ci, rel);
    ik_qnorm(rel);
    r->roll = 2.0f * atan2f(ik_dot3(rel, r->u2), rel[3]);
    if (r->roll > 3.14159265f)
        r->roll -= 6.2831853f;
    else if (r->roll < -3.14159265f)
        r->roll += 6.2831853f;
    const float hr = 0.5f * r->roll, sn = sinf(hr);
    const float tw[4] = {r->u2[0] * sn, r->u2[1] * sn, r->u2[2] * sn, cosf(hr)};
    ik_qconj(tw, ti);
    ik_qmul(rel, ti, r->sw);
    if (r->sw[3] < 0.0f)
        for (float &v : r->sw)
            v = -v;
    r->bend = 2.0f * atan2f(sqrtf(ik_dot3(r->sw, r->sw)), r->sw[3]);
    return true;
}
/* a shoulder's place led to `at`, never there at once: the game's stance changes from one frame to the next, and with the
 * hand still the whole forearm jumped 8 cm in the picture, near the eyes (console video 2026-12-31) - the pictures made
 * between two such frames show two arms. Both in axes that do not turn with the ped; dt in seconds */
#define IK_SHOULDER_TAU 0.12f  /* s */
#define IK_SHOULDER_RATE 0.60f /* m/s at most */
static inline void ik_shoulder_follow(float held[3], const float at[3], float dt)
{
    float v[3] = {at[0] - held[0], at[1] - held[1], at[2] - held[2]};
    const float n = ik_norm3(v), go = fminf(n * (1.0f - expf(-dt / IK_SHOULDER_TAU)), IK_SHOULDER_RATE * dt);
    for (int i = 0; i < 3; i++)
        held[i] += v[i] * go;
}
static inline bool ik_arm_solve(const ik_arm_pose &in, int side, const float tgt[3], const float q_hand[4], ik_arm_pose *out,
                                float *held = nullptr, float dt = 0.0f, const float *shift = nullptr)
{
    /* shift: where the shoulder goes before anything else (ik.inc: the player's own, when the game's stance twists its) */
    const float S[3] = {in.s[0] + (shift ? shift[0] : 0.0f), in.s[1] + (shift ? shift[1] : 0.0f), in.s[2] + (shift ? shift[2] : 0.0f)};
    for (int i = 0; i < 3; i++)
        if (!isfinite(tgt[i]) || !isfinite(in.s[i]) || !isfinite(in.e[i]) || !isfinite(in.w[i]))
            return false;
    float d1[3], d2[3];
    for (int i = 0; i < 3; i++)
        d1[i] = in.e[i] - in.s[i], d2[i] = in.w[i] - in.e[i];
    const float L1 = ik_norm3(d1), L2 = ik_norm3(d2);
    if (!(L1 >= 0.12f && L1 <= 0.55f && L2 >= 0.12f && L2 <= 0.55f))
        return false;
    ik_arm_pose o = in;
    memcpy(o.s, S, 12);
    float dir[3] = {tgt[0] - S[0], tgt[1] - S[1], tgt[2] - S[2]};
    float raw = ik_norm3(dir);
    if (raw < 1e-3f)
        return false;
    const float d_min = fabsf(L1 - L2) + 0.02f, d_max = (L1 + L2) * 0.992f;
    if (raw > d_max)
    {
        const float mv = fminf(raw - d_max, IK_CLAV_REACH);
        for (int i = 0; i < 3; i++)
            o.s[i] += dir[i] * mv;
        raw -= mv;
    }
    const float d = fmaxf(d_min, fminf(d_max, raw));
    const float pole[3] = {side ? 0.51f : -0.51f, -0.40f, -0.76f};
    float n0[3];
    ik_cross3(d1, d2, n0);
    if (ik_norm3(n0) < 0.08f)
    { /* animated straight: the plane it would bend in */
        float d0[3] = {in.w[0] - in.s[0], in.w[1] - in.s[1], in.w[2] - in.s[2]};
        ik_norm3(d0);
        ik_cross3(pole, d0, n0);
        ik_norm3(n0);
    }
    /* two axes square to the shoulder - wrist line, the first toward the pole */
    const float pd = ik_dot3(pole, dir);
    float bx[3] = {pole[0] - pd * dir[0], pole[1] - pd * dir[1], pole[2] - pd * dir[2]}, by[3];
    if (ik_norm3(bx) < 1e-3f)
    { /* the hand straight along the pole: any side will do, outwards is a person's */
        const float out_x[3] = {side ? 1.0f : -1.0f, 0.0f, 0.0f};
        const float px = ik_dot3(out_x, dir);
        for (int i = 0; i < 3; i++)
            bx[i] = out_x[i] - px * dir[i];
        ik_norm3(bx);
    }
    ik_cross3(dir, bx, by);
    float cost[24], best = 1e9f, bend[3] = {};
    ik_elbow el;
    for (int k = 0; k < 24; k++)
    {
        const float a = (float)k * 0.26179939f, c = cosf(a), s = sinf(a);
        const float b[3] = {bx[0] * c + by[0] * s, bx[1] * c + by[1] * s, bx[2] * c + by[2] * s};
        cost[k] = 1e9f;
        if (!ik_elbow_at(in, d1, d2, n0, dir, b, L1, L2, d, q_hand, &el))
            continue;
        const float up = fmaxf(0.0f, el.u1[2]);
        cost[k] = el.bend * el.bend / 1.2f + el.roll * el.roll / 3.0f + 3.0f * up * up + 0.35f * (1.0f - c);
        best = fminf(best, cost[k]);
    }
    if (best > 1e8f)
        return false;
    for (int k = 0; k < 24; k++)
    {
        const float a = (float)k * 0.26179939f, w = expf(-IK_ELBOW_PICK * (cost[k] - best));
        for (int i = 0; i < 3; i++)
            bend[i] += w * (bx[i] * cosf(a) + by[i] * sinf(a));
    }
    if (ik_norm3(bend) < 1e-3f)
        memcpy(bend, bx, sizeof(bend));
    if (held)
    {
        const float hd = ik_dot3(held, dir);
        float h[3] = {held[0] - hd * dir[0], held[1] - hd * dir[1], held[2] - hd * dir[2]}, hx[3];
        if (ik_norm3(h) > 0.1f)
        {
            ik_cross3(dir, h, hx);
            const float most = IK_ELBOW_RATE * dt, a = atan2f(ik_dot3(bend, hx), ik_dot3(bend, h));
            const float t = fmaxf(-most, fminf(most, a)), ct = cosf(t), st = sinf(t);
            for (int i = 0; i < 3; i++)
                bend[i] = h[i] * ct + hx[i] * st;
        }
        memcpy(held, bend, 12);
    }
    if (!ik_elbow_at(in, d1, d2, n0, dir, bend, L1, L2, d, q_hand, &el))
        return false;
    for (int i = 0; i < 3; i++)
    {
        o.e[i] = o.s[i] + L1 * el.u1[i];
        o.w[i] = o.s[i] + d * dir[i];
    }
    ik_qmul(el.s1, in.q_ua, o.q_ua);
    ik_qnorm(o.q_ua);
    ik_qmul(el.s2, in.q_fa, o.q_fa);
    ik_qnorm(o.q_fa);
    /* the bones along the forearm share the roll (ik_solve_arm). The hand itself is never held back: it is where the
     * player's is, and turned as it (limits at the wrist took the barrel up to 13 degrees off the ray, 2026-12-30) */
    o.roll = el.roll;
    o.bend = el.bend;
    memcpy(o.q_h, q_hand, 16);
    ik_qnorm(o.q_h);
    const float *const chk[2] = {o.q_fa, o.q_h};
    for (const float *c : chk)
        for (int i = 0; i < 4; i++)
            if (!isfinite(c[i]))
                return false;
    *out = o;
    return true;
}
