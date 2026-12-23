# CLAUDE.md: instructions for AI assistants

This file hands the project over to Claude (or any AI coding assistant). Read it fully before changing anything. Open tasks are in [TODO.md](TODO.md).

## Project

**TRU-ThorHammerEverywhere** is a runtime ASI plugin for **Tomb Raider: Underworld** (Steam PC v1.1, `tru.exe` built 2008-12-16).
- It gives Lara Thor's Hammer for the whole game and adds extras through an F7 overlay menu.
- The game exe is **never** modified on disk; all patches happen in memory at runtime.
- The ASI is loaded by [TRLAU-menu-hook](https://github.com/TheIndra55/TRLAU-menu-hook), which provides the `binkw32.dll` proxy, `TR8-Menu-Hook.asi` and its own F8 menu.

**Current version: 0.6.3** (`MOD_VERSION` in `src/ThorHammerEverywhere.c`).

## Working with the user

- The user (Samuel) **play-tests every build** and reports back. You cannot run the game yourself.
- After each build, tell the user exactly what to test and ask them to send `ThorHammerEverywhere.log`.
- The log is written next to the ASI in the game folder; you can read it directly.
- Keep answers short and in plain language; the user is not a reverse engineer.
- If the user says "analyze only", do not edit files.
- Recommend saving the game before testing experimental features.

## Paths (Windows, user's machine)

| What | Path |
|------|------|
| Game folder | `D:\Steam\steamapps\common\Tomb Raider Underworld` |
| Workspace | `D:\TRU-Modding` |
| This repo | `D:\TRU-Modding\repo` |
| Old dev copy of source (pre-repo, keep in sync or ignore) | `D:\TRU-Modding\src\ThorHammerEverywhere` |
| Zig toolchain | `D:\TRU-Modding\toolchain\zig-windows-x86_64-0.13.0\zig.exe` |
| Decrypted exe image (base 0x400000, for disassembly) | `D:\TRU-Modding\tools\tru_image.bin` |
| Full linear disassembly cache (pickle of `(addr, mnemonic, op_str)`) | `D:\TRU-Modding\tools\alldis.pkl` |
| Bigfile tool | `D:\TRU-Modding\tools\bigfile.py` (`--filelist=filelist_tru.txt <bigfile.000> list`) |
| DRM section parser | `D:\TRU-Modding\tools\drm.py` |
| Object id → name list | `D:\TRU-Modding\tools\objectlist.txt` |
| Extracted weapon DRMs | `D:\TRU-Modding\tools\weapons\` |
| TRLAU-menu-hook source (great RE reference, TR8 = Underworld) | `D:\TRU-Modding\downloads\menuhook-src` |
| Registry backup (graphics settings) | `D:\TRU-Modding\backup\TRU_Graphics_before_v06.reg` |

Python with `capstone` is installed and is used for disassembly.

**Never commit** game files, `tru_image.bin`, extracted DRMs or anything copyrighted. Only our own code goes in the repo.

## Build, install and test

```powershell
cd D:\TRU-Modding\repo
.\build.ps1 -Zig D:\TRU-Modding\toolchain\zig-windows-x86_64-0.13.0\zig.exe
# -> build\ThorHammerEverywhere.asi  (zig cc -target x86-windows-gnu -O2 -shared -s -Wall)
```

Install steps:
1. Check that the game is **not running** (`Get-Process tru`). The ASI is locked while it runs.
2. Copy `build\ThorHammerEverywhere.asi` to the game folder.
3. **Preserve the user's INI values.** Merge the new template keys with the existing `ThorHammerEverywhere.ini` in the game folder; never just overwrite it.
4. Bump `MOD_VERSION` for every build you hand to the user.

Release: zip the `.asi` and `.ini` (for example `D:\TRU-Modding\release\ThorHammerEverywhere-vX.Y.Z.zip`). The `gh` CLI is not installed, so the user uploads releases manually.

Git: commits go to `master` at https://github.com/samuelo269/TRU-ThorHammerEverywhere. The repo uses the SHA-256 object format.

## Code conventions

- Single C file, Win32 only, no CRT tricks.
- **thiscall** game functions are called through `__fastcall` pointers (`ecx` = this, `edx` = dummy).
- **Hooks** rewrite `call rel32` sites (`PatchCall`).
  - Before any patch, verify the original bytes with `Matches()`. On mismatch, log and skip; never patch blindly.
- `PatchThread` waits for the SteamStub-encrypted exe to decrypt (it polls for the bytes `53 56 57 8B D9` at `0x7198D0`), then installs the hooks.
- Per-frame logic runs in `Hook_GameLoop`, after the original `GAMELOOP_Process`:
  - `HandleInput`;
  - `ApplySlowMo`;
  - `ApplyBolt` every 10 frames;
  - `RemoveBannedWeapon` every 30 frames;
  - `DrawMenu`.
  - `GAMELOOP_Process` is **not** called on the title/main menu.
- Logging: `Log()` writes to the log file; `Status()` logs and also shows the message in the F7 menu for 6 s. The status line is only visible while the menu is open.
- Keep the menu enum (`M_*`), `RunMenuItem`, the `DrawMenu` rows and the README controls table in sync.
- Settings are saved to the INI immediately via `SaveIniInt` and read in `DllMain`.

## Reverse-engineering reference (Steam v1.1)

### Functions
| Address | Function |
|---------|----------|
| `0x7198D0` | `Inventory::InitFromLists(lists)`; hooked at call sites `0x7200FB`, `0x720116` |
| `0x715EF0` | `Inventory::RestoreFromSave()`; hooked at call site `0x720130` |
| `0x716130` | `Inventory::GiveWeapon(objId, 1, 0)` (thiscall, busy-waits for the object to load) |
| `0x6E7B90` | `Inventory::GetWeapon(slot, hand)` → weapon Instance* |
| `0x6E7C10` | `Inventory::RemoveWeapon(slot)` |
| `0x5BF770` | `OBTABLE_GetObjectID(name)`, cdecl |
| `0x5BF2D0` | `GetLoadedObject(id)` → Object* or NULL, cdecl |
| `0x5C1730` | `RequestObject(id, -1)`, async → object-table entry |
| `0x5C17D0` | `STREAM_GetObjectTrackerByName(name)` → ObjectTracker* |
| `0x5C1DA0` | `STREAM_PollLoadQueue()` → bool |
| `0x5BD0F0` | `INSTANCE_BirthObjectNoParent(unitId, pos*, rot*, intro*, Object*, modelNum, initEffects)` |
| `0x5DFBE0` | `GAMELOOP_Process(GameTracker*)`; only call site `0x5E0000` (hooked) |
| `0x474C90` / `0x476BC0` / `0x475870` / `0x4758C0` | Font: SetCursor / PrintFormatted(text, backdrop) / GetHeight / GetTextWidth |

### Patches
- `0x6F5E05`: `74 0E` → `90 90` removes the per-level "hammer allowed" check (level attribute `0x40C`).

### Globals
| Address | Meaning |
|---------|---------|
| `0xE7F088` | GameTracker. `+0x0C` playerInstance (Lara Instance*), `+0xC0` StreamUnitID |
| `0xE7F1D0` | `timeDilation` float (1.0 = normal); used for slow motion |
| `0xFADB58` | Player object pointer. `+0x500` → Inventory*, `+0x50D` = current weapon slot (s8) |
| `0xDB7400` | Object table: 0xCC entries × 0x24 bytes (`+8` Object*, `+0xC` s16 id, `+0xE` s16 status, 2 = loaded) |
| `0x9DE6D4` | Main Font*. `0x9CE6C0` text colour 0xAABBGGRR (alpha 0x80 = opaque) |
| `0x9DE6D0` / `0x9CE6A0` / `0x9CE6C8` / `0x9CE6B0` | Font backdrop box minX / minY / maxX / maxY |

### Structures
- **Instance (TR8):**
  - `+0x10` Object*;
  - `+0x20` position (x, y, z, w; 16-byte aligned);
  - `+0x30` rotation (Euler radians, z = heading);
  - `+0x50` data.
- **Object:** `+0x00` → ObjectData*; `+0x60` name (char*).
- **Hammer fire modes:**
  - Located in hammer ObjectData at `+0xD94` and `+0xE70`; the weapon block is `[ObjectData+0xC8]`.
  - Found at runtime by `ScanFireModes`.
  - Layout:
    - `u8 0xFF`, `u8 mode (<16)`;
    - `u16 projectile @+2`, `u16 concentratedProjectile @+4` (always equal);
    - `float speed @+0x0C`: hammer 0 = instant lightning, mode 1 = 4000;
    - `+0x14` range;
    - `+0x18..+0x28` and `+0x68/+0x6C`: purpose unknown (see dead ends).
- **Projectile object ids:** thorbolt 71, Natla fireball 64, Natla fireball adrenaline 792, grenade 78, spear 65. Writing these into the fire mode swaps the hammer's projectile.

### Spawning enemies (works)
1. `STREAM_GetObjectTrackerByName(name)`.
2. Loop `STREAM_PollLoadQueue()` until tracker status == 2.
3. `INSTANCE_BirthObjectNoParent(GT->StreamUnitID, &pos, &rot, NULL, tracker->object, 0, 1)`.

Notes:
- **Forward direction:** v0.6.3 uses `pos += (-sin(yaw), +cos(yaw)) * 350`, which puts the enemy *behind* Lara. Flip the signs.
- Verified objects: `yeti_thrall`, `viking_thrall`, `mayan_thrall`, `panther_thrall`, `tiger`, `merc_deux`.

## Confirmed findings and dead ends (do not repeat)

- **Natla's Fireball as a weapon** (`wp_natla_fireball`) crashes: it has no Lara-compatible model. `RemoveBannedWeapon` strips it from old saves.
- **Spear projectile** (65) fired from the hammer does nothing. Removed.
- **Grenade projectile** (78) gets stuck; it needs the grenade-throw arc code. To be removed.
- **Natla fireballs** (64, 792) work well with speed 2500. The adrenaline version does visibly more damage, so **damage lives in the projectile object, not the hammer fire mode**.
- **"Power"** (multiplying fire-mode floats `+0x18/+0x20/+0x24/+0x28`) has **no effect**. To be removed.
- **"Rapid fire"** (multiplying `+0x68/+0x6C`) has **no effect**. Removed in 0.6.3.
  - The memory probe (v0.6.3, F7 → 8) found **no cooldown timer**. Holding fire produced one attack and only one-shot state changes:
    - player `+0x588` 0→15, `+0x58C` 0→8;
    - hammer instance `+0x220` 0x1F0001→0x50001;
    - inventory `+0x134` -1→2.
  - Conclusion: the hammer fires once per attack animation. A real rapid fire would need animation speed or state-machine work.
- **Infinite ammo** was removed (not needed; the hammer has no ammo).
- **Main/title menu lag** exists in the unmodded game. Our game-loop hook doesn't run there. The user asked to leave it for a separate mod.
  - PCGamingWiki registry tweaks were applied (`DisableDynamicTextures=0`, `DontDeferShaderCreation=0`).
- With VSync off the game ran at 350–800 FPS. High FPS can break physics, so recommend VSync.
- Old saves can carry a broken HUD state; starting a new game fixed hammer/HUD flicker.
