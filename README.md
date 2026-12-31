<p align="center"><img src="docs/img/banner.jpg" alt="TRUE VR mod for GTA 6"></p>

<p align="center">
  <a href="../../releases/latest"><img src="https://img.shields.io/github/v/release/rikyroky91-commits/TRUE-VR-mod-for-GTA-6?style=for-the-badge&label=Download&color=ff4f8b" alt="Download the latest release"></a>
  <img src="https://img.shields.io/badge/Game-PPSA01547_%C2%B7_01.003.001-7b5cff?style=for-the-badge" alt="Game: PPSA01547, version 01.003.001">
  <img src="https://img.shields.io/badge/Firmware-14.42-7b5cff?style=for-the-badge" alt="PS5 firmware 14.42">
  <img src="https://img.shields.io/badge/Tested_on-PS5_Pro_only-ffb35c?style=for-the-badge" alt="Tested on PS5 Pro only">
  <a href="https://buymeacoffee.com/rikyroky"><img src="https://img.shields.io/badge/Buy_Me_a_Coffee-Support-ffdd00?style=for-the-badge&logo=buy-me-a-coffee&logoColor=000000" alt="Buy Me a Coffee"></a>
</p>

<h3 align="center">Step into Vice City. Reach for your gun, hold the wheel, throw the punch.</h3>

<p align="center">
  <a href="#install">Install</a> ·
  <a href="#see-it-in-action">Clips</a> ·
  <a href="#controls">Controls</a> ·
  <a href="#everything-in-the-mod">All features</a> ·
  <a href="docs/MANUAL.md">Manual</a> ·
  <a href="#support">Support</a> ·
  <a href="#disclaimer-liability-and-rights">Disclaimer</a> ·
  <a href="../../issues">Report a bug</a>
</p>

TRUE VR turns GTA VI on a jailbroken PS5 into a PlayStation VR2 game: stereo 3D, 6DoF head tracking, your character's
real arms and hands on your Sense controllers, and gestures in place of buttons.

> [!WARNING]
> **Tested on a PS5 Pro only.** A base PS5 has never been tried. The mod is made for one game version (EU `PPSA01547`,
> `01.003.001`) and one firmware (`14.42`), and refuses others. It is in active development: expect bugs.

## See it in action

Recorded on a PS5 Pro with a PS VR2 and Sense controllers, 30 and 31 December 2026. The console records one flat picture, so
the clips show neither the 3D nor the laser sight.

| Your hands, finger by finger | Punches that you throw |
|:---:|:---:|
| <img src="docs/media/hands.webp" width="420" alt="Both hands following the controllers"> | <img src="docs/media/fists.webp" width="420" alt="A fist fight in first person"> |
| **Aim with your arm, not your head** | **Shootouts in the street** |
| <img src="docs/media/pistol.webp" width="420" alt="Firing a pistol aimed by hand"> | <img src="docs/media/police.webp" width="420" alt="A shootout with the police"> |
| **Both hands on the wheel** | **Drive the whole city** |
| <img src="docs/media/drive.webp" width="420" alt="Driving with both hands on the wheel"> | <img src="docs/media/crosstown.webp" width="420" alt="Driving a police car at night"> |
| **Scripted moments in third person, for comfort** | **The full loadout, from your chest** |
| <img src="docs/media/carjack.webp" width="420" alt="Taking a car, shown in third person"> | <img src="docs/media/loadout.webp" width="420" alt="The weapon wheel"> |
| **Both hands on the pistol** | **Up the stairs, gun first** |
| <img src="docs/media/two-hands.webp" width="420" alt="Holding the pistol with both hands"> | <img src="docs/media/stairs.webp" width="420" alt="Climbing the stairs with the pistol in hand"> |
| **Behind the wheel of a sports car** | **A walk past the bus stop** |
| <img src="docs/media/cabin.webp" width="420" alt="Inside a sports car at night"> | <img src="docs/media/bench.webp" width="420" alt="Walking past someone on a bench"> |

<details>
<summary><b>More screenshots</b></summary>
<br>

| | |
|:---:|:---:|
| <img src="docs/media/shot-pistol.jpg" alt="Firing by hand"> | <img src="docs/media/shot-police.jpg" alt="A police car"> |
| <img src="docs/media/shot-hands.jpg" alt="Both hands"> | <img src="docs/media/shot-night.jpg" alt="At the wheel at night"> |
| <img src="docs/media/shot-street.jpg" alt="Vice City at night"> | <img src="docs/media/street.webp" alt="Walking by the waterfront"> |
| <img src="docs/media/shot-two-hands.jpg" alt="The pistol in both hands"> | <img src="docs/media/shot-stairs.jpg" alt="On a motel balcony"> |
| <img src="docs/media/shot-grenade.jpg" alt="A grenade in hand"> | <img src="docs/media/shot-crossroads.jpg" alt="Aiming across the crossroads"> |

</details>

### How the 3D looks

<p align="center"><img src="docs/img/stereo.jpg" width="640" alt="The left and the right eye's picture"></p>

Each eye gets its own picture, built from the game's depth. This pair was made on a PC by the mod's own shaders from
two frames of a recording, because the console cannot record what the lenses show.

## What you need

| | |
|---|---|
| **Console** | PS5 Pro on firmware `14.42`, jailbroken, with kstuff and an ELF loader on port `9021`. *Base PS5: untested* |
| **Game** | GTA VI EU, `PPSA01547`, version `01.003.001`, your own copy. No game files are included here |
| **Headset** | PS VR2 with its Sense controllers, room setup done |
| **To start** | A DualSense: the game needs one to launch |

> [!CAUTION]
> **Read before installing — use entirely at your own risk.**
> This is unofficial, experimental, **AI-generated** software for a **jailbroken PS5** running `kstuff`.
> `vr-enable-eu.elf` modifies the console's system application database (`/system_data/priv/mms/appinfo.db`), and
> `ps5-vi-vr-eu.elf` patches a running game in memory. It may cause crashes, corrupted saves, database issues, system
> instability, voided warranty, or PSN account restrictions. **No warranty and no liability are accepted.** Only use it
> with your own legally obtained copy of the game. See [Disclaimer, liability and rights](#disclaimer-liability-and-rights)
> and the VR health & safety notice below before continuing.

## Install

Download `vr-enable-eu.elf` and `ps5-vi-vr-eu.elf` from the [latest release](../../releases/latest).

**Once only**

1. Close the game.
2. Send `vr-enable-eu.elf` to the console. It marks the game as a PS VR2 title, after backing up the system's app
   database to `/data/truevr/ps5-vi-vr/`.

**Every time you play**

1. Turn the PS VR2 on. If the game was open, close it and wait 20 seconds.
2. Send `ps5-vi-vr-eu.elf`.
3. Start GTA VI **within 2 minutes**. VR begins by itself when the game world loads.
4. Sit or stand comfortably and hold **Options** for 0.6 s to recentre.

To send a file, use your payload manager, or from a computer on the same network:

```bash
nc -w 3 <PS5_IP> 9021 < ps5-vi-vr-eu.elf
```

Do not send payloads while the game is running. If VR does not start, the notification on screen says why; the
[troubleshooting page](docs/MANUAL.md#troubleshooting) covers the rest.

**Uninstall:** see [the manual](docs/MANUAL.md#uninstall).

## Controls

### Your body is the inventory

<p align="center"><img src="docs/img/holster-map.png" width="820" alt="Where each weapon is carried"></p>

Reach there and close your hand (`L1` or `R1`). Reach for the same place again to put the weapon away. Whichever hand
draws it, the weapon goes to the right hand, where the game holds it.

### On foot

| Do this | And this happens |
|---|---|
| Point the right controller, pull `R2` | Aim and shoot where the gun points, along a laser sight |
| Close the left hand on the gun | Two-handed hold, steadier aim |
| Close the left hand at your belt, bring it to the gun | Reload |
| Strike with either hand | Punch; a fast one is heavy |
| Both hands before your face after a punch | Block |
| Reach out or down and close your hand | Interact, pick up |
| Crouch, hop, swing your arms | Crouch, jump, run |
| Both hands forward, both grips at once | Get into a vehicle |
| Left hand by your face, tap or hold the grip | Phone, or map |
| Close a hand on your chest | The full loadout; `□` heals |

### In a vehicle

| Do this | And this happens |
|---|---|
| Hold your hands up as on a wheel and turn them | Steer, no buttons needed |
| Grip the wheel with one or both hands | Steer with a firm hold |
| Hold Options | Recentre: both hands go to the wheel |
| `R2` / `L2` | Accelerate / brake |
| Right hand off the wheel, grip held | Aim and shoot from the window; the left stick drives |
| Tap the hub | Horn |
| Left grip at the door | Get out |
| Right hand closed ahead of you, in aircraft | Flight stick |

### Always

| Do this | And this happens |
|---|---|
| Both hands raised, `L1 + R1` | Open or close the mod's menu |
| Hold Options 0.6 s | Recentre the view |
| Right stick left / right | Snap turn, 30° |
| `R3` + D-pad right | First or third person |

DualSense, flight stick and Logitech G29 controls are in [the manual](docs/MANUAL.md#controls).

## Everything in the mod

**Picture**
- Stereo 3D from the game's own depth, with near objects at their real size and distance
- A memory of the scene behind your hands, so nearby objects leave no double outline
- 90 Hz from 30 frames a second, with motion-vector frame generation
- 92° vertical field of view, PSSR to 4K, HDR converted for the headset
- Sharpening that follows your eyes
- Alternate-eye rendering as an option, where each eye gets its own rendered camera
- HUD, minimap and subtitles moved into view

**Body**
- Your character's own arms, hands and weapon on your controllers, solved with inverse kinematics
- Fingers that open and close with yours: thumb, index and grip
- Head movement in six degrees of freedom
- Hands that stay on the wheel while they rest

**Hands on**
- Weapons aimed by hand, with a laser from the gun's muzzle that stops where the shot will land
- Holsters at the hips and shoulders, reloading by hand, fists, blocking, grabbing
- A steering wheel and a flight stick in the air
- The game's rumble and adaptive triggers on the Sense controllers

**Comfort**
- Third person by itself while you get in, get out or hot-wire a car
- Snap turn, recentre, comfort options for forced camera moves

**Extras**
- A menu inside the headset, worked with a laser pointer
- Logitech G29 wheel and flight stick support
- Vehicle spawner, Fly like Superman, your own XML patches
- Frame generation on the TV when you play without the headset

Every setting is in [docs/SETTINGS.md](docs/SETTINGS.md); how it works is in
[docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md).

## Where it stands

**v2.1.2 has been played in the headset on a PS5 Pro (31 December 2026).** It started and closed cleanly at close to 90
frames a second, with much less ghosting on near objects. Some clips above are from the build before it. New in this
version:

- Near objects: the second outline is gone, and what a hand uncovers comes from what was really there
- Second pistol at the left hip; healing moved to the chest's loadout
- An empty holster tries the other pistol slot by itself
- Resting hands stay on the wheel, and the gun stays in the palm while it is put away
- First person comes back only once the car moves
- The mod's folder on the console is now `/data/truevr/`: settings start from their defaults

That session also found faults, being fixed for the next version:

- With the gun lowered, the hand can open and the gun drift out of it; the laser goes too, and aiming suffers
- Hands are hard to take off the steering wheel
- On getting into a car, the view may not face the steering wheel

Built and tested on a PC, not yet confirmed in play: reloading by hand, grabbing, blocking and the
aircraft stick.

Known limits: car doors and grenades have no gesture of their own, weapons stay in the right hand, long gun slots are
unconfirmed, busy places can judder, and the game can crash now and then. More in
[known issues](docs/MANUAL.md#known-issues).

**Found a bug?** Open an [issue](../../issues) with your console model, what you did, and `ps5-vr.txt`,
`ps5-fg-loader.txt` and `ps5-fg-loader-prev.txt` from `/data/truevr/`.

## Build it

GitHub Actions builds both files: run **Build PPSA01547 EU VR payloads**. For a local build see [BUILD.md](BUILD.md);
the design is in [VR-DESIGN.md](VR-DESIGN.md).

## Support

If you enjoy this project and want to support the time spent experimenting and tinkering on future ideas, you can buy
me a coffee:

<p align="center">
  <a href="https://buymeacoffee.com/rikyroky"><img src="https://img.shields.io/badge/Buy_Me_a_Coffee-rikyroky-ffdd00?style=for-the-badge&logo=buy-me-a-coffee&logoColor=000000" alt="Buy Me a Coffee — rikyroky"></a>
</p>

> **Voluntary support only.** All contributions are completely optional, non-refundable, and go solely toward supporting
> independent development and research in free time. A donation does **not** purchase a product, license, service, early
> access, or technical support, and does **not** guarantee future updates, bug fixes, compatibility, or any specific
> feature. The source code and releases remain free under GPL-3.0 regardless of donations.

## Disclaimer, liability and rights

### No warranty and limitation of liability

This software is provided **"AS IS"**, without warranty of any kind, express or implied, including but not limited to
the warranties of merchantability, fitness for a particular purpose, stability, compatibility, or non-infringement, as
set out in sections 15–17 of the [GNU General Public License v3.0](LICENSE).

To the fullest extent permitted by applicable law, the author and contributors shall **not** be liable for any direct,
indirect, incidental, special, exemplary, or consequential damages arising from the use of, inability to use, or
modification of this software or its documentation — including, without limitation, console or hardware damage, bricking,
system database (`appinfo.db`) corruption or loss of apps, game crashes, loss or corruption of save data, voided
warranties, account bans or suspensions (including PSN), data loss, or personal injury. **You assume all risk and
responsibility** for deciding whether to download, build, install, or run any file from this repository or its releases.

### System modification & legal ownership

- **No technical support obligation:** this is a hobby project shared as-is. Issues may be opened for bug reports, but
  there is no guarantee of response, fixes, or updates.
- **Jailbroken console & database edits:** `vr-enable-eu.elf` modifies `/system_data/priv/mms/appinfo.db` (it attempts a
  backup to `/data/truevr/ps5-vi-vr/` first, which you should keep and verify yourself), and `ps5-vi-vr-eu.elf` patches
  process memory at runtime. Do not use it if you are not comfortable recovering a modified console.
- **Legitimate copy only:** this project does **not** include, distribute, or link to copyrighted game files (`eboot.bin`,
  assets, updates), PlayStation firmware files, decryption keys, jailbreak tools, or third-party commercial binaries
  (such as Lossless Scaling's `Lossless.dll`). You must own a legitimate copy of the game and any required software.
- **Local compliance:** you are solely responsible for complying with the laws of your jurisdiction and any applicable
  platform or software terms of service.

### AI-generated code

For full transparency: **I did not write a single line of code in this repository myself.** All code added or modified
for this project was generated with artificial intelligence, based on my ideas, direction, and real-world testing on
the headset. Because of this, subtle bugs, unexpected behavior, or untested edge cases are possible — review the code if
you care about what runs on your console, and keep the warranty/liability disclaimer above in mind.

### VR health and safety

Playing a flat-screen game converted to VR with motion-vector frame generation, alternate-eye rendering, automatic
camera switches, and motion controls can cause **motion sickness, nausea, dizziness, eye strain, headaches, or
disorientation**. Stop immediately if you feel uncomfortable and take frequent breaks. Use a clear physical play area
free of obstacles and breakable objects, especially when throwing punches or swinging your arms with Sense controllers.
If you have a history of photosensitive seizures, epilepsy, or balance/heart conditions, consult a physician before using
a VR headset. Do not let children or anyone unfamiliar with these risks use the mod without appropriate supervision.

### Unofficial project, trademarks and takedowns

**Unofficial, non-commercial, fan-made research project.** This repository is **not** affiliated with, sponsored by,
endorsed by, or connected in any way to **Rockstar Games**, **Take-Two Interactive**, **Sony Interactive Entertainment**,
or any other rightsholder. *Grand Theft Auto*, *GTA*, *GTA VI*, *Vice City*, *PlayStation*, *PS5*, *PS VR2*, *Sense*,
and *DualSense* are trademarks or registered trademarks of their respective owners. Short gameplay clips and screenshots
are shown solely to demonstrate the technical behavior of the mod; all rights in underlying game imagery belong to their
respective owners.

If you are a copyright or trademark owner (or authorized representative) and believe any content in this repository
infringes your rights, please open an issue in this repository or contact the maintainer through GitHub so it can be
promptly reviewed and removed.

### License and credits

The source code in this repository is licensed under [GPL-3.0](LICENSE). The projects and libraries it builds upon are
listed in [docs/CREDITS.md](docs/CREDITS.md). Anyone redistributing the code or compiled binaries, changed or not, must
comply with the GPL-3.0 (including providing the corresponding complete source code, preserving copyright/license
notices, and marking modifications).

The **TRUE VR** name, logo, icons, original artwork in `docs/img/` (excluding game imagery), and the text of this page
are not covered by the code license and may not be reused without written permission. Full terms are in
[NOTICE.md](NOTICE.md).

## Thanks

Thanks to **[thenayr](https://github.com/thenayr/vivr)**, whose open-source VR mod this one is derived from.
