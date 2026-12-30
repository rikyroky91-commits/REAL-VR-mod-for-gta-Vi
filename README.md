<p align="center"><img src="docs/vivr-logo.png" alt="VIVR" width="520"></p>
<p align="center">
  <img src="https://img.shields.io/badge/Game-PPSA01547_(EU_01.003.001)-d63fb5" alt="Game: PPSA01547 EU 01.003.001">
  <img src="https://img.shields.io/badge/PS5_Firmware-14.42-5865F2" alt="PS5 Firmware: 14.42">
  <img src="https://img.shields.io/badge/3D_Mode-Steady_Z3D_%2B_AER-2ea043" alt="3D Mode: steady Z3D + AER">
  <img src="https://img.shields.io/badge/Controls-PS_VR2_Sense_6DoF_%2B_3D_Laser-0070d1" alt="PS VR2 Sense 6DoF + 3D Laser">
  <img src="https://img.shields.io/badge/Hands-3D_Arms_Skeleton_IK-8957e5" alt="3D Arms Skeleton IK">
  <img src="https://img.shields.io/badge/License-GPL--3.0-blue" alt="License: GPL-3.0">
</p>

# REAL VR mod for GTA VI (PS5 EU PPSA01547 · FW 14.42)

**Full PlayStation VR2 mod for GTA VI on a jailbroken PS5 / PS5 Pro running firmware `14.42` (`26.08-14.42.00`) with EU `PPSA01547` (`01.003.001`)**: featuring **PS VR2 Sense 6DoF aiming with depth-tested 3D laser sight, virtual steering wheel, gestures & haptics**, **steady stereoscopic 3D from the picture's depth (`30 → 90 Hz`)**, with **AER (Alternate-Eye Rendering)** as a switch, and **Real 3D Arms, Hands & Weapon driven by analytical 2-bone Skeleton IK** on the game's RAGE 9 `crSkeleton`.

> **Upstream project:** This repository builds upon [thenayr/vivr](https://github.com/thenayr/vivr) (originally targeting US `PPSA38500` `01.002.001` on FW `13.60`), [Swordpdf/ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg), and the EU `PPSA01547` / FW `14.42` port.

## Contents

- [REAL VR Architecture (Phases 1–3)](#real-vr-architecture-phases-13)
- [Differences and improvements vs upstream VIVR](#differences-and-improvements-vs-upstream-vivr)
- [Gameplay showcase](#gameplay-showcase)
- [What it is](#what-it-is)
- [Disclaimer](#disclaimer)
- [Requirements](#requirements)
- [Install](#install)
- [Controls](#controls)
- [Customization](#customization)
- [Tips for the best picture](#tips-for-the-best-picture)
- [FAQ](#faq)
- [Troubleshooting](#troubleshooting)
- [Known issues](#known-issues)
- [Logs](#logs)
- [Uninstall](#uninstall)
- [Building from source](#building-from-source)
- [Credits and license](#credits-and-license)

## REAL VR Architecture (Phases 1–3)

> **Status note:** played three times on a PS5 Pro on 2026-12-30, and not good yet: the 3D shimmered (AER), rumble and triggers stayed on the DualSense, the crosshair followed the head, and the wheel, punches and grabs did nothing without the grips held. All of these are reworked since; that version is checked **on a PC only** and has not been in a headset. Without a posed hand to work from, the game's own arms are shown. Reports: `/data/vivr/ps5-vr.txt` (its `sense:`, `ik:` and `aer:` lines).

### Phase 1 — Full PS VR2 Sense 6DoF Controls (`v25`)

- **Decoupled 6DoF aiming (`VR aim → Aim follows head: SENSE`):** Uses the right Sense controller's tracked 6DoF pose with a 15 m parallax-compensated shot matrix while keeping head-tracked spatial audio decoupled. Automatically falls back to `GUN` if Sense tracking is lost, or `AIM` while seated in vehicles.
- **Depth-tested 3D stereo laser sight & impact dot (`vrstereo.comp`):** Renders a true-stereo 3D laser beam and glowing world-depth impact dot anchored directly to the right Sense ray, occluded cleanly by scene depth.
- **Hands, not buttons:** two-handed aiming, holsters, reload, fists, the steering wheel and the flight stick all go by the grips; the table under [Controls](#ps-vr2-sense-controllers-vr--phase-1-6dof--phase-3-3d-skeleton-ik) has them. Physical crouch / car duck (`ps5-fg-vr-crouch-off` opts out).
- **VR menu laser pointer & native audio haptics:** Point at the floating in-headset mod menu (`R2` select / `L2` back) with row hover highlight, backed by native EU `PPSA01547` GTA VI audio haptics (`sceAudioOut2PortSetAttributes`) routed directly to both Sense controllers and the G29 wheel.

### Phase 2 — True Geometric Stereoscopic 3D via AER (`v26`–`v30`)

- **Alternate-Eye Rendering (`VR 3D & head → 3D mode: AER` or `/data/vivr/ps5-fg-vr-aer-on`):** Renders alternating physical left and right eye viewpoints (`±IPD/2` lateral camera offset isolated strictly to the drawn camera copy after IK) with exact per-frame eye tagging (`vr_cam_rec.aer_eye`) and 4 m teleport/cut protection, eliminating Z3D disocclusion artifacts and flat close-range objects.
- **True stereoscopic 3D HUD & subtitles (`1.8 m` comfort depth):** Minimap, bars, wanted stars, and pulled-up subtitles converge cleanly at `1.8 m` in both AER 3D and Z3D (plus upgraded 6-tap directional clean background fill in Z3D).
- **PSSR / TAA history** is kept between the two eyes (`/data/vivr/ps5-fg-vr-aer-reset-hist` resets it at every eye change, for A/B testing).
- **Reprojection of the older eye:** one eye's picture is always a game frame older. It is moved to the present by the camera's whole move and turn, and by the game's own motion vectors for what moves by itself (people, cars, your cockpit, your gun); `ps5-fg-vr-aer-mv-off` leaves the motion vectors out. Near things (hands, a gun, a person) are looked for first, from 0.2 m out, so they are not mistaken for the wall behind them. The frame generation passes are skipped.
- **A picture for every refresh:** between two game frames (45 a second) both eyes are brought to the time in between, each from its own frame, so nothing shows twice at 90 Hz (`ps5-fg-vr-aer-mid-off` leaves it out).
- **Steady 3D is the default, AER a switch (`VR 3D & head → 3D mode`, or `/data/vivr/ps5-fg-vr-aer-on`):** in AER each eye gets a new picture only 22.5 times a second and near edges shimmer at that rate. Steady 3D draws one picture from between the eyes, 30 a second plus two made ones each, and gives both eyes theirs from its depth. Its limit: what a near thing hides from one eye was never drawn, so the narrow strip beside it is filled from the background.

### Phase 3 — Real 3D Arms, Hands & Weapon via Skeleton IK (`v27`)

- **Analytical 2-bone Inverse Kinematics (`native/m3b3/ik.inc`):** Directly drives the player's EU `PPSA01547` RAGE 9 `crSkeleton` (`SKEL_R_UpperArm`, `SKEL_R_Forearm`, `SKEL_R_Hand`, `PH_R_Hand`, and left-arm counterparts) with anatomical elbow pole vectors and rigid descendant propagation for fingers and held weapons.
- **Hands and weapon follow the controllers:** the palm sits at the controller and turns with it, wrist roll included; the gun's barrel lies along the right Sense's ray. The fingers stay as the game poses them, the elbow goes where the wrist bends least, and the forearm shares the hand's roll. The shoulders reach up to 12 cm for far targets and no bone is stretched. The held weapon is found through the player's own data, whichever it is.
- **In a vehicle:** the arms follow the controllers there too, except a hand that grips the wheel (L1 left, R1 right; both to steer), which stays on it with the game's animation. The head only looks; a grip off the wheel aims with the right hand (`ps5-fg-vr-ik-seat-off` gives the arms back to the game).
- **Live toggle & automatic marker hiding:** Toggle under `VR 3D & head → More head & ride → Sense 3D arms: ON / OFF` (or `/data/vivr/ps5-fg-vr-ik-off`). The marker spheres hide while the arms are active (`ps5-fg-sense-spheres` keeps them); the laser stays.

## Differences and improvements vs upstream VIVR

| Area | Upstream `thenayr/vivr` | **VIVR for 14.42 and PPSA01547** |
|---|---|---|
| **Game Title & Version** | US `PPSA38500` (`01.002.001`) | **EU `PPSA01547` (`01.003.001`)** — all 42 patches / 125 memory sites ported & byte-verified (`patches/PPSA01547.xml` + `native/one/game_patches.h`) |
| **PS5 Firmware Support** | Reference `13.60` (experimental `7.20`–`13.42`) | **Native `14.42` (`26.08-14.42.00`)** verified profile for `libSceHmd2.sprx`, `libSceVrTracker2.sprx`, and `SceSysAvControl.elf` (plus upstream profiles preserved) |
| **VR Frame Rate & Pipeline** | `30 fps` real → `90 Hz` | `30 fps` real → `90 Hz` (`3×`), a new picture for every refresh. `45` was the default until 2026-12-30: in play the GPU reached 33 .. 41 fps and only ~50 of 90 refreshes got a new picture, which showed as trembling and doubled near things. `ps5-fg-vr-fps` = `45` brings it back; alternate-eye (AER) still runs at 45 |
| **Stereo Disocclusion & Ghosting (`vrstereo.comp`)** | Mirror texture reflection (`MIRROR`) + hard linear disparity cap (`IPD 63 mm`, `cap 160 px`) | **Mirror-free 4-tap 2D clean background fill** (no ghost reflections or horizontal streaking), **fast 2D edge-only 4K color snap with anti-fringe bias**, **monotonic `tanh` soft-knee compression** (`IPD 58 mm`, `cap 35 px`, **ADS `cap 12 px`** — rich close + full mid/far 3D depth) |
| **Subtitles & HUD in Motion (`mvfg_classic.comp` + `vrstereo.comp`)** | Minimap/compass only in MVFG; left/right strips only in stereo (subtitles sit below lens edge & tear on generated frames) | **Full HUD/subtitle anti-smear guard in `mvfg_classic.comp`** (top-left bars, top-right wanted/cash/ammo, bottom subtitles) + **78% pulled-up subtitles with seamless background erase** + **unturned `f0` head-locked HUD coordinates** |
| **Motion-Vector Frame Gen (`mvfg_classic.comp`)** | 5-tap dilated `stabz` + `2×2` splat + missing `mvfg.comp` occlusion guards | **Exact undilated depth & motion (`d0`, `m0`)**, `1×1` splat for slow objects, **close-range `stabz` trail removal (`< 3.5 m`)**, plus ported 4-neighbor occlusion check, `visB` undilated check, and color-disagreement double-image collapse |
| **First-Person VR FOV** | Fixed `74.3°` vertical floor | **Wide `92°` vertical (`~123°` horizontal)** VR FOV via live-configurable EU `FOV0` cave (`/data/vivr/ps5-fg-vr-fp-fov`), eliminating vertical black bars |
| **Aiming & Walking Defaults** | Body-relative walking + `AIM` mode + `15 cm` aim pull-back | Natural **`GUN` head-aim + `HEAD` run direction** by default (auto-switches in vehicles), **`Aim pull-back = OFF`** so weapons never clip/vanish in ADS, and ADS disparity automatically eased to `5 px` |
| **Auto First-Person Recovery** | One-shot at game start (`R3 + D-pad right` emulation) | **Direct native EU `vr_fp_ctrl()` switch** with continuous auto-restore 2.5 s after exiting shops, wardrobes, or cutscenes (respecting manual `R3 + D-pad right` 3rd-person toggle) |
| **PSSR Early-Snapshot & 4K UI** | US `PPSA38500` GOTs & static UI addresses | Verified EU `PPSA01547` PSSR early-snapshot GOTs (`0xa347458`/`0xa347460`), EU menu/wheel flag (`0x0ad0e3dc`), EU player/vehicle pointers, and automatic 4K UI layer discovery |
| **Locale & Build Pipeline** | Period-only decimal parsing; manual local build | **European comma/dot locale fix** (`',' → '.'` in `vr_read_number()`), plus automated **GitHub Actions CI** compiling shaders (`mvfg` + `vrstereo`) and packaging validated `ps5-vi-vr-eu.elf` + `vr-enable-eu.elf` |

## Gameplay showcase

Recorded live on **PS5 Pro (`26.08-14.42.00`) + PS VR2 + Sense controllers** running EU `PPSA01547` (`01.003.001`) at **`45 → 90 Hz` (`2×`)**:

| First-Person VR Cockpit (`92°` FOV) | Vice City Street View (`PSSR 40%` → 4K) |
|---|---|
| ![First-Person VR Cockpit](docs/media/screenshot-cockpit-vr.jpg) | ![Vice City Street View VR](docs/media/screenshot-street-car-vr.jpg) |

### Demo Clips (`720p60`)

- **[Sports Car VR Cockpit Driving (`45 → 90 Hz` `2×`, `92°` FOV)](docs/media/demo-cockpit-vr.mp4)** (`3.4 MB`)
- **[First-Person VR ADS Shootout (`PPSA01547` + FW `14.42`)](docs/media/demo-shootout-ads.mp4)** (`3.6 MB`)
- **[High-Speed Police Cruiser VR Chase & Crash (`6DoF` Head Tracking)](docs/media/demo-police-chase.mp4)** (`4.7 MB`)

## What it is

VIVR is a payload you send to a jailbroken PS5. It stays resident and, each time the game starts, decides whether to
launch it in VR (VR switched on and a PS VR2 connected) or flat on the TV.

**In the headset:**

- **90 Hz from 30 fps (`3×`).** The game is paced evenly at 30 real frames per second, and the motion-vector
  frame generator makes 2 in-between frames per real frame for a locked 90 Hz VR output (45 → 90 Hz `2×` and
  120 Hz options also available).
- **Stereo 3D.** Each frame becomes a left and a right eye image, built from the game's own depth. 3D strength,
  nearest depth and screen size are adjustable.
- **Head tracking and 6DoF.** Your head turns the game's camera; optionally leaning, crouching and stepping move it.
  The headset's own reprojection keeps head turns smooth between frames.
- **Eye-tracked foveated sharpening.** The eye images are sharpened in a circle that follows where you look; outside
  it they are made more cheaply (no sharpening, softer filtering), saving GPU time. The game itself still renders the
  full picture. With no eyes tracked the circle stays in the middle, so no calibration is needed.
- **First person built for VR.** A first-person toggle with a wide VR field of view, aiming that follows your head, a
  dominant aiming eye so sights line up, a magnified scope view, and comfort options for scripted moments.
- **The HUD where you can see it.** The minimap, bars, money, notifications and phone are drawn again nearer the
  middle of the view, and prompts and subtitles sit in front of the scene.
- **Graphics presets** (PS5 Pro): PSSR render scaling and the Pro's ray-traced settings, tuned for the headset's GPU
  budget.
- **The system's own PS VR2 library** (`libSceHmd2`) drives the headset, the way a VR title does.

**On the TV** (a flat launch): frame generation from 40 to 120 fps or 30 to 60 fps, with sharpening, colour and HUD
options, as in the upstream [ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg) project VIVR builds on.

**Both:** a neon in-game menu for every setting, vehicle spawning, Fly like Superman, a flight stick for aircraft,
a Logitech G29 steering wheel for everything else, and your own XML patches without the PS Patch System.

## Disclaimer

- **Unofficial.** VIVR is an unofficial fan project. It is not affiliated with, endorsed by or sponsored by Rockstar
  Games, Take-Two Interactive, Sony Interactive Entertainment, or any of their subsidiaries or associated entities.
  All game titles, PlayStation, PS5 and PS VR2 are trademarks of their owners, and all rights to the game and its
  content belong to them.
- **No game files.** This repository ships no game files or assets. Its patches are short byte changes, each checked
  against the original bytes, made in memory to your own copy of the game.
- **At your own risk.** VIVR needs a jailbroken console and patches the game while it runs. That can crash the game,
  corrupt saves, cause software or hardware faults, or affect your warranty or account. The software is provided "as
  is", without warranty of any kind (GPL-3.0, sections 15 and 16 of [LICENSE](LICENSE)). The authors and contributors
  are not responsible or liable for any damage, data loss or other consequence to anyone's console, saves or account
  from using it. You are responsible for following the laws and terms of service that apply to you.
- **Other patches.** Patches from other authors that you add yourself are yours to install and are not part of VIVR.
- **In the game.** The menu opens on a short version of this disclaimer until you accept it (Cross on "I understand -
  continue"). Delete `/data/vivr/ps5-fg-disclaimer-ok` to see it again.

## Requirements

- **A PS5 Pro or PS5 on firmware `14.42` (`26.08-14.42.00`)** (verified on PS5 Pro `14.42`; upstream profiles for `7.20`–`13.60` are also preserved).
- **A jailbreak with kstuff + ShadowMount+**, and an ELF loader (`elfldr` on port `9021`, or a payload manager).
- **The EU game, `PPSA01547` version `01.003.001`** (with its own decrypted/mounted `eboot.bin`).
- **A PS VR2**, connected by USB and powered **ON before launching the game**.
- **HDR turned OFF** in PS5 Settings → Screen and Video → Video Output → HDR (strongly recommended: enables sharp Catmull-Rom filtering and cuts GPU overhead).
- Optional: **PS VR2 Sense controllers**, a PS4 / PS5 **flight stick**, or a **Logitech G29** steering wheel.

## Install

You need two files from the build/release: `vr-enable-eu.elf` and `ps5-vi-vr-eu.elf`. Everything VIVR keeps on the console lives in `/data/vivr/`.

1. **Mark `PPSA01547` as a PS VR2 app (once).** With the game closed, send `vr-enable-eu.elf` to your ELF loader (`port 9021`). It sets the PS VR2 support bits (`ATTRIBUTE3 = 0xa400450`) in the system's app database, backing it up first to `/data/vivr/ps5-vi-vr/`.
2. **Send `ps5-vi-vr-eu.elf`** to port `9021` with the game closed (wait ~15–20 seconds after closing a previous session before re-sending).
3. **Turn your PS VR2 ON, then launch GTA VI (`PPSA01547`).** VR, `30 → 90 Hz` (`3×`), wide `92°` first-person FOV, and head tracking engage automatically when you enter the game world. Hold the touchpad for 0.6 s (or `L1 + R1 + touchpad click`) to open the in-headset menu.

The game still launches flat whenever the PS VR2 is off or unplugged at launch, so you can play on the TV without
changing anything. To stay on the TV with the headset on, set **VR headset** OFF, the first row of the menu's main page
on the TV. An older install's `/data/ps5-fg-*` files are moved into `/data/vivr/` on the launcher's first run; nothing
else in `/data` is touched.

## Controls

### DualSense

| Buttons | Does | Where |
|---|---|---|
| Hold the touchpad 0.6 s, or L1 + R1 + touchpad | Open / close the menu (a short tap still reaches the game: the map) | anywhere |
| L1 + R1 + △, or hold Options 0.6 s | Recentre the view: the way you face becomes straight ahead (a tap of Options still pauses) | VR |
| R3 + D-pad right | First / third person | in play |
| Double-tap ◯, standing still | Lie down prone / get up | on foot |

**In the menu:** D-pad up / down moves (hold to repeat), left / right changes a value, ✕ changes a value or opens a
page, ◯ goes back a page or closes the menu.

**Fly like Superman** (menu: Spawn vehicles > Fly like Superman): the left stick flies where you look (look up to
climb), the right stick turns you, R1 rises, L1 sinks, a click of L3 switches 3× speed on and off. Let go and you
hover.

### Flight stick

A PS4 / PS5 flight stick (tested: Thrustmaster T.Flight Hotas 4) flies helicopters and planes, which the game itself
does not support. Outside an aircraft it only recentres.

| Flight stick | Does |
|---|---|
| Stick | Pitch and roll (the left stick; the game's invert setting applies) |
| Twist | Yaw |
| Throttle lever | A plane's throttle (fully back is idle); a helicopter's climb / descend (the middle hovers) |
| Rocker | A plane's brake |
| Trigger | Shoot |
| Hat | Look around |
| Stick press (L3) | Recentre the VR view, anywhere |
| Other buttons | Passed on to the game |

### PS VR2 Sense controllers *(VR — Phase 1 6DoF + Phase 3 3D Skeleton IK)*

In VR the Sense controllers play alongside the DualSense: their sticks, triggers and buttons reach the game as the
DualSense's would. Start the game with the DualSense (the game needs one to start), switch the Sense controllers on
whenever you like, and switch the DualSense off once you're playing if you want.

| Sense | Does |
|---|---|
| **Right Sense 6DoF aim (`VR aim → SENSE`)** | Full decoupled 6DoF aiming with a depth-tested 3D stereo laser sight and world-depth impact dot, which is the sight: the game's own crosshair is taken out while the hand aims (auto-falls back to `GUN` if untracked or `AIM` in vehicles) |
| **The grips are your hands** | A held grip closes that hand on what is there: a holster, the wheel, a magazine, the gun's fore-end, or nothing (a fist). It is not `L1` / `R1` to the game; a quick tap away from all of those still is |
| **Holsters** | Close a hand there: over the right shoulder the long gun, right hip the pistol, over the left shoulder the explosives, left hip healing. The same one again within 2.5 s: the other weapon of its kind; later: put away |
| **The game's whole loadout** | Close a hand on your chest and keep it closed; the right stick picks |
| **At the wheel** | Recentre while driving: both hands go to the wheel by themselves, until one moves away |
| **Fingers** | They close as yours do on the controller: thumb, index and grip |
| **Reload** | Close the left hand at the middle of your belt (a magazine), keep it closed and bring it to the gun |
| **Second hand** | Close the left hand on the gun, ahead of the right one: aim steadies until you open it |
| **Punch / guard** | Strike away from the chest, hand closed or open (`□`, fast = heavy); a hand holding a gun hits only with its grip closed. After a punch, both hands before the face block (`✕`) |
| **Overhead `L1 + R1` (both hands raised)** | Open / close the VR mod menu instantly from anywhere |
| **Physical crouch / duck** | Crouch on foot (`○`) or duck in cars (`○` held); `ps5-fg-vr-crouch-off` disables |
| **More on foot** | Enter vehicle (both hands forward, both grips at once → `△`), Phone / Map (left hand near the face, grip tap / `0.45 s` hold), hop or both hands thrown up: jump (`✕`), arm-swing run (`L3`) |
| **Driving** | Hold both hands up as on a wheel and turn them: no grip needed. Or close one or both hands on the wheel, and a hand can let go while the other keeps it. Hands in the lap leave it alone, the left stick wins over it, and looking around does not steer. **Shoot:** right hand off the wheel with its grip held aims, its trigger fires and the left stick is the pedals meanwhile. Left-door exit (left grip at the door → `△`), dashboard: the vehicle menu (right grip, low to the right), horn (tap the hub) |
| **Grab** | Reach out, or down, with either hand and close it: interact (`△`) for as long as it is shut; low down `L1` follows, the prompt for a weapon on the ground (not confirmed in the game yet) |
| **Vibration and triggers** | The game's haptics, rumble and trigger effects play on the Sense controllers (L2's on the left, R2's on the right) and the DualSense is still meanwhile. The Sense have one motor each: strengths, not the DualSense's fine detail |
| **Flying** | Close the right hand ahead of you: a flight stick (roll and pitch), `✕` shoots while you hold it |
| **Menu laser (`R2` select / `L2` back)** | Point at the floating VR mod menu with hover highlight, `R2` to select and `L2` to go back, with haptic feedback |
| **Hold both stick presses (`L3 + R3`)** | The right stick is the D-pad while held. Let go quickly without tilting: a touchpad tap (the map). Hold 0.6 s: open / close the menu |
| **Right stick left / right, on foot** | Snap turn: 30° a push (let the stick back towards the middle before the next) |
| **Either stick, menu open** | Moves through the menu like the D-pad |
| **Hold Options 0.6 s** | Recentre the view (a tap still pauses) |

In vehicles, the menu and Fly like Superman, the right stick is the game's as usual. `ps5-fg-vr-snap` sets the
degrees a step (`0` turns smoothly instead). When **Sense 3D arms** (Skeleton IK, Phase 3) is active, your real 3D
game arms, hands and weapon follow the Sense controllers and the placeholder spheres hide automatically while keeping
the 3D laser sight (`ps5-fg-vr-ik-off` falls back to placeholder spheres; `ps5-fg-sense-hands-off` hides spheres too).
`ps5-fg-sense-off` ignores the Sense controllers.

### Steering wheel (Logitech G29)

The PlayStation version of the G29, its switch on **PS4**, with its power brick (a G923 should work the same,
untested). It drives cars, bikes and boats; on foot it goes limp and only recentre and rumble strength work.

![Logitech G29 controls](docs/g29-controls.svg)

| Wheel | Does | Where |
|---|---|---|
| Wheel, accelerator, brake | Steer, accelerate, brake / reverse | in a vehicle |
| Clutch pedal, shifter, L2 button | Nothing | |
| ✕ / ○ / □ / △ | Handbrake / headlights (hold: duck) / door kick / get out | in a vehicle |
| D-pad left / right / down | Turn signals and the game's menus, as on the DualSense | in a vehicle |
| **D-pad up** | **Recentre the VR view** | anywhere |
| **R2 button** | **Engine off / on.** With Force push to start (default ON) an engine you turned off stays off until R2 again | in a vehicle |
| **Paddles** | **Radio station** next / previous, directly; the headset shows its name | in a vehicle, radio on |
| **R3** | **Headlights** | in a vehicle |
| **Red dial press** | **Horn** (nitrous in a car that has it) | in a vehicle |
| **Red dial turn** | **Rumble strength** up / down | anywhere |
| **+ / −** | **Eye height** for this ride, 2 cm a press (first person; not saved) | in a vehicle |
| **L3** | **Windows** all down / up. Off by default and unstable: the game crashed twice after a windows-down | in a vehicle |
| Options, PS | Pause, the console's | |

Each pedal calibrates itself: press it fully once after connecting. The game sends no force feedback, so VIVR drives
the wheel's rumble (from the game's controller haptics) and its centring spring itself. A change shows on the RPM
lights for 2 s. Rumble follows the game's DualSense vibration: if the DualSense stops vibrating (vibration intensity
off, low battery), the wheel stops too. Pushing the DualSense's left stick past about 30 % overrides the wheel's
steering.

Radio station names are built in. To change or add one, write `/data/vivr/ps5-radio-names.txt` (lines `#N name` for
place N on the radio wheel; the file replaces the built-in list); a station without a name shows as "station N".

### Connecting peripherals

Plug the flight stick or wheel in by USB, press its PS button once and pick your user; the DualSense keeps working
alongside. **One at a time:** the console gives each user one slot for a flight stick or wheel, so with both plugged
in, the one whose PS button you pressed last is the one read. The menu shows **HOTAS DETECTED** / **WHEEL DETECTED**
at the top right, with the device's name.

## Customization

Everything is set from the in-game menu, which writes small files in `/data/vivr/`. In the headset the menu floats in
front of you as a panel with a green **VR** mark. Most rows apply at once; graphics rows apply at the next launch
(their help line says so).

### Menu pages in the headset

| Page | Rows |
|---|---|
| **VR picture** | Dark-area lift, HDR white (with HDR on), Edge fade, Eye resolution, HUD in view (OFF / NEAR / MID / EDGE), UI in front |
| **VR 3D & head** | 3D mode (STEADY / AER), 3D strength, Nearest depth, Screen size, Wide 3rd person, Stick turns, Head turns camera, More head & ride: Sense 3D arms (ON / OFF), Gaps, Head in generated frames, First-person start, Run direction, Tilt stereo |
| **VR eyes** | Foveation (OFF, 5° – 20°), Foveation type (EYE TRACKED / STATIONARY), Gaze ring, Gaze height |
| **VR aim** | Aim follows head (OFF / AIM / GUN / SMOOTH / SENSE), Aim in 3rd person, Aim zoom, Aim field of view, Aiming eye, Aim pull-back, Phone distance, Scope view |
| **VR settings** | What this launch was, First person, Prone, Bike eye height, Car eye height, Clear picture (no vignette, dark edges, depth of field, motion blur), Exposure (fast eye adaptation), Heat haze |
| **VR graphics** | Preset, Upscaler, Render resolution, Pro settings (Pro graphics tier, RT sun shadows, RT detail), Draw distance, Volumetrics, GPU headroom, Reset to defaults |
| **Peripherals** | Wheel rumble, Wheel spring, Wheel dead zone, Force push to start, Windows (unstable) |
| **Spawn vehicles** | Fly like Superman (OFF / ON / NO CLIP), Helicopters, Planes, Cars, Motorcycles |

Without the headset the main page has the TV's rows (VR headset, Preset, Mode, Generator, Sharpness, Tuning, Game
patches, Spawn vehicles). Game patches holds the overlay, motion blur, skip intro logos, Graphics (the TV's render
resolution and draw distance), your own XML patches, VR settings (with VR graphics inside, to set them before a VR
launch) and Peripherals.

### Graphics presets (PS5 Pro — EU PPSA01547 `30 → 90 Hz` `3×`)

| Preset | Render resolution | Graphics |
|---|---|---|
| PERFORMANCE | PSSR 35 % (1344×756) | base PS5 preset, RT detail LOW |
| **DEFAULT (`30 → 90 Hz` `3×`)** | **PSSR 45 % (1728×972)** | base PS5 preset, low volumetrics, RT sun shadows off |
| BALANCED | PSSR 45 % (1728×972) | base PS5 preset, RT detail LOW |
| QUALITY | PSSR 52 % (1984×1116) | Pro preset and ray tracing (best at 30 → 90 Hz) |
| EXTREME | PSSR 60 % (2304×1296) | Pro preset and ray tracing: sharpest, heavy scenes may drop below 30 fps |

PSSR upscales the render to 4K before the eye images are made. Changing any Pro setting makes the preset CUSTOM. A
base PS5 has no presets: it renders at 1116p with TAA, with volumetrics low and a set of GPU headroom cuts on.

### Peripheral settings

| Row | Values |
|---|---|
| Wheel rumble | OFF to 100 %, default 30 %: the game's controller haptics as a buzz in the wheel |
| Wheel spring | OFF to 100 %, default 20 %: the centring spring |
| Wheel dead zone | OFF to 30 %, default OFF: gets small turns past the game's own stick dead zone |
| Force push to start | default ON: an engine turned off with R2 stays off until R2 |
| Windows (unstable) | default OFF: L3 rolls the windows |

Switches with no menu row: `ps5-fg-wheel-range` (degrees lock to lock, default `360`), `ps5-fg-wheel-off`,
`ps5-fg-hotas-off` and `ps5-fg-sense-off` (ignore the device).

### More settings

A few options have no menu row: comfort third person for scripted moments and 6DoF movement (both on by default;
`ps5-fg-vr-comfort-3p-off` and `ps5-fg-vr-6dof-off` turn them off), and the headset's 120 Hz mode (`ps5-fg-vr-hz`). Every settings file, the VR patches applied at a
VR launch and the full graphics table per console and preset are in [docs/SETTINGS.md](docs/SETTINGS.md).

### Your own XML patches

Put patches in the PS Patch System's XML format in `/data/vivr/ps5-fg-patches/` and switch them on under Game patches >
Your XML patches. The page also lists the PS Patch System's own entries: those switched on there show
**ON - PS PATCH** (read-only); the rest can be switched on here.

## Tips for the best picture

- **Turn HDR off for VR** (PS5 Settings > Screen and Video > Video Output > HDR). The headset can't show HDR; with
  HDR on the picture is softer and costs more GPU time. For dark scenes raise the game's brightness or VR picture >
  Dark-area lift.
- **Switch the headset on before starting the game.** Otherwise the game launches flat. Older firmware may need a
  restart to enter VR, and VR graphics settings only apply at launch.
- **Leave frame-rate patches off in VR** (40 FPS, 60 FPS, and the PS Patch System's 120 Hz forced). VR holds the game
  at an even 30 fps.
- **Turn the PS Patch System's resolution entries off.** They overwrite VIVR's render resolution.
- **Busy places judder?** Pick PERFORMANCE, or lower Draw distance to 75 %.

### Recommended settings in the game's own menu

These are the game's settings (its pause menu), not VIVR's menu:

- **Cinematic vehicle crashes:** off (crash frequency 0 or 1). The camera cuts away from your view in a crash.
- **UI elements:** as many off as you can. The HUD shows flat in the headset.
- **HDR:** off (and the console's, above).
- **Idle camera:** off. Left alone, the game moves the camera by itself.
- **Gameplay > Auto drive:** unrestricted.
- **Simplified mini games:** on.

## FAQ

The full technical breakdown, with the timings: [docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md).

### Is it real stereo 3D?

Yes — you can choose **both** modes live in **VR 3D & head → 3D mode**:

- **AER 3D (true geometric stereo, Phase 2):** Alternate-Eye Rendering shifts the game's physical camera by `±IPD/2` on alternating frames, so each eye's picture is really rendered from that eye. One of the two is a game frame older and is moved to the present (camera move plus the game's motion vectors); what neither covers, such as glass, smoke and shadows, can still differ between the eyes.
- **Z3D (single-pass depth stereo, `30 → 90 Hz` `3×`):** The game renders once and VIVR builds both eye images from the picture and depth buffer, filling disocclusions via the Gaps setting. Effects without depth (glass, smoke, particles) sit at the depth of what's behind them.

### What makes the frame generation? DLSS? FSR?

Neither. VIVR's default generator (MOTION, from [ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg)) uses the game's
own motion vectors and depth to make two frames between every pair of real ones: 30 fps in, 90 Hz out. DLSS can't run
on the PS5's AMD GPU. FSR 3.1 is available as a TV-only alternative. The PS5 Pro has no frame generation of its own:
PSSR only upscales.

### Is this just reprojection? Isn't reprojection choppy?

No to both. The choppiness people know comes from *repeated frames*: a game that misses the refresh rate has each
frame shown several times, rotated to your head, so the world judders while head turns stay smooth. VIVR shows a new
frame on every 90 Hz refresh. The headset's reprojection still runs, as in every PS VR2 game, but only to correct your
head's rotation at the last moment (~7 ms before display), which is why looking around feels immediate.

### Why does turning with the right stick smear more than turning my head?

Head turns go to the headset's reprojection, which rotates finished images exactly. A stick turn moves the game's
camera, so it goes through frame generation like any other motion. In first person, VR 3D & head > Stick turns >
ROTATE turns the generated frames exactly, which reduces the smear.

### Does frame generation add input lag?

Yes, for what the game draws, not for head rotation. Each real frame is held back while its in-between frames are made
and shown first: roughly 55–65 ms from render to full display *(estimate, from the frame schedule)*. Compared with the
game flat on a fast TV, controller actions feel roughly 40–60 ms later; looking around is faster than any flat screen.

### Why 30 fps and not 45 or 60?

GPU time. The game, the stereo eye images and frame generation all share one GPU at 90 Hz. A 120 Hz mode with the
game at 40 fps exists (`ps5-fg-vr-hz`), but it goes over budget in busy places.

## Troubleshooting

- **The headset shows the game as a flat screen and the menu never opens.** That is the PS VR2's cinematic mode: VIVR
  did not start. Look for a VIVR notification at launch; it says why. Check the game version (on the home screen,
  the game > Options > Information): it must be exactly **01.003.001**. Check the firmware (see [Requirements](#requirements)) and that
  `ps5-vi-vr-eu.elf` said *VIVR is running* before you started the game. Then send `ps5-fg-loader.txt`,
  **`ps5-fg-loader-prev.txt`** and `ps5-fg-auto.txt` (see [Logs](#logs)): once the game closes, the launcher arms
  again and moves the session's report to `ps5-fg-loader-prev.txt`.
- **"VIVR could not load: other patches fill the space its code needs"** (a notification listing patches). VIVR's
  code goes into a small free area at the end of the game's code (11.5 KB), and patches that add code use the same
  area: in the PS Patch System's XML, entries such as FOV / Ultrawide, Weather fix, Freecam, First person, No Bloom and
  Dismemberment. They are written at every launch while switched on, even when the mod they came from (such as
  VI-Patch) is not running. Switch some of the listed ones off in the PS Patch System, or move its XML
  (`/data/user/patches/xml_prospero/PPSA01547.xml`) out of that folder, and launch again. VIVR applies its own first
  person, no vignette and the rest of its VR set itself, and its *Your XML patches* page can apply XML patches
  without the PS Patch System, placing its code around them. `ps5-fg-loader.txt`'s `code area:` lines say what uses
  each part of the area.
- **Rainbow colours in the headset** (blue, cyan and magenta speckle; the HUD looks right). The game outputs HDR and
  VIVR read it as SDR. Turn HDR off (Settings > Screen and Video > Video Output > HDR). To keep HDR on, create
  `/data/vivr/ps5-fg-hdr` instead (applies at once). The headset shows a hint when it can't tell.
- **No VR this time** (a notification): the game lost its PS VR2 mark. Send `vr-enable-eu.elf` again with the game
  closed.
- **Frame generation loads 25 s after the world** (a notification says so): a debugger payload (ps5debug) is
  running. That wait avoids a crash at launch with tools that write into the game; create
  `/data/vivr/ps5-fg-nodbgwait` to skip it.
- **The FM radio mod** (mastersword64's): VIVR shows its panel on the TV and passes it the controller there, as
  upstream frame generation does; in VR the panel shows on the TV only. VIVR keeps an empty `/data/ps5-lsfg/` folder
  so the radio sees it — leave it there, or the radio writes over VIVR's data in the game's memory.

## Known issues

- **Occasional crashes.** The game has crashed now and then with no cause found. Two crashes followed a windows-down
  on the wheel, which is why Windows is off by default.
- **GPU budget.** Busy places (clubs, dense downtown) can go over budget at higher render scales; the headset then
  gets fewer new frames and judders.
- **Live render-resolution switches** can leave garbage in the picture (specks, a blue haze, coloured blocks on car
  chrome) until the next switch. Switch back to the value you launched at, or restart: fresh launches are clean.
- **Stick turns** smear more than head turns, even with VR 3D & head > Stick turns at ROTATE (the default).
- **Rain** looks flat and large: the game draws falling rain without depth.
- **HUD depth.** Prompts, markers and subtitles sit just in front of the nearest surface beside them, so their depth
  changes with the scene. The HUD drawn in view is flat.
- **Menus and pauses** show flat and smaller, fixed where you were looking.
- **The phone.** Leaning with the phone out, nearby characters' hair can drift off their heads.
- **Base PS5:** untested. HUD in view relies there on VIVR finding the game's UI layer by itself (the VR log's
  `hud:` lines say whether it did; [docs/SETTINGS.md](docs/SETTINGS.md), `ps5-fg-vr-uifind-off`, `ps5-fg-dcbdump`).

## Logs

All in `/data/vivr/`. Include them when you report a problem ([GitHub issues](https://github.com/thenayr/vivr/issues)
or the [Discord](https://discord.gg/VaUjGK9N9A)).

| File | Contents |
|---|---|
| `ps5-fg-loader.txt` | the launch: VR or flat and why, game checks, the patches applied. After the game closes, the launcher arms again and this report moves to **`ps5-fg-loader-prev.txt`**: send both |
| `ps5-vr.txt` | the VR output: headset start, tracking, timings, `aer:` & `ik:` counters (`ps5-vr-prev.txt`: the launch before) |
| `ps5-sense.txt` | Sense 6DoF poses, tracking status and buttons (written when `/data/vivr/ps5-fg-sense-log` exists) |
| `ps5-worker.txt` | the frame generator, vehicle spawns, Fly like Superman |
| `ps5-fg-events.txt` | frame pacing anomalies (`ps5-fg-events-prev.txt`: the launch before) |
| `ps5-fg-auto.txt` | the auto launcher |
| `ps5-hotas.txt`, `ps5-wheel.txt`, `ps5-wheel-usb.txt` | the flight stick, the wheel, the wheel's spring and rumble |
| `ps5-vi-vr/vr-enable.txt` | `vr-enable.elf` |

## Uninstall

- **VR off:** VR headset OFF on the menu's main page (on the TV), or create `/data/vivr/ps5-fg-vr-off`. Frame generation on the TV keeps
  working.
- **Clear the PS VR2 bit:** create `/data/vivr/ps5-vi-vr/vr-disable`, then send `vr-enable.elf` again. The database
  backup it made is in `/data/vivr/ps5-vi-vr/`.
- **Remove everything:** delete `/data/vivr/`.

## Building from source

1. Build as [BUILD.md](BUILD.md) describes; VR is built in with `G6_MVFG=1`.
2. Build the payload with `TESTER=1` (no `Lossless.dll` inside), then wrap it in the auto launcher:

   ```
   PAYLOAD=native/one/ps5-fg-tester.elf OUT=ps5-vi-vr-auto.elf bash native/auto/build.sh
   ```

3. `vr-enable.elf`: `PS5_PAYLOAD_SDK=… bash native/vr-enable/build.sh` (fetches SQLite 3.54.1 and checks its hash).

[VR-DESIGN.md](VR-DESIGN.md) has the VR design and the measurements behind it. Working with an AI coding agent? Point
it at [AGENTS.md](AGENTS.md).

## Credits and license

**License:** GPL-3.0-or-later ([LICENSE](LICENSE)).

VIVR builds on, and took references from, these projects and people:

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
  and leomars32012-cyber (PSSR 35 %). Per-patch credit is in [patches/PPSA38500.xml](patches/PPSA38500.xml).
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
