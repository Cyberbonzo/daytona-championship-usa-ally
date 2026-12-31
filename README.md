# Daytona Championship USA — Ally companion

Version **0.2.0**. Community compatibility code for a user-supplied copy of the arcade game on ROG Ally running Bazzite.

This repository contains original companion source and documentation. Supply your own legally obtained game. Game data, executable files, third-party DLLs, artwork and saves are not distributed here. This project is not affiliated with the game's rights holders.

## Features

- Fullscreen 1920×1080, 16:9, with a 60 FPS limit.
- Offline single-player, free play and Very Easy difficulty (0); cabinet camera disabled.
- Analog steering, progressive center response, RT throttle, LT brake.
- Pause/resume with a controller menu and compensation for suspended game clocks.
- A custom stereo output queue for the original six-channel audio renderer: 48 kHz, six blocks of 512 samples, original music and effects preserved. This fixed audible distortion/stuttering in the tested installation.
- Numeric speed display in km/h and selection of the existing K/H label from the user's assets. The unit conversion is independent of the drift option.
- Rotating backups of native settings and score tables. No additional career or unlock system is implemented.

## Requirements

Tested with Bazzite, Python 3, SDL2, Pillow, GE-Proton11-20 and Steam Linux Runtime 4. At each launch the script looks for the newest installed GE-Proton 11 build with executable Proton and Wine files. It then checks Proton 11.0 and Proton Experimental as fallbacks. The selected path or a missing-runtime error is recorded in `logs/session.log`. This only affects this game. No system packages are installed.

For building the project's own DLL: a 32-bit MinGW-w64 compiler and Python `pefile`.

External cabinet compatibility: [Windows Arcade Loader v0.2](https://github.com/aderumier/windowsarcadeloader/releases/tag/v0.2), specifically `wal-loader.exe` and `wal_europar.dll`. Obtain it separately from its author, verify its published checksum, and follow its license. DSOAL is **not** required.

Supported original game executable SHA-256:

```
f5d6fa896a22ca05d31754b46afdfd5361ae5fe02c08803429f1f5d9e9010deb
```

## Prepare

1. Clone this repository into the desired installation directory.
2. Put your extracted game under `game/`, with `game/Daytona/`, `game/GameData/`, `game/ShellData/` and the remaining original folders intact. The supported original executable may be named `Daytona.exe`, `Daytona.exe.original` or `bkp.exe`.
3. Build the companion DLL:

   ```sh
   python3 source/build.py --cc i686-w64-mingw32-gcc
   ```

4. Prepare the supported executable and two external compatibility files:

   ```sh
   python3 source/prepare.py --wal-archive /path/to/windows-arcade-loader-v0.2.tar.gz
   ```

   If the two WAL files are already in `dependencias/`, omit the archive argument. Preparation preserves an existing modified executable before selecting the supported original. It also preserves the original English sprite archive before selecting the existing metric label.

5. Add `jogar.sh` as a non-Steam game. Use it as a native Linux shortcut; the script invokes Proton itself. Close other games before launching. Initial loading can take a few minutes.

## Controls

| Ally control | Action |
| --- | --- |
| Left stick | Steering |
| RT | Throttle / confirm |
| LT | Brake |
| A | Start |
| X / B / Y | Camera views |
| Menu | Pause / resume |
| A or B in pause menu | Resume |
| LB / RB | Shift commands; automatic transmission is the validated default |

Steering uses an 8% dead zone, exponent 1.7 and a 40 ms filter. Full steering authority is retained at the stick's endpoints. See `source/steering.py`.

## Optional Rolling Start drift

To enable the brake-tap drift on the supported local game, run this once from the installation root on Linux with GCC after building the companion DLL.

```sh
gcc -O2 -Wall -shared -fPIC source/rolling.c -lm -o dependencias/rolling.so
```

The launcher starts the helper whenever this library exists. Create an empty file named `rolling-drift.off` next to `jogar.sh` to disable it on the next launch. Remove the marker to re-enable it. The helper requires access to the local game process under the same user. Check `logs/drift.log` for attachment and transitions. No system security changes are required on the tested Ally.

In automatic transmission, enter above 144 km/h, tap LT past 18% and turn into the bend. You have 0.27 seconds after releasing LT to turn. Manual uses 9% and 0.42 seconds. The filtered steering input must exceed 36%. Hold RT and vary the left stick to adjust the slide. Unwind or countersteer to recover. Braking straight ahead stays available.

The drift and rear traction equations are adapted from Rolling Start by Tak-John Cheung under the MIT license. See [license](source/Rolling-Start-LICENSE.txt). Two 1/120 s steps are evaluated per observed motion update. The bridge applies bounded changes to the local player's tyre angles and heading during the slide and recovery. Daytona retains its longitudinal physics, collision handling and track geometry. This does not replace the entire vehicle simulation. The bridge checks both executable and physics data revisions. Only offline single-player is supported.

## Validation and limits

Tested on an actual Ally: boot, race, native 1080p presentation, metric speed display, controller bridge, pause/resume and the custom stereo queue. The user confirmed that the stereo replacement corrected the audible fault. Run the drift, steering and runtime selection tests on Linux with the following command.

```sh
python3 -m unittest discover -s source
```

Native score/configuration backups run periodically and when the launcher exits, retaining ten snapshots in `saves/`. Keep the native game files in place between sessions. Automatic restoration after corruption and persistent career unlocks are not provided.

All runtime hooks are revision-specific. The launcher verifies the original executable hash and the audio hook checks its entry bytes. Avoid applying these offsets to another build. The public project does not include private Steam registration or artwork tooling.

## License

The original companion code is MIT-licensed. External runtimes and user-supplied game files retain their respective licenses and rights.
