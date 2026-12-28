/* EU PPSA01547 (01.003.001) fingerprint - generated from local decrypted eboot.bin & live-verified 2026-12-28 */
#pragma once
static const struct { uint32_t va, len; } FP_REGIONS[] = {
    {0x8ec78d0, 0x10}, /* RegisterBuffers2 PLT stub (m2inj's hook, live-verified) */
    {0x8ec7960, 0x10}, /* SubmitFlip PLT stub (live-verified) */
    {0x8ec7548, 0x8},  /* PSSR availability check PLT stub, last 8 bytes */
    {0x8ec64d0, 0x800}, /* PLT stub table head */
    {0x8891400, 0x400}, /* videoout/SetFlipRate init */
    {0x61f4800, 0x300}, /* PSSR resolver region */
};
#define FP_HASH 0xce211ca95cfe7cf4ull
#define FP_CAVE_VA 0x8eca000u
#define FP_CAVE_LEN 0x2000u /* must read as one repeated byte */
#define FP_PSSR_VA 0x8ec7540u
#define FP_PSSR_ORIG_HEAD 0x07680147f41225ffull /* first 8 bytes, little-endian: jmp [GOT]; push */
#define FP_PSSR_OFF_HEAD 0x07680147f4c3c031ull /* xor eax,eax; ret over its first 3 bytes */
#define FP_PSSR_FLAG_VA 0xe003cd0u /* cached answer of the stub (1 = PSSR), cleared to 0 */
static const uint32_t FP_TILEHEAP_SITES[] = {0x806e3b, 0xc41dd8, 0xc42009, 0x63b8558, 0x66c1db2, 0x83f7794, 0x83f7b84, 0x84b84b4, 0x8a6d8cc, 0x8a6df48}; /* movabs imm64 = 0x185c00000 */
static const unsigned long long FP_REGION_FNV[] = {0xd19daa0cd2b6a234ull, 0xb732a449e3df24f3ull, 0xd27854c77216179cull, 0x4d217c735da2226dull, 0xae6fe20486fb4bf7ull, 0xa8819ecee36a39bcull};
