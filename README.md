# 4PlayersCoop for GTA VI

Experience GTA VI Story Mode with up to three friends through shared-screen cooperative gameplay. Play locally on the same PC or remotely using input-streaming tools, without dedicated multiplayer servers.

**4PlayersCoop v2.0.0 for VODKA v0.7.3.** Choose the matching version on [GitHub Releases](https://github.com/vyksav/4PlayersCoop/releases) before installing.

> **Using LarpCity 1.2.4?** `v2.0.0` targets **VODKA v0.7.3** (the successor to LARP) and is **not compatible with LARP v1.2.4**. If you still play on LarpCity 1.2.4, use [4PlayersCoop v1.1.0](https://github.com/vyksav/4PlayersCoop/releases/tag/v1.1.0).

> **LAN fork (experimental).** This fork adds a **LAN** page to the F8 menu so players on the same network can host, find and join each other, with each PC running its own game and showing the others as stand-in characters. It is untested in the real game. See [how to build and use it](#lan-mode-this-fork-experimental) and [docs/LAN.md](docs/LAN.md). The original project is [vyksav/4PlayersCoop](https://github.com/vyksav/4PlayersCoop).

[Screenshots & video](#screenshots--gameplay-video) · [Installation](#clean-installation) · [Upgrading from v1.1.0](#upgrading-from-v110-larpcity-124) · [Full controls](CONTROLS.md) · [Changelog](CHANGELOG.md) · [Support](#support-and-bug-reports)

![Shared-screen co-op in GTA VI Story Mode](docs/GTAVI-Coop-Image1.jpg)

Version 2.0.0 migrates 4PlayersCoop to **VODKA v0.7.3** with native PlayStation HID + XInput multi-controller routing, idle overlay optimization, Story Character skin swapping, improved NPC appearance borrowing (**Beta**), driver-owned vehicle camera control, P2–P4 NPC carjacking, passenger seat hold with voluntary wheel shuffle, and isolated pause controls. See the [changelog](CHANGELOG.md) for the full list of changes.

## Screenshots & Gameplay Video

| Story Characters & NPC Skins (Beta) | In-Game Co-op Menu & Health/Ammo HUD |
| :---: | :---: |
| ![Four players with custom Story Character and NPC skins](docs/GTAVI-Coop-Image4.jpg) | ![4PlayersCoop menu with four active players and health/ammo HUD](docs/GTAVI-Coop-Image5.jpg) |

| Dynamic Camera & Co-op Auto-Aim | Beach Co-op & Classic Menu View |
| :---: | :---: |
| ![Dynamic camera with P2 auto-aim reticle and side HUD](docs/GTAVI-Coop-Image6.jpg) | ![Four players on the beach in co-op](docs/GTAVI-Coop-Image2.jpg) |

[Close-up of the main Co-op Menu](docs/GTAVI-Coop-Image3.jpg)

### Gameplay Demo Video (v1.0.0)

[![Watch 4PlayersCoop v1.0.0 gameplay demo on YouTube](https://img.youtube.com/vi/LuQS2LR_EJQ/maxresdefault.jpg)](https://www.youtube.com/watch?v=LuQS2LR_EJQ)

> **Note:** This video showcases the **first release (`v1.0.0`)**. The mod has since been updated through **v2.0.0** with major additions including **VODKA v0.7.3** migration, native PlayStation HID controllers, Story Character & NPC (Beta) skin swapping, driver-owned vehicle camera control, P2–P4 NPC carjacking, passenger seat hold with voluntary wheel shuffle, isolated pause controls, overhead and side Health & Ammo HUD, Friendly Fire, infinite ammo, and teammate revival.

## Features

- Local co-op for 2, 3 or 4 players on **VODKA v0.7.3** (`x86-64-v3`, fat LTO).
- Automatic dynamic shared camera with live movement while the Co-op Menu is open.
- Simultaneous **XInput + native PlayStation HID** (DualShock 4 / DualSense) and keyboard/mouse input routing with individual slot assignments.
- Isolated pause control: only **P1** (on P1's assigned device) and **Keyboard** (`Esc` / `P`) can pause the game; P2–P4 controllers cannot accidentally trigger pause.
- Independent combat, target selection (`Q`/`E` or right-stick flick), individual loadouts, shared or individual pickups, customizable health bars, ammo display, optional infinite ammo, configurable Friendly Fire, and manual or automatic teammate revival.
- Cooperative driving:
  - Whoever drives the vehicle (P1–P4) moves the vehicle camera (`Right Stick` / `Mouse` + `Look Behind`); P1 keeps free-aim camera control while aiming out the window.
  - P2–P4 carjack NPC drivers out of occupied vehicles just like P1, while always boarding ally-driven vehicles as passengers.
  - Passengers stay seated when the driver exits and can move voluntarily to an empty driver seat by pressing accelerate (`W` or `RT`/`R2`).
- **Story Characters** skin selector (Jason, Lucia and story characters available at your story point) with accurate default protagonist labels.
- **Change appearance (NPC) [Beta]**: transforms a clone into a nearby or aimed NPC in-place at the clone's position (experimental).
- In-game co-op menu with keyboard and controller support.

## Requirements and compatibility

| Component | What you need |
| --- | --- |
| Platform | Windows 10/11 x64 on an **x86-64-v3 (AVX2)** CPU with a working **VODKA v0.7.3** installation (portable or installed) and its runtime prerequisites (D3D12 Agility SDK, DLSS/FSR/XeSS as configured) |
| Game | Your own GTA VI Xbox Series build `1.0.2.1` with `game_scarlett_master.exe` (PE timestamp `1794606036`) |
| Host baseline | **VODKA v0.7.3** (`bd9b7c28`). Not compatible with LARP v1.2.4 (use `v1.1.0` for LARP) or other unverified VODKA versions/forks. |
| Input | One device per simultaneous player. Keyboard and mouse count as one device. Supports Xbox/XInput and native USB/Bluetooth PlayStation controllers simultaneously. See [controller mappings](CONTROLS.md). |

Co-op runs in offline Story Mode. Everyone shares one view. Remote desktop tools such as Parsec can stream the host's session and forward inputs. Assign each guest only their own device. The mod has no built-in network multiplayer or split-screen.

> **Why Play-Coop.cmd instead of VODKA's built-in Mods tab?** 4PlayersCoop requires host-level patches compiled into `vodka-coop.exe` (independent multi-controller sampling before merging, driver vehicle camera routing, pause isolation, ScriptHook VI hosted startup, and reserving the scene camera publication for the shared co-op camera). Always launch co-op through **Play-Coop.cmd** with the standard VODKA launcher closed.

## Clean installation

1. Set up **VODKA v0.7.3** (portable ZIP or Windows installer) in its own folder. Open **VODKA Launcher** once, configure your game folder (`game_scarlett_master.exe`), install the recommended runtimes (`D3D12`, `DLSS`/`FSR`, etc.), confirm that Story Mode starts, and then **close both the game and VODKA Launcher**.
2. Download `4PlayersCoop-v2.0.0-Windows-x64.zip` and the release's `SHA256SUMS.txt` from [GitHub Releases](https://github.com/vyksav/4PlayersCoop/releases). In PowerShell, run `Get-FileHash .\4PlayersCoop-v2.0.0-Windows-x64.zip -Algorithm SHA256` and compare the result with the ZIP's entry. Stop if they differ.
3. Extract the **entire Windows ZIP** directly into your **VODKA v0.7.3** folder (beside `vodka.exe` and `vodka-launcher.exe`). You should see `Play-Coop.cmd`, `vodka-coop.exe`, `PROVENANCE.json`, `SHA256SUMS.txt`, `scripts/`, and `runtime/` beside `vodka.exe`. Keep the downloaded outer checksum file elsewhere.
4. Make sure `vodka.exe` and `vodka-launcher.exe` are closed, then run **Play-Coop.cmd**. Once you can move in Story Mode, press **F8** (or **RB/R1 + D-pad Left** / **L3 + R3**) and select **P2 → Create P2**.

`Play-Coop.cmd` reads your VODKA `launcher-config.json` automatically (portable folder first, then `%APPDATA%\app.skuza.vodka\launcher-config.json`) so your game path, saves, shader cache, resolution, DLSS/FSR/XeSS/Streamline/MFG settings, and bindings carry over automatically. It also verifies `vodka-coop.exe`, `runtime/shvi/shvi_core.dll`, and `runtime/shvi/plugins/story_probe.asi` against both `SHA256SUMS.txt` and `PROVENANCE.json` on every launch.

To verify your paths and hashes without starting the game, run:

```powershell
.\Play-Coop.cmd -Check
```

## Upgrading from v1.1.0 (LarpCity 1.2.4)

1. Close LARP / VODKA completely and back up your old `profile/` folder (saves and `coop-input.cfg`) and `runtime/shvi/coop.ini` outside the destination.
2. Set up a fresh **VODKA v0.7.3** folder (never extract VODKA files on top of an old LarpCity folder or reuse old LARP shader caches).
3. Use VODKA Launcher's **PC Setup** page to import your LarpCity saves (or copy your save files into VODKA's `data/7952987A/saves/` folder), verify Story Mode loads cleanly, and close VODKA Launcher.
4. Extract `4PlayersCoop-v2.0.0-Windows-x64.zip` into the VODKA v0.7.3 folder and transfer your preferred settings into `runtime/shvi/coop.ini` (leaving new keys/defaults intact).
5. Launch via **Play-Coop.cmd**, reassign devices in **F8 → P1 / P2–P4 → Device** if needed (assignments save to `coop-input.cfg` inside VODKA's `data` directory), and confirm your save works.

## Mod Menu and configuration

P1 controls the protagonist. Each friend controls a separate character (a **clone**) in slots P2–P4. Use **Testing** to try multiple characters with one device.

Open **F8 → P1 → Device** to choose your input. Create each teammate from their own page, then choose **Device** there. If a device is reserved, change its current owner's assignment first. **Reunite team** brings teammates back to P1.

**Dynamic camera** starts with the first clone and restores the original view when the last one is removed. You can toggle it at any time in the menu or with **F6** / **Ctrl+6** (**Shift+F6** keeps VODKA's cursor lock shortcut). Under **Weapons & pickups**, choose individual or team pickups. Use a player's **Weapon** page for a specific loadout, **Story Characters** to swap between story models (Jason, Lucia, and unlocked story characters), or **Change appearance (NPC) [Beta]** to borrow a nearby or aimed NPC's appearance in-place.

The menu saves these preferences to `runtime/shvi/coop.ini`. Close the game before editing by hand.

| Menu option | Default | Effect |
| --- | --- | --- |
| Health Bars | `health_bars = both` | Choose `hud`, `overhead`, `both` or `off`. Tags remain when bars are off. |
| Ammo Display | `ammo_display = on` | Show total ammo and reload status independently of health bars. |
| Friendly Fire | `friendly_fire = off` | Enable teammate damage and co-op targeting with `on`. |
| Infinite Ammo | `infinite_ammo = off` | Give P2–P4 unlimited reserve with normal reloads using `on`. |
| P2-P4 Revive | `clone_revive = manual` | Choose **Revive** on the downed player's page or set `auto` for a five-second delay. |

## LAN mode (this fork, experimental)

LAN mode lets friends on the same network see each other. **Each PC runs its own copy of the game and its own save**, and the other players appear as stand-in characters that walk where they walk. It does not share the world, vehicles, NPCs, damage, missions or story progress, so everyone should stay in the same area of the map. It has **not been tested in the real game yet**: please report problems with the log lines described below.

### 1. Get a build that includes LAN

This fork publishes source only, so you must build it. The official release ZIP does not contain LAN mode.

- **Full build (recommended).** Follow [BUILD.md](BUILD.md). From the checkout root the validation workflow produces a ZIP containing `vodka-coop.exe`, `shvi_core.dll` and `story_probe.asi` with matching hashes:
  ~~~powershell
  $work = Join-Path $PWD 'probe/build/validation'
  python -B scripts/package-release.py --work $work
  ~~~
  Install the resulting ZIP over a VODKA v0.7.3 folder exactly as in [Clean installation](#clean-installation).
- **Plugin only (easiest).** Download `4PlayerCoop-LAN-*-plugin.zip` from the [Releases](https://github.com/D3T3F/4PlayerCoop-LAN/releases) page of this fork. It replaces only `story_probe.asi` in an existing official v2.0.2 install. Close VODKA and the game, extract the ZIP, then run it against your VODKA v0.7.3 folder (the one with `Play-Coop.cmd`):
  ~~~powershell
  powershell -ExecutionPolicy Bypass -File .\Install-LanPlugin.ps1 -VodkaDir "C:\path\to\vodka-0.7.3"
  ~~~
  The script backs up the original files, installs the plugin, updates the hashes in `SHA256SUMS.txt` and `PROVENANCE.json` (without that `Play-Coop.cmd` refuses to start) and adds the LAN keys to `coop.ini`. To undo, run it again with `-Restore`. The same script is in `scripts/Install-LanPlugin.ps1` if you build the plugin yourself.

### 2. Configure

Open `runtime/shvi/coop.ini` on **every** PC and set the same room code, plus a different name on each:

~~~ini
net_code = our-room
net_name = Alice
~~~

An empty `net_code` makes an open room that anyone on the network can join. The code only separates rooms and is **not** encryption, so use LAN mode on networks you trust. Leave `net_mode = off`: the menu starts the session.

### 3. Play

1. Start the game on every PC with `Play-Coop.cmd` and wait until your character is controllable in Story Mode.
2. Press **F8** to open the 4 PLAYERS CO-OP menu and open **LAN** (the last row).
3. One player picks **Host a game**. The page shows this PC's address.
4. The other players pick **Find games on the network** and select the host in the list (`Name  address  players/4`). The search lasts about 8 seconds and can be repeated.
5. When the status shows **Connected**, the other players appear next to where they are on their own map. **Stop hosting** or **Disconnect** ends the session. The limit is 4 players: the host plus 3.

### Troubleshooting

- **Allow the port.** The host must accept inbound UDP port `27960` (Windows Firewall will usually ask the first time; allow private networks).
- **No games found.** Some routers and Wi-Fi networks block broadcasts ("client isolation"). Set `net_host = <host IP>` in `coop.ini` on the joining PC and use **Join saved address** in the LAN page.
- **Sandboxie.** The sandbox must be allowed to use the network and to broadcast.
- **Reporting bugs.** Send the lines starting with `story_probe: LAN` from `runtime/shvi/shvi.log`, plus which step failed.

More detail and how it works: [docs/LAN.md](docs/LAN.md).

## Controls at a glance

| Action | Keyboard and mouse | Xbox / PlayStation |
| --- | --- | --- |
| Toggle Co-op menu | F8 | RB / R1 + D-pad Left, or L3 + R3 |
| Toggle Dynamic camera | F6 or Ctrl+6 | Via Co-op menu |
| Toggle VODKA cursor lock / settings | Shift+F6 / F10 | — |
| Pause game | Esc or P (always allowed) | Start / Options (**P1 only**) |
| Select / back in menu | Enter / Backspace | A / B or Cross / Circle |
| Move | W A S D | Left stick |
| Aim / fire | Right / left mouse button | LT / RT or L2 / R2 |
| Cycle weapon (P2–P4) | Tab | LB / L1 |
| Switch targets while aiming | Q / E | Flick right stick |
| Enter, carjack NPC, or exit vehicle | F | Y / Triangle |
| Move passenger to empty driver seat | W (from front passenger seat) | RT / R2 (from front passenger seat) |

See the **[full controls guide](CONTROLS.md)** for P1 camera modes, P2–P4 mappings, driver camera control, vehicle boarding, Testing and fallback shortcuts.

## Known Issues & Limitations

- **Change appearance (NPC) is Beta**: borrowing an ambient NPC's appearance is much more stable in v2.0.0 (no longer deadlocks on VODKA and transforms in-place), but NPC entities can still exhibit occasional animation, vehicle, or AI quirks. Keep the default protagonist or **Story Characters** models for the most predictable experience.
- **Story Characters** depends on your current story progress and some non-protagonist characters may show missing textures in early chapters.
- **First-person FOV override**: VODKA's custom first-person FOV hook is automatically disabled while 4PlayersCoop is loaded so ScriptHook VI can safely own the shared scene camera. Stock VODKA (`vodka.exe` / `vodka-launcher.exe`) retains it.
- **Native PlayStation controllers**: when using DualShock 4 or DualSense directly over USB/Bluetooth, avoid running third-party virtual Xbox remappers (such as DS4Windows exposing a duplicate XInput pad) at the same time, or one controller may appear twice. Adaptive trigger/haptic effects remain disabled in co-op for input stability.
- **P2–P4 scope**: clones implement a focused subset of native actions; police response and wanted levels have no dedicated shared co-op system.
- **Ammo Display** shows the total for the equipped ammo type rather than a magazine/reserve split and hides when the game cannot report it.
- **AMD / Intel GPUs**: follows VODKA v0.7.3's GPU support matrix (NVIDIA RTX tested; AMD Radeon RDNA 2+ experimental).

## Development Roadmap

| Feature | Status |
|---|---|
| Migration from LARP to VODKA | Done (v2.0.0) |
| AMD GPU Support | Experimental (via VODKA) |
| Expanded Character Customization | In Progress (Story Characters + NPC Beta) |
| Split-screen Support | Planned |
| Online Multiplayer | Planned |
| Co-op Police & Wanted System | Under Research |
| Performance & Stability Improvements | Ongoing |
| Dedicated Co-op Launcher | Under Consideration |

Plans depend on technical feasibility and community feedback. There are no promised dates.

## Support and bug reports

Use [GitHub Issues](https://github.com/vyksav/4PlayersCoop/issues) for technical support and bug reports. Include the mod version (`v2.0.0`), VODKA version (`v0.7.3`), game build, GPU and driver, player count, device assignments, steps to reproduce, expected and actual results, and how often it happens.

Attach relevant excerpts from `runtime/logs/play-coop-*.out.log`, `runtime/logs/play-coop-*.err.log`, and `runtime/logs/play-coop-*.shvi.log` (or `runtime/shvi/shvi.log`). Remove personal paths and identifiers first.

Follow [@vyksav on X](https://x.com/vyksav) for updates. Get compiled downloads and matching Corresponding Source from [GitHub Releases](https://github.com/vyksav/4PlayersCoop/releases).

## Credits and licenses

Created by [@vyksav](https://x.com/vyksav) with contributions from the community. Thanks to the VODKA (`skuza`), LarpCity / LARP, CNF LARP, VIctory and ScriptHook VI contributors.

Project code is licensed under [GPL-3.0-or-later](LICENSE). See [third-party notices and credits](THIRD_PARTY_NOTICES.md) for upstream licenses, including VODKA, libdeflate, Opus, Rust dependencies, and NativeDB attribution. See [BUILD.md](BUILD.md) for Corresponding Source and [CONTRIBUTING.md](CONTRIBUTING.md) to contribute.

This independent project contains no proprietary game files and is not affiliated with or endorsed by Rockstar Games or Take-Two Interactive.
