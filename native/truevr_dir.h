#pragma once
/* Every file this project keeps on the console (settings switches, logs, presets, the module image, Lossless.dll,
 * the patch lists) lives in this one folder, under the names it had in /data before (the owner, 2026-12-04: nothing
 * of ours in /data's root). Paths are written as TRUEVR_DIR "ps5-fg-vr-foveate". The launcher and the loader create
 * the folder at their start (truevr_dirs.inc); nothing in /data's root is moved. Other tools' folders stay where those
 * tools look: the PS Patch System's /data/user/patches/xml_prospero/. */
#define TRUEVR_DIR "/data/truevr/"
#define TRUEVR_DIR_NAME "/data/truevr" /* the same without the slash: mkdir, opendir */
