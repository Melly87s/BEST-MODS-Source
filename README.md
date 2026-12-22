# BEST MODS source code (State of Decay 2)

Source code and build scripts for the BEST MODS pages on Nexus Mods, prepared for moderation review.
Author: MindaugasKiela. Target game build: Steam 16535856, Windows x64.

Mod concept, design and testing by MindaugasKiela. Code written with OpenAI Codex under his direction.
The Lithuanian translation was produced with a machine translation model, with some entries revised.

## What is here

| Nexus page | Folder | Output |
|---|---|---|
| [1766](https://www.nexusmods.com/stateofdecay2/mods/1766) Analog In-Game Clock | `BEST MODS - Analog In-Game Clock` | `d3d11.dll` |
| [1770](https://www.nexusmods.com/stateofdecay2/mods/1770) Natural Day and Night Cycle | `BEST MODS - Natural Day and Night Cycle` | `winmm.dll` |
| [1773](https://www.nexusmods.com/stateofdecay2/mods/1773) Precision Dot Crosshair | `BEST MODS - Precision Dot Crosshair` | `winhttp.dll`, PAK (asset edit, no build script here) |
| [1786](https://www.nexusmods.com/stateofdecay2/mods/1786) Vehicle Capacity and Damage Indicators | `BEST MODS - Vehicle Capacity and Damage Indicators` | `wininet.dll`, PAK |
| [1787](https://www.nexusmods.com/stateofdecay2/mods/1787) Survivor Playtime, MMORPG XP and Leveling | `BEST MODS - Survivor Playtime, MMORPG XP and Leveling` | `opengl32.dll` |
| [1807](https://www.nexusmods.com/stateofdecay2/mods/1807) Wide LED Flashlight | `BEST MODS - Wide LED Flashlight` | PAK |
| [1811](https://www.nexusmods.com/stateofdecay2/mods/1811) Survivor Specialization Rewards | `BEST MODS - Survivor Specialization Rewards` | `dbghelp.dll`, PAK |
| [1821](https://www.nexusmods.com/stateofdecay2/mods/1821) Lithuanian Localization | `BEST MODS - Lithuanian Localization` | PAK |
| [1824](https://www.nexusmods.com/stateofdecay2/mods/1824) Better UI HUD Information | `BEST MODS Better UI HUD Information` | `powrprof.dll` |

`BEST MODS - Better Home Light with electricity` is included for reference.

## How the DLLs work

Each DLL has the name of a Windows library, so the game loads it from its own folder. It forwards the original
exports to the real library and draws or changes the mod's feature inside the game. Some DLLs export network
function names (`winhttp.dll`, `wininet.dll`) only because they forward them for the game.

## Building the DLLs

Requirements: Python 3.10+, `pip install pefile ziglang`. Run from the repository root on Windows.
Keep the folder names unchanged, because the sources include shared headers by relative path.

Generate the forwarding tables from your own System32 libraries:

```
python tools/build_exports.py gen --module winmm
python tools/build_exports.py gen --module winhttp
python tools/build_exports.py gen --module wininet
python tools/build_exports.py gen --module opengl32
```

Then build (one line each):

```
python -m ziglang cc -target x86_64-windows-gnu -O2 -shared -s -o d3d11.dll "BEST MODS - Analog In-Game Clock/NativeClock.c" "BEST MODS - Analog In-Game Clock/NativeClock.def" -luser32

python -m ziglang cc -target x86_64-windows-gnu -O2 -shared -s -o winmm.dll "BEST MODS - Natural Day and Night Cycle/Cycle.c" gen/WinMM.s gen/WinMM.def -luser32

python -m ziglang cc -target x86_64-windows-gnu -O2 -shared -s -o winhttp.dll "BEST MODS - Precision Dot Crosshair/NativeReticle.c" "BEST MODS - Precision Dot Crosshair/Reticle.c" gen/WinHTTP.s gen/WinHTTP.def -luser32

python -m ziglang cc -target x86_64-windows-gnu -O2 -shared -s -o wininet.dll "BEST MODS - Vehicle Capacity and Damage Indicators/TrunkHud.c" gen/WinINet.s gen/WinINet.def -luser32

python -m ziglang cc -target x86_64-windows-gnu -O2 -shared -s -o opengl32.dll "BEST MODS - Survivor Playtime, MMORPG XP and Leveling/SurvivorExperience.c" gen/OpenGL32.s gen/OpenGL32.def -luser32 -lcrypt32

python -m ziglang cc -target x86_64-windows-gnu -O2 -shared -s -o powrprof.dll "BEST MODS Better UI HUD Information/BetterUiHud.c" "BEST MODS Better UI HUD Information/AccessControls.c" "BEST MODS Better UI HUD Information/HudHook.c" "BEST MODS Better UI HUD Information/PowerProfileForward.c" "BEST MODS Better UI HUD Information/powrprof.def" -luser32
```

These six commands were checked by cross-compiling. Builds are not byte-identical to the Nexus files, because
compiler version and options affect the output.

`dbghelp.dll` (Survivor Specialization Rewards) also needs the game's original `dbghelp.dll` and the headers
`RewardGroups.h` and `RewardPreviews.h`, which `build_rewards.py` generates from the game's assets. These are
not included because they come from the game.

In `Cycle.c` the title of the F10 panel was changed to "BEST MODS Settings" for version 1.5.4. Earlier published
files of that mod show the previous title. The rest of the code is unchanged.

## Building the PAK files

The Python scripts patch assets extracted from a licensed copy of the game. No game files are included.
Run a script with `--help` to see its inputs. Some scripts call the open-source `repak` tool.
