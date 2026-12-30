# Credits

REAL VR mod for GTA VI is a derived work. It builds on, and took references from, these projects and people:

- **[thenayr/vivr](https://github.com/thenayr/vivr)** — the original VIVR (VR for VI) project, PS VR2 stereo pipeline, head tracking, eye-tracked foveation, Sense / HOTAS / G29 support, and in-headset menu.

- **[Swordpdf/ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg)** — the base: frame generation, the loader, the menu,
  FSR3 and LSFG support, by Swordpdf and the ps5-mvfg contributors. From its pull requests: native 13.60 support
  ([#26](https://github.com/Swordpdf/ps5-mvfg/pull/26)), the command-buffer probe that found the game's UI layer
  ([#138](https://github.com/Swordpdf/ps5-mvfg/pull/138), idarius), live render-size switching
  ([#157](https://github.com/Swordpdf/ps5-mvfg/pull/157), ljk1291) and PSSR at 35 %
  ([#164](https://github.com/Swordpdf/ps5-mvfg/pull/164), bsk193).
- **HLA-PSVR2 and Ghost-VR** by theghostonline (GPL-3.0) — how to drive the PS VR2 from a game.
- **[ZiZc3/VI-Patch](https://github.com/ZiZc3/VI-Patch)** — first person and its field of view, no vignette, no depth
  of field, no motion blur, skip intro, and the render resolution patches with HSgod.
- **[HSgod/ps5-fpsunlocker-gta6](https://github.com/HSgod/ps5-fpsunlocker-gta6)** (GPL-3.0) — the GPU headroom,
  volumetrics, BVH and sun shadow map sites.
- **Game patch authors:** Criminal and Raul (the PS5 preset with PSSR), OverkillLabs3 (no dark edges), NBT, EizoVoid
  and leomars32012-cyber (PSSR 35 %). Per-patch credit is in [patches/PPSA38500.xml](../patches/PPSA38500.xml).
- **[Kuroosh/vice-mod-menu-ps5](https://github.com/Kuroosh/vice-mod-menu-ps5)** — the vehicle spawner and player
  addresses.
- **[voidgrain/vice-suite](https://github.com/voidgrain/vice-suite)** — the engine calls behind Fly like Superman.
- **Leonida Menu** — a reference for the game's vehicle controls.
- **[shadPS4](https://github.com/shadps4-emu/shadPS4)** — the PS4 / PS5 pad data structures for the wheel and flight
  stick.
- **[diegobarbosaa/OmniPad-PS5](https://github.com/diegobarbosaa/OmniPad-PS5)** — talking to USB devices on 13.60, used
  for the wheel's force feedback.
- **[AMD FidelityFX SDK](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK)** (MIT) — FSR 3.1, optical flow
  and RCAS sharpening.
- **[ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk)** and
  **[elfldr](https://github.com/ps5-payload-dev/elfldr)** — the payload toolchain and loader.
- **[Pharaoh2k/ps5debug-NG](https://github.com/Pharaoh2k/ps5debug-NG)** — live memory reads during research.
- **SQLite** (public domain) — in `vr-enable.elf`.

Lossless Scaling's `Lossless.dll` is not included; the TV's optional LSFG generator needs your own copy (Lossless
Scaling 3.2.2.0) in `/data/vivr/ps5-lsfg/`.
