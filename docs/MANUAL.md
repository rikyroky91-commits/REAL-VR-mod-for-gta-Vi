# REAL VR mod for GTA VI: the manual

Everything that did not fit on the [front page](../README.md): DualSense, flight stick and steering wheel controls, every
menu page, picture tips, FAQ, troubleshooting, logs. The Sense gestures are on the [front page](../README.md#controls).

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

### Steering wheel (Logitech G29)

The PlayStation version of the G29, its switch on **PS4**, with its power brick (a G923 should work the same,
untested). It drives cars, bikes and boats; on foot it goes limp and only recentre and rumble strength work.

![Logitech G29 controls](g29-controls.svg)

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

Each pedal calibrates itself: press it fully once after connecting. The game sends no force feedback, so REAL VR drives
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
VR launch and the full graphics table per console and preset are in [SETTINGS.md](SETTINGS.md).

### Your own XML patches

Put patches in the PS Patch System's XML format in `/data/vivr/ps5-fg-patches/` and switch them on under Game patches >
Your XML patches. The page also lists the PS Patch System's own entries: those switched on there show
**ON - PS PATCH** (read-only); the rest can be switched on here.

## Tips for the best picture

- **HDR can stay on**, and is converted for the headset. If colours look wrong, turn it off (PS5 Settings > Screen
  and Video > Video Output > HDR). For dark scenes raise the game's brightness or VR picture >
  Dark-area lift.
- **Switch the headset on before starting the game.** Otherwise the game launches flat. Older firmware may need a
  restart to enter VR, and VR graphics settings only apply at launch.
- **Leave frame-rate patches off in VR** (40 FPS, 60 FPS, and the PS Patch System's 120 Hz forced). VR holds the game
  at an even 30 fps.
- **Turn the PS Patch System's resolution entries off.** They overwrite REAL VR's render resolution.
- **Busy places judder?** Pick PERFORMANCE, or lower Draw distance to 75 %.

### Recommended settings in the game's own menu

These are the game's settings (its pause menu), not REAL VR's menu:

- **Cinematic vehicle crashes:** off (crash frequency 0 or 1). The camera cuts away from your view in a crash.
- **UI elements:** as many off as you can. The HUD shows flat in the headset.
- **Idle camera:** off. Left alone, the game moves the camera by itself.
- **Gameplay > Auto drive:** unrestricted.
- **Simplified mini games:** on.

## FAQ

The full technical breakdown, with the timings: [HOW-IT-WORKS.md](HOW-IT-WORKS.md).

### Is it real stereo 3D?

Yes — you can choose **both** modes live in **VR 3D & head → 3D mode**:

- **AER 3D (true geometric stereo, Phase 2):** Alternate-Eye Rendering shifts the game's physical camera by `±IPD/2` on alternating frames, so each eye's picture is really rendered from that eye. One of the two is a game frame older and is moved to the present (camera move plus the game's motion vectors); what neither covers, such as glass, smoke and shadows, can still differ between the eyes.
- **Z3D (single-pass depth stereo, `30 → 90 Hz` `3×`):** The game renders once and REAL VR builds both eye images from the picture and depth buffer, filling disocclusions via the Gaps setting. Effects without depth (glass, smoke, particles) sit at the depth of what's behind them.

### What makes the frame generation? DLSS? FSR?

Neither. REAL VR's default generator (MOTION, from [ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg)) uses the game's
own motion vectors and depth to make two frames between every pair of real ones: 30 fps in, 90 Hz out. DLSS can't run
on the PS5's AMD GPU. FSR 3.1 is available as a TV-only alternative. The PS5 Pro has no frame generation of its own:
PSSR only upscales.

### Is this just reprojection? Isn't reprojection choppy?

No to both. The choppiness people know comes from *repeated frames*: a game that misses the refresh rate has each
frame shown several times, rotated to your head, so the world judders while head turns stay smooth. REAL VR shows a new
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

- **The headset shows the game as a flat screen and the menu never opens.** That is the PS VR2's cinematic mode: REAL VR
  did not start. Look for a REAL VR notification at launch; it says why. Check the game version (on the home screen,
  the game > Options > Information): it must be exactly **01.003.001**. Check the firmware (see [Requirements](../README.md#what-you-need)) and that
  `ps5-vi-vr-eu.elf` said *REAL VR is running* before you started the game. Then send `ps5-fg-loader.txt`,
  **`ps5-fg-loader-prev.txt`** and `ps5-fg-auto.txt` (see [Logs](#logs)): once the game closes, the launcher arms
  again and moves the session's report to `ps5-fg-loader-prev.txt`.
- **"REAL VR could not load: other patches fill the space its code needs"** (a notification listing patches). REAL VR's
  code goes into a small free area at the end of the game's code (11.5 KB), and patches that add code use the same
  area: in the PS Patch System's XML, entries such as FOV / Ultrawide, Weather fix, Freecam, First person, No Bloom and
  Dismemberment. They are written at every launch while switched on, even when the mod they came from (such as
  VI-Patch) is not running. Switch some of the listed ones off in the PS Patch System, or move its XML
  (`/data/user/patches/xml_prospero/PPSA01547.xml`) out of that folder, and launch again. REAL VR applies its own first
  person, no vignette and the rest of its VR set itself, and its *Your XML patches* page can apply XML patches
  without the PS Patch System, placing its code around them. `ps5-fg-loader.txt`'s `code area:` lines say what uses
  each part of the area.
- **Rainbow colours in the headset** (blue, cyan and magenta speckle; the HUD looks right). The game outputs HDR and
  REAL VR read it as SDR. Turn HDR off (Settings > Screen and Video > Video Output > HDR). To keep HDR on, create
  `/data/vivr/ps5-fg-hdr` instead (applies at once). The headset shows a hint when it can't tell.
- **No VR this time** (a notification): the game lost its PS VR2 mark. Send `vr-enable-eu.elf` again with the game
  closed.
- **Frame generation loads 25 s after the world** (a notification says so): a debugger payload (ps5debug) is
  running. That wait avoids a crash at launch with tools that write into the game; create
  `/data/vivr/ps5-fg-nodbgwait` to skip it.
- **The FM radio mod** (mastersword64's): REAL VR shows its panel on the TV and passes it the controller there, as
  upstream frame generation does; in VR the panel shows on the TV only. REAL VR keeps an empty `/data/ps5-lsfg/` folder
  so the radio sees it — leave it there, or the radio writes over REAL VR's data in the game's memory.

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
- **Base PS5:** untested. HUD in view relies there on REAL VR finding the game's UI layer by itself (the VR log's
  `hud:` lines say whether it did; [SETTINGS.md](SETTINGS.md), `ps5-fg-vr-uifind-off`, `ps5-fg-dcbdump`).

## Logs

All in `/data/vivr/`. Include them when you report a problem in this repo's [issues](https://github.com/rikyroky91-commits/REAL-VR-mod-for-gta-Vi/issues).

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

