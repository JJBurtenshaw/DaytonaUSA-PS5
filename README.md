# Daytona PS5 Recomp

Run your own copy of the *Daytona USA* (1994, Sega Model 2) arcade ROMs natively on a jailbroken PS5.

This is a static recompiler, not an emulator. The game's CPU code is translated to C++ and compiled into a native PS5 program. That build happens **on your PS5**, from your ROMs, in about a minute. No game code or data is included in this project, and none is ever downloaded.

<p>
  <img src="docs/screenshots/title.png" width="49%" alt="Title screen">
  <img src="docs/screenshots/beginner.png" width="49%" alt="Beginner course">
  <img src="docs/screenshots/advanced.png" width="49%" alt="Advanced course">
  <img src="docs/screenshots/expert.png" width="49%" alt="Expert course">
</p>

*Running on a PS5, built on the console from the arcade ROMs.*

This project is not affiliated with or endorsed by SEGA. You must own the arcade ROMs you use.

## Features

- **Native PS5 code.** The arcade CPU code is recompiled to C++ and compiled for the PS5. Nothing is emulated at runtime.
- **5x internal resolution.** The 3D scene is rendered at five times the arcade resolution on the GPU with Vulkan, then scaled to your display.
- **4K output.** 3840×2160, 2560×1440 or 1920×1080, picking the highest your display supports.
- **Native arcade frame rate.** The game runs at the original 57.524 frames per second, not sped up to 60.
- **VRR support** for smooth presentation of the arcade frame rate on variable-refresh displays.
- **Widescreen**, with the original 4:3 presentation still available.
- All three courses: Beginner, Advanced and Expert.
- Native stereo audio, including the FM and PCM sound.
- DualSense analogue steering, acceleration and braking, with adjustable steering sensitivity and steering dead zone.
- **Logitech G29 steering wheel** with pedals, paddles and force feedback (see below).
- In-game pause and settings menu, with Graphics, Sound and Controls sections.
- Settings and arcade EEPROM data are saved between sessions.
- Free Play.

### Display settings

| Setting | Default |
| --- | --- |
| Widescreen (3D) | On |
| Wide background (2D) | On |
| Stretch to fill screen | Off |

### Steering wheel

1. Set the switch on a **Logitech G29** to **PS4/PS5** (or **PS4**, if yours has a separate position for it), plug it into the PS5 and let it finish its calibration spin.
2. **Press the wheel's PS button** and sign in as your user. Until then the PS5 doesn't give the wheel to a game.
3. **Turn the wheel a little.** The game finds it by itself, before or during a race, and its RPM lights come on for a second. The DualSense keeps working beside it.

| On the wheel | In the game |
| --- | --- |
| Wheel, gas and brake | Steering, gas and brake |
| Right and left paddle | Gear up and down |
| Cross, Circle, Square, Triangle | The four view buttons |
| Options | START |
| L3 or R3 | Pause menu |

**Settings > Controls** in the pause menu sets the rotation (270 degrees lock to lock by default) and the force feedback, and shows whether the wheel was found. If the wheel pulls the wrong way, turn on **Reverse force**. Don't run the WheelPad payload at the same time: it takes the wheel over and shows it as a DualSense.

## What you need

- A PS5 running a jailbreak with **ShadowMountPlus** (tested with 1.7beta12 on firmware 13.40; sound also works on 4.50 from 1.1.0).
- An FTP server on the PS5 (or ShadowMountPlus's file manager) to copy files.
- The MAME ROM sets `daytona.zip` and `daytona93.zip`. The builder finds each ROM by its CRC32 and SHA-256, so the zip and file names don't matter, and loose ROM files or extra zips are fine too.

## Install

1. Download `daytona-installer-<version>.zip` from Releases and unzip it on your PC.
2. Copy the `PPSA98638` folder to `/data/homebrew/` on the PS5.
3. Put your ROM zips (`daytona.zip` and `daytona93.zip`) in `/data/homebrew/PPSA98638/roms/`.
4. In ShadowMountPlus, rescan so **Daytona USA** appears on the home screen.
5. Start it. The first launch builds the game. A progress bar shows each step and the time left.
6. When it says **Done!**, press X to close, then start it again to play.

The build only runs once. Afterwards the same icon starts the game directly. Your original ROM zips are moved to `/data/daytona-rom-originals/`, and `roms/` keeps only the prepared `daytona93.zip` the game uses. The build log is at `/data/daytona-build-log.txt`.

## Troubleshooting

| Problem | Fix |
| --- | --- |
| The G29 isn't found | Press the wheel's PS button, sign in, turn the wheel a little and wait about 10 seconds. Check that its switch isn't on PC. If it still isn't found, `daytona-wheel-last.txt` in `/data/homebrew/PPSA98638/` says what the console reported. |
| "No Daytona ROMs found" | Put both ROM zips in `/data/homebrew/PPSA98638/roms/` and start again. |
| "Can't write to the PPSA98638 folder" | Your FTP upload copied read-only file modes. Set the folder to 777 (`chmod -R 777 /data/homebrew/PPSA98638`) and start again. |
| "Some ROMs are missing or wrong" | The screen lists each ROM that wasn't found, with the CRC32 it needs, and any file that has the right name but the wrong CRC or size. Add the missing ROMs (usually from the parent set `daytona.zip`, or a different dump) and start again. The full list is also in `/data/daytona-build-log.txt`. |
| "Can't start the game or app" (CE-107750-0) | Make sure `eboot.bin` and `sce_module/libc.prx` have permission 777 (execute bit set). Some FTP clients upload as 644. The builder sets this itself after a build. |

## How it works

On first launch the builder:

1. Finds each required ROM by CRC32 and SHA-256 across every zip and file in `roms/`, and merges them into one prepared `daytona93.zip`.
2. Translates the i960 main CPU, TGP geometry processor and 68000 sound CPU into C++ (26 files).
3. Compiles them with clang 18 at -O3 on six CPU cores, running inside the app.
4. Links them with LLD against the prebuilt runtime (renderer, audio, input).
5. Converts and signs the result as `eboot.bin`, and checks it against the expected hash.
6. Swaps the game in for the builder, deletes the build files, sets permissions, and verifies every installed file.

## Building from source

See `docs/BUILDING.md`. All source for the installer is in this repository: the builder app in `builder/`, the PS5 runtime in `ps5-runtime/`, and the pinned upstream recompiler and signing tool in `third_party/`.

## Licence

GPL-3.0-or-later. See `LICENSE`. Third-party components keep their own licences; see `THIRD_PARTY_NOTICES.md`.
