import struct, sys

E, OUT = sys.argv[1], sys.argv[2]
data = open(E, "rb").read()
BASE = 0x400000  # patch address = ELF vaddr + 0x400000

# Parse PT_LOAD segments from EU PPSA01547 eboot.bin
e_phoff = struct.unpack_from("<Q", data, 0x20)[0]
e_phentsize, e_phnum = struct.unpack_from("<HH", data, 0x36)
SEGS = []
for i in range(e_phnum):
    pt, pf, off, va, pa, fsz, msz, al = struct.unpack_from("<IIQQQQQQ", data, e_phoff + i * e_phentsize)
    if pt == 1:
        SEGS.append((va, off, fsz, msz, pf))
TEXT_END = SEGS[0][2]  # 0x8ec92cc
RO_START = SEGS[1][0]  # 0x8ecc000


def orig(addr, n):
    va = addr - BASE
    if TEXT_END <= va and va + n <= RO_START:
        return bytes(n)  # zero-filled text padding before .rodata
    for s_va, s_off, s_fsz, _, _ in SEGS:
        if s_va <= va and va + n <= s_va + s_fsz:
            return data[s_off + (va - s_va) : s_off + (va - s_va) + n]
    raise SystemExit(f"{addr:#x} (va {va:#x}) not file-backed")


def rel(at_va, ins_len, target_va):
    return struct.pack("<i", target_va - (at_va + ins_len)).hex()


# ---- Frame rate & flip rate (EU PPSA01547 01.003.001) ----
fps = [
    (0x0409e2a1 + BASE, "c5fa1105373da606", "9090909090909090"),
    (0x03d1dda6 + BASE, "c5fa11053242de06", "9090909090909090"),
    (0x0ab01fe0 + BASE, "8988083d", "3ec3ae39"),
]


def flip(rate):
    r = f"{rate:02x}000000"
    return [
        (0x04358240 + BASE, "89de4531f683ee01410f42f6", "be" + r + "4531f6" + "90909090"),
        (0x08491658 + BASE, "89de4531f683ee01410f42f6", "be" + r + "4531f6" + "90909090"),
        (0x084970d1 + BASE, "4489f64531ff83ee01410f42f7", "be" + r + "4531ff" + "9090909090"),
    ]


# ---- PSSR off & Pro mode ----
pssr_off = [(0x08ec7540 + BASE, "ff2512", "31c0c3")]
pro_mode = [(0x061f4a3a + BASE, "800b10", "0f1f00")]

# ---- PSSR live scale (35 / 40 / 45 / 52 / 60 %) ----
PSSR_SITE, PSSR_CONT, PSSR_STUB = 0x061f56e5, 0x061f5727, 0x08ec9a40
PSSR_WANT, PSSR_APPLIED, PSSR_IN_RESET = 0x0e6e2f60, 0x0e6e2f64, 0x0e2da3c1


def pssr_scale(scale):
    S = PSSR_STUB
    stub = (
        "803d" + rel(S, 7, PSSR_IN_RESET) + "00"      # cmp byte [in_reset], 0
        + "7410"                                       # je .use
        + "8b05" + rel(S + 9, 6, PSSR_WANT)            # mov eax, [wanted]
        + "85c0" + "7406"                              # test eax, eax; jz .use
        + "8905" + rel(S + 19, 6, PSSR_APPLIED)        # mov [applied], eax
        + "8b05" + rel(S + 25, 6, PSSR_APPLIED)        # .use: mov eax, [applied]
        + "85c0" + "7505"                              # test eax, eax; jnz .ok
        + "b8" + struct.pack("<f", scale).hex()        # mov eax, <launch scale>
        + "c5f96ec0"                                   # .ok: vmovd xmm0, eax
        + "e9" + rel(S + 44, 5, PSSR_CONT)             # jmp PSSR_CONT
    )
    assert len(stub) == 49 * 2
    return [
        (PSSR_SITE + BASE, "4181f870080000751a81f9", "e9" + rel(PSSR_SITE, 5, S) + "90" * 6),
        (PSSR_STUB + BASE, "00" * 49, stub),
    ]


# ---- Heat haze live switch ----
HAZE_SITE, HAZE_STUB, HAZE_OFF = 0x061b6eb0, 0x08ec9a80, 0x0e6e2f5c


def heat_haze_live():
    S = HAZE_STUB
    stub = (
        "803d" + rel(S, 7, HAZE_OFF) + "00"           # cmp byte [haze_off], 0
        + "750a"                                       # jne .off
        + "c5fa104f64"                                 # vmovss xmm1, [rdi + 0x64]
        + "e9" + rel(S + 14, 5, HAZE_SITE + 5)         # jmp back
        + "31c0c3"                                     # .off: xor eax, eax; ret
    )
    assert len(stub) == 22 * 2
    return [
        (HAZE_SITE + BASE, "c5fa104f64", "e9" + rel(HAZE_SITE, 5, S)),
        (HAZE_STUB + BASE, "00" * 22, stub),
    ]


# ---- PSSR jitter (128 phases) & texture LOD bias ----
pssr_jitter = [
    (0x061f5538 + BASE, "1f", "7f"),
    (0x061f5e1d + BASE, "1f", "7f"),
]
pssr_lodbias = [
    (0x061f4e79 + BASE, "c5fa58054f4a9e03", "0f1f840000000000"),
    (0x061f663e + BASE, "c5fa58058a329e03", "0f1f840000000000"),
]

# ---- PS5 preset with PSSR kept (all 22 non-PSSR readers of cached Pro byte 0xe003cd0 -> .rodata zero 0x09a087e6) ----
PRO_BYTE_VA = 0x0e003cd0
RO_ZERO16_VA = 0x09a087e6
RO_ONE16_VA = 0x09bdd370
RO_FIVE_VA = 0x091da9ae
assert orig(RO_ZERO16_VA + BASE, 16) == b"\x00" * 16
assert orig(RO_ONE16_VA + BASE, 16) == struct.pack("<4f", 1.0, 1.0, 1.0, 1.0)
assert orig(RO_FIVE_VA + BASE, 4) == struct.pack("<f", 5.0)

# (disp_va, next_ip_offset_from_disp_va): 5 for cmp byte [rip+disp], imm8; 4 for mov/movzx/xor
ps5_preset_sites = [
    (0x00f9b98a, 4),  # mov cl, [0xe003cd0]
    (0x01a65733, 4),  # xor al, [0xe003cd0]
    (0x0343d004, 5),  # cmp byte [0xe003cd0], 0
    (0x03c977bb, 5),  # cmp byte [0xe003cd0], 0
    (0x03d1ba9d, 4),  # movzx eax, byte [0xe003cd0] (graphics tier: or eax, 2; ret)
    (0x03d1bd90, 4),  # mov al, [0xe003cd0]
    (0x040706a2, 4),  # movzx eax, byte [0xe003cd0]
    (0x043596fd, 4),  # mov r15b, [0xe003cd0]
    (0x0445195d, 4),  # movzx eax, byte [0xe003cd0]
    (0x044530a0, 4),  # movzx eax, byte [0xe003cd0]
    (0x0633d30c, 5),  # cmp byte [0xe003cd0], 1
    (0x06e71037, 5),  # cmp byte [0xe003cd0], 0
    (0x083a09b3, 5),  # cmp byte [0xe003cd0], 0
    (0x083a09d0, 5),  # cmp byte [0xe003cd0], 1
    (0x083a0a90, 5),  # cmp byte [0xe003cd0], 0
    (0x083a0aad, 5),  # cmp byte [0xe003cd0], 0
    (0x083a2435, 5),  # cmp byte [0xe003cd0], 0
    (0x083a2452, 5),  # cmp byte [0xe003cd0], 1
    (0x083a2516, 5),  # cmp byte [0xe003cd0], 0
    (0x083a2533, 5),  # cmp byte [0xe003cd0], 0
    (0x0849182b, 5),  # cmp byte [0xe003cd0], 1
    (0x08adb778, 4),  # movzx eax, byte [0xe003cd0]
]
assert len(ps5_preset_sites) == 22
ps5_preset = [
    (dva + BASE, rel(dva, nxt, PRO_BYTE_VA), rel(dva, nxt, RO_ZERO16_VA))
    for dva, nxt in ps5_preset_sites
]

# ---- GPU memory -1 GiB (all 10 sites of 0x185c00000) ----
arena_sites = [
    0x00806e3b, 0x00c41dd8, 0x00c42009, 0x063b8558, 0x066c1db2,
    0x083f7794, 0x083f7b84, 0x084b84b4, 0x08a6d8cc, 0x08a6df48,
]
arena_minus_1g = [(a + BASE, "0000c08501000000", "0000c04501000000") for a in arena_sites]

# ---- Motion blur off & full off ----
motion_blur_off = [
    (0x03f53ac2 + BASE, "8a8028050000", "30c090909090"),
    (0x063d20f6 + BASE, "8a8028050000", "30c090909090"),
]
motion_blur_full_off = [
    (0x037cbf45 + BASE, "e8e6180000", "c5f857c090"),
    (0x037cc088 + BASE, "e8a3170000", "c5f857c090"),
]

# ---- Skip intro logos ----
skip_intro = [
    (0x0432c793 + BASE, "cccccccccccccccccc", "c7470801000000eb0f"),
    (0x0432c7a0 + BASE, "e94be8ffffcccccccccccccccccccccc", "817f04a45f0e057502ebe8e940e8ffff"),
]

# ---- Draw distance (LOD scale) ----
def lod(scale):
    # 0x03d1ddfa: vmovss xmm0, [rbx+0xce8]; vmovss [0xd6b2348], xmm0
    # patched: mov eax, imm32 (5); vmovd xmm0, eax (4); mov [0xd6b2348], eax (6); nop (1) = 16 B
    return [
        (
            0x03d1ddfa + BASE,
            "c5fa1083e80c0000c5fa11053e459909",
            "b8" + struct.pack("<f", scale).hex() + "c5f96ec08905" + rel(0x03d1ddfa + 9, 6, 0x0d6b2348) + "90",
        )
    ]


# ---- Ray-traced sun shadows, sun map, BVH ----
def rt_sun_tier(t):
    i = struct.pack("<I", t).hex()
    return [
        (0x02eab661 + BASE, "448bb134010000", "41be" + i + "90"),
        (0x02eaba66 + BASE, "83bb3401000000", "4885e40f1f4000" if t else "4839e40f1f4000"),
        (0x02eacaa4 + BASE, "8bb334010000", "be" + i + "90"),
        (0x02eacabb + BASE, "8bb334010000", "be" + i + "90"),
        (0x02ead4e2 + BASE, "448b8844050000", "41b9" + i + "90"),
        (0x040b8957 + BASE, "418b8534010000", "b8" + i + "6690"),
    ]


def sun_map(q):
    return (0x03d1e2d8 + BASE, "8b83640c0000", "b8" + struct.pack("<I", q).hex() + "90")


def bvh(q):
    return [(0x03d1e310 + BASE, "8b83bc0c0000", "b8" + struct.pack("<I", q).hex() + "90")]


rt_sun = rt_sun_tier(1)
rt_sun_pro = rt_sun_tier(2) + [sun_map(0)]
rt_sun_none = rt_sun_tier(0) + [sun_map(2)]

# ---- First person FOV (VR 70) + ADS / scope wrapper ----
FOV_FUNC = 0x009782b0
FOV_CALL = 0x045d6116
CAM_ENTRY = 0x04a83f70
FOV_GLOBAL = 0x0d742800
FOV_GLOBAL_10 = 0x0d742810
FP_CTRL_PTR = 0x0e6e2f48
FOV_FP = 0x0e6e2f68
FOV_AIM = 0x0e6e2f6c
FOV_ZOOM = 0x0e6e2f70
FOV_UNZOOMED = 0x0e6e2f74
FOV0 = 0x08ec9800
FOV1 = 0x08ec9900
FOV2 = 0x08ec9940


def build_fov_vr70():
    # FOV0 (208 B): EU PPSA01547 VR first-person FOV with live floor at [FOV_FP] (default 100.0 deg)
    p = FOV0
    c = ""
    c += "4883ec08"                                # +0x00: sub rsp, 8
    c += "e8" + rel(p + 0x04, 5, FOV_FUNC)         # +0x04: call 0x9782b0
    c += "4883c408"                                # +0x09: add rsp, 8
    c += "488b05" + rel(p + 0x0d, 7, FP_CTRL_PTR)  # +0x0d: mov rax, [FP_CTRL_PTR]
    c += "4885c0"                                  # +0x14: test rax, rax
    c += "0f849b000000"                            # +0x17: je +0x9b (-> +0xb8)
    c += "83b89800000002"                          # +0x1d: cmp dword [rax+0x98], 2
    c += "0f858e000000"                            # +0x24: jne +0x8e (-> +0xb8)
    c += "b809eda53f"                              # +0x2a: mov eax, 1.2963f
    c += "c5f96ec0"                                # +0x2f: vmovd xmm0, eax
    c += "c5fa5905" + rel(p + 0x33, 8, FOV_GLOBAL) # +0x33: vmulss xmm0, xmm0, [FOV]
    c += "c5fa100d" + rel(p + 0x3b, 8, FOV_GLOBAL_10) # +0x3b: vmovss xmm1, [FOV+0x10]
    c += "b8cdcc4c3e" + "c5f96ed0" + "c5f25cca"    # +0x43..+0x4f: xmm1 -= 0.2f
    c += "b84fec443f" + "c5f96ed0" + "c5f259ca"    # +0x50..+0x5c: xmm1 *= 0.76923f
    c += "c5e857d2" + "c5f25fca"                   # +0x5d..+0x64: xmm1 = max(xmm1, 0)
    c += "b80000803f" + "c5f96ed0" + "c5f25dca"    # +0x65..+0x71: xmm1 = min(xmm1, 1)
    c += "b820869442" + "c5f96ed0" + "c5f259ca"    # +0x72..+0x7e: xmm1 *= 74.262f
    c += "c5fa5fc1"                                # +0x7f: vmaxss xmm0, xmm0, xmm1
    c += "8b05" + rel(p + 0x83, 6, FOV_FP)         # +0x83: mov eax, dword [FOV_FP]
    c += "85c0"                                    # +0x89: test eax, eax
    c += "7505"                                    # +0x8b: jnz +5 (-> +0x92)
    c += "b80000c842"                              # +0x8d: mov eax, 100.0f (fallback before module loads)
    c += "c5f96ed0"                                # +0x92: vmovd xmm2, eax
    c += "c5fa5fd2"                                # +0x96: vmaxss xmm2, xmm0, xmm2
    c += "c5fa1115" + rel(p + 0x9a, 8, FOV_UNZOOMED) # +0x9a: vmovss [FOV_UNZOOMED], xmm2
    c += "833d" + rel(p + 0xa2, 7, FOV_ZOOM) + "00"  # +0xa2: cmp dword [FOV_ZOOM], 0
    assert len(c) == 0xa9 * 2
    c += "7504"                                    # +0xa9: jne +4 (-> +0xaf)
    c += "c5f828c2"                                # +0xab: vmovaps xmm0, xmm2
    c += "c5fa1105" + rel(p + 0xaf, 8, FOV_GLOBAL) # +0xaf: vmovss [FOV], xmm0
    c += "c3"                                      # +0xb7: ret
    assert len(c) == 0xb8 * 2
    c += "c705" + rel(p + 0xb8, 10, FOV_UNZOOMED) + "00000000"  # +0xb8: mov dword [FOV_UNZOOMED], 0
    c += "c3"                                      # +0xc2: ret
    c += "90" * 13                                 # +0xc3..+0xcf: pad to 208 B (clear of FOV1 @ 0x8ec9900)
    assert len(c) == 208 * 2

    # FOV1 (18 B): camera func entry hook
    c1 = (
        "48893d" + rel(FOV1, 7, FP_CTRL_PTR)       # mov [FP_CTRL_PTR], rdi
        + "554889e54157"                           # push rbp; mov rbp, rsp; push r15
        + "e9" + rel(FOV1 + 13, 5, CAM_ENTRY + 6)  # jmp CAM_ENTRY + 6
    )
    assert len(c1) == 18 * 2

    # FOV2 (74 B): wrapper called from FOV_CALL
    w = FOV2
    c2 = (
        "4883ec08"                                 # +0x00: sub rsp, 8
        + "e8" + rel(w + 0x04, 5, FOV_FUNC)        # +0x04: call 0x9782b0
        + "4883c408"                               # +0x09: add rsp, 8
        + "c5fa100d" + rel(w + 0x0d, 8, FOV_AIM)   # +0x0d: vmovss xmm1, [FOV_AIM]
        + "c5e857d2"                               # +0x15: vxorps xmm2, xmm2, xmm2
        + "c5f82fca"                               # +0x19: vcomiss xmm1, xmm2
        + "7626"                                   # +0x1d: jbe +0x26 (-> +0x45)
        + "b800007041"                             # +0x1f: mov eax, 15.0f (scope threshold)
        + "c5f96ed0"                               # +0x24: vmovd xmm2, eax
        + "c5f82f15" + rel(w + 0x28, 8, FOV_GLOBAL)# +0x28: vcomiss xmm2, [FOV]
        + "7712"                                   # +0x30: ja +0x12 (-> +0x44: ret, keep scope)
        + "c5f82f0d" + rel(w + 0x32, 8, FOV_GLOBAL)# +0x32: vcomiss xmm1, [FOV]
        + "7608"                                   # +0x3a: jbe +0x08 (-> +0x44: ret)
        + "c5fa110d" + rel(w + 0x3c, 8, FOV_GLOBAL)# +0x3c: vmovss [FOV], xmm1
        + "c3"                                     # +0x44: ret
        + "e9" + rel(w + 0x45, 5, FOV0 + 0x0d)     # +0x45: jmp FOV0 + 0x0d
    )
    assert len(c2) == 74 * 2

    return [
        (FOV0 + BASE, "00" * 208, c),
        (FOV1 + BASE, "00" * 18, c1),
        (FOV2 + BASE, "00" * 74, c2),
        (FOV_CALL + BASE, "e895213afc", "e8" + rel(FOV_CALL, 5, FOV2)),
        (CAM_ENTRY + BASE, "554889e54157", "e9" + rel(CAM_ENTRY, 5, FOV1) + "90"),
    ]


fov_vr70 = build_fov_vr70()

# ---- Render resolution (TAA2U::Update) ----
def render(scale):
    s = struct.pack("<f", scale).hex()
    return [
        (
            0x061f98e0 + BASE,
            "c4e27918051b099e03c5f8138790000000c3cccccc",
            "c78790000000" + s + "c78794000000" + s + "c3",
        )
    ]


# ---- VR Clear Picture & Exposure ----
vignette_off = [
    (0x009730cd + BASE, "0f84e5040000", "909090909090"),  # skip SPOTMETER_aiming
    (0x009730f4 + BASE, "0f8463020000", "909090909090"),  # skip SPOTMETER_fast
]
stealth_expo_off = [
    (0x009730dc + BASE, "0f888d0f0000", "909090909090"),  # skip SPOTMETER_stealth
]
dark_edges_off = [
    (0x063cd689 + BASE, "c5f810054f842e07", "c5f81005" + rel(0x063cd689, 8, RO_ONE16_VA)),
    (0x063cd6a4 + BASE, "c5fa100550842e07", "c5fa1005" + rel(0x063cd6a4, 8, RO_ZERO16_VA)),
    (0x063cd6b2 + BASE, "c5f8c60545842e074c", "c5f8c605" + rel(0x063cd6b2, 9, RO_ZERO16_VA) + "4c"),
    (0x063cd76e + BASE, "c5fa1005de832e07", "c5fa1005" + rel(0x063cd76e, 8, RO_ZERO16_VA)),
    (0x063cd77c + BASE, "c5f8c605d3832e074c", "c5f8c605" + rel(0x063cd77c, 9, RO_ZERO16_VA) + "4c"),
]
exposure_fast = [
    (0x063cb691 + BASE, "c5fa10051ba62e07", "c5fa1005" + rel(0x063cb691, 8, RO_FIVE_VA)),
]

# ---- No camera-cut blink (AnimPostFX::Play 0x11407c0, hash 0xb3bb5c45) ----
BLINK_SITE, BLINK_STUB = 0x011407c0, 0x08ec9a00
blink_off = [
    (BLINK_SITE + BASE, "554889e54157", "e9" + rel(BLINK_SITE, 5, BLINK_STUB) + "90"),
    (
        BLINK_STUB + BASE,
        "00" * 20,
        "81ff455cbbb3740b554889e54157e9" + rel(BLINK_STUB + 14, 5, BLINK_SITE + 6) + "c3",
    ),
]

# ---- GPU Headroom ----
volumetrics_low = [
    (0x03d1e06c + BASE, "8b83a80d0000", "31c090909090"),
    (0x03d1e078 + BASE, "8b83a40d0000", "31c090909090"),
]
rt_shadows_off = [
    (0x02238f88 + BASE, "8a884d050000", "b10090909090"),
    (0x02eaba7d + BASE, "8a8b3c010000", "b10090909090"),
    (0x03d1e211 + BASE, "8b8068050000", "31c090909090"),
]
bvh_low = [(0x03d1e310 + BASE, "8b83bc0c0000", "31c090909090")]
shadows_1280 = [(0x03d1e2d8 + BASE, "8b83640c0000", "b80100000090")]
reflections_half = [(0x03d1ddc4 + BASE, "83bb880c000000", "39c09090909090")]

variants = [
    ("fps-unlock", "60 FPS", fps),
    ("fps-full", "Full refresh (60 Hz: 60 cap, 120 Hz: uncapped)", fps + flip(0)),
    ("pssr-off", "PSSR off (frame generation on backports that keep PSSR)", pssr_off),
    ("gpumem", "GPU memory -1 GiB (base PS5 frame generation)", arena_minus_1g),
    ("noblur", "Motion blur off (cleaner generated frames)", motion_blur_off),
    ("fps-40", "Locked 40 FPS (120 Hz)", fps + flip(2)),
    ("skipintro", "Skip intro logos", skip_intro),
    ("pro-mode", "PSSR off, Pro mode kept (frame generation)", pro_mode),
    ("lod-75", "Draw distance 75%", lod(0.75)),
    ("lod-50", "Draw distance 50%", lod(0.50)),
    ("rt-sun", "Ray-traced sun shadows (PS5 Pro look)", rt_sun),
    ("rt-sun-pro", "VR Pro: ray-traced sun shadows, Pro tier", rt_sun_pro),
    ("rt-sun-off", "VR Pro: no ray-traced sun shadows", rt_sun_none),
    ("bvh-pro", "VR Pro: BVH quality 3", bvh(3)),
    ("bvh-base", "VR Pro: BVH quality 2", bvh(2)),
    ("fp-fov-vr", "First person FOV (VR 70)", fov_vr70),
    ("res-1368", "Render 1368p", render(1368.0 / 2160.0)),
    ("res-1344", "Render 1344p", render(1344.0 / 2160.0)),
    ("res-1296", "Render 1296p", render(0.6)),
    ("res-1116", "Render 1116p", render(1116.0 / 2160.0)),
    ("res-1080", "Render 1080p", render(0.5)),
    ("res-720", "Render 720p", render(1.0 / 3.0)),
    ("vignette-off", "No vignette", vignette_off),
    ("darkedges-off", "No dark edges", dark_edges_off),
    ("exposure-fast", "Fast exposure adaptation", exposure_fast),
    ("stealth-expo-off", "No stealth exposure", stealth_expo_off),
    ("noblur-full", "No motion blur (full)", motion_blur_full_off),
    ("blink-off", "No camera-cut blink", blink_off),
    ("vol-low", "Low volumetrics", volumetrics_low),
    ("rtshadows-off", "No RT shadows", rt_shadows_off),
    ("bvh-low", "Low BVH", bvh_low),
    ("shadows-1280", "Shadow maps 1280", shadows_1280),
    ("reflections-half", "Reflections half size", reflections_half),
    ("pssr-35", "PSSR 35 % (PSSR kept)", pssr_scale(0.35)),
    ("pssr-40", "PSSR 40 % (PSSR kept)", pssr_scale(0.40)),
    ("pssr-45", "PSSR 45 % (PSSR kept)", pssr_scale(0.45)),
    ("pssr-52", "PSSR 52 % (PSSR kept)", pssr_scale(0.51666671)),
    ("pssr-60", "PSSR 60 % (PSSR kept)", pssr_scale(0.6)),
    ("pssr-jitter", "PSSR jitter 128 phases", pssr_jitter),
    ("pssr-lodbias", "PSSR texture bias off", pssr_lodbias),
    ("ps5-preset", "PS5 preset with PSSR", ps5_preset),
    ("haze-live", "Heat haze switch (VR menu)", heat_haze_live()),
]

ok = True
total_sites = 0
for pid, name, lines in variants:
    for addr, o, n in lines:
        total_sites += 1
        got = orig(addr, len(o) // 2).hex()
        if got != o or len(o) != len(n):
            ok = False
            print(f"MISMATCH {pid} ({name}) {addr:#x}: eboot={got} expected={o} new={n}")
if not ok:
    sys.exit(1)
print(f"VERIFIED: all {len(variants)} EU PPSA01547 patches ({total_sites} sites) match eboot.bin 100%!")

# Verify caves have zero overlaps
caves = []
for pid, name, lines in variants:
    for addr, o, n in lines:
        va = addr - BASE
        if TEXT_END <= va < RO_START:
            caves.append((va, va + len(o) // 2, pid))
# Exclude mutually exclusive pssr-NN from overlap check against each other
seen_non_pssr = []
for a, b, pid in sorted(caves):
    if pid.startswith("pssr-") and pid != "pssr-45":
        continue
    for pa, pb, ppid in seen_non_pssr:
        assert b <= pa or a >= pb, f"CAVE OVERLAP: {pid} [{a:#x}..{b:#x}] vs {ppid} [{pa:#x}..{pb:#x}]"
    seen_non_pssr.append((a, b, pid))
print("CAVE CHECK OK:", [(pid, hex(a), hex(b)) for a, b, pid in seen_non_pssr])

# Optional disassembly sanity check of all generated stubs
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
md = Cs(CS_ARCH_X86, CS_MODE_64)
for pid in ("fp-fov-vr", "pssr-45", "haze-live", "blink-off"):
    lines = next(l for p, _, l in variants if p == pid)
    print(f"\n--- Disasm check: {pid} ---")
    for addr, o, n in lines:
        va = addr - BASE
        if TEXT_END <= va < RO_START:
            raw = bytes.fromhex(n)
            dec = list(md.disasm(raw, va))
            tot = sum(i.size for i in dec)
            assert tot == len(raw), f"DISASM LEN MISMATCH in {pid} @ {va:#x}: {tot} != {len(raw)}"
            print(f"  cave {va:#x} ({len(raw)} B): {len(dec)} insns decoded cleanly")

if OUT != "-":
    x = ['<?xml version="1.0" encoding="utf-8"?>', "<Patch>", "  <TitleID>", "    <ID>PPSA01547</ID>", "  </TitleID>"]
    for pid, name, lines in variants:
        x.append(f'  <Metadata Title="the game" Name="{name}" Author="vivr-eu" PatchVer="1.0" AppVer="01.003.001" AppElf="eboot.bin">')
        x.append("    <PatchList>")
        for addr, o, n in lines:
            x.append(f'      <Line Type="bytes" Address="{addr:#010x}" Value="{n}" />')
        x += ["    </PatchList>", "  </Metadata>"]
    x.append("</Patch>")
    open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(x) + "\n")
    print("wrote", OUT)

if len(sys.argv) > 3:
    def carr(h):
        return ", ".join(f"0x{h[i:i + 2]}" for i in range(0, len(h), 2))
    h = [
        "/* generated by patches/make_xml_eu.py - EU PPSA01547 (app 01.003.001), 100% byte-verified against eboot.bin.",
        " * Each site holds the exact original EU bytes that must match before writing (native/one/patches.inc). */",
        "#pragma once",
        "#include <stdint.h>",
        "struct gp_line { uint32_t addr; uint32_t len; const uint8_t *orig, *patch; }; /* addr: eboot base 0x400000 */",
        "struct gp_patch { const char *id, *name; uint32_t nlines; const struct gp_line *lines; };",
    ]
    for pi, (pid, name, lines) in enumerate(variants):
        for li, (addr, o, n) in enumerate(lines):
            h.append(f"static const uint8_t gp_o{pi}_{li}[] = {{{carr(o)}}};")
            h.append(f"static const uint8_t gp_n{pi}_{li}[] = {{{carr(n)}}};")
        h.append(f"static const struct gp_line gp_l{pi}[] = {{")
        for li, (addr, o, n) in enumerate(lines):
            h.append(f"    {{{addr:#010x}, {len(o) // 2}, gp_o{pi}_{li}, gp_n{pi}_{li}}},")
        h.append("};")
    h.append("static const struct gp_patch GP_PATCHES[] = {")
    for pi, (pid, name, lines) in enumerate(variants):
        h.append(f'    {{"{pid}", "{name}", {len(lines)}, gp_l{pi}}},')
    h += ["};", f"#define GP_COUNT {len(variants)}"]
    open(sys.argv[3], "w", encoding="utf-8", newline="\n").write("\n".join(h) + "\n")
    print("wrote", sys.argv[3])
