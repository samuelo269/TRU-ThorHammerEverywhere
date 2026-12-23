# TRU-ThorHammerEverywhere

A **Tomb Raider: Underworld** (PC) mod that lets Lara use **Thor's Hammer (Mjolnir) for the whole game**, from the very first level, and adds a few extras to make it more fun.

The mod is a runtime plugin (`.asi`). It patches the game in memory only, so **no game files are modified**.

## Features

- **Hammer from the start.** Thor's Hammer is added to Lara's inventory on new game, level start, save load and costume change.
- **Hammer everywhere.** Removes the per-level restriction, so the hammer can be equipped in every level.
- **Hammer bolt types.** Swap what the hammer shoots:
  - Lightning (default)
  - Natla's Fireball
  - Natla's Inferno: strong direct hit, smaller explosion
- **Power:** x1 / x3 / x10 damage for hits made with the hammer. Enemies and Lara's other weapons are not affected.
- **Slow motion** ("bullet time") toggle with selectable speed (25 / 35 / 50 / 70 %).
- **Debug enemy spawner:** Yeti / Viking / Mayan / Panther Thrall, Tiger, Mercenary. Handy for testing the hammer anywhere.
- **In-game overlay menu** (F7) to control everything; settings are saved automatically.

## Requirements

- Tomb Raider: Underworld, **Steam PC version 1.1** (`tru.exe`). Other versions are detected and left unpatched.
- An ASI loader. The recommended one is [TRLAU-menu-hook](https://github.com/TheIndra55/TRLAU-menu-hook), which ships a `binkw32.dll` proxy that loads `.asi` files.

## Installation

1. Install [TRLAU-menu-hook](https://github.com/TheIndra55/TRLAU-menu-hook) into the game folder (follow its instructions).
2. Copy `ThorHammerEverywhere.asi` and `ThorHammerEverywhere.ini` into the game folder (next to `tru.exe`).
3. Start the game. **Start a new game**, or load a save. The hammer is added automatically.

To uninstall, delete `ThorHammerEverywhere.asi` (and the `.ini` / `.log`).

## Controls

| Key | Action |
|-----|--------|
| **F7** | Open / close the mod menu |
| **1** | Cycle hammer bolt type |
| **2** | Cycle power |
| **3** | Toggle slow motion |
| **4** | Cycle slow-motion speed |
| **5** | Debug: cycle enemy type |
| **6** | Debug: spawn enemy in front of Lara |
| **7** | Give Thor's Hammer now |
| **F6** | Toggle slow motion (works without the menu) |

The number keys only act while the menu is open (the numpad works too).

## Configuration

`ThorHammerEverywhere.ini` (the menu writes these values for you):

```ini
[ThorHammer]
BoltType=0      ; 0 Lightning, 1 Natla's Fireball, 2 Natla's Inferno
Power=0         ; 0 x1, 1 x3, 2 x10
SpawnEnemy=0    ; 0 Yeti Thrall, 1 Viking Thrall, 2 Mayan Thrall, 3 Panther Thrall, 4 Tiger, 5 Mercenary
SlowMoSpeed=35  ; percent of normal speed
SlowMoKey=117   ; virtual-key code (117 = F6, 0 = disabled)
MenuKey=118     ; virtual-key code (118 = F7)
Log=1           ; write ThorHammerEverywhere.log next to the .asi
```

## Building from source

The mod is a single C file built as a 32-bit Windows DLL. The easiest toolchain is [Zig](https://ziglang.org/download/) (tested with 0.13.0):

```powershell
.\build.ps1                          # zig on PATH
.\build.ps1 -Zig C:\zig\zig.exe      # or explicit path
```

The output goes to `build\ThorHammerEverywhere.asi`. Any other 32-bit C compiler (MSVC x86, MinGW i686) works too; build `src\ThorHammerEverywhere.c` as a DLL and rename it to `.asi`.

## How it works

- Waits for the SteamStub-protected `tru.exe` to decrypt in memory, then verifies the code bytes before patching anything.
- Hooks the inventory initialisation and save-restore calls to give the hammer.
- NOPs the level-attribute check that blocks the hammer in most levels.
- Hooks the main game loop to:
  - draw the overlay menu;
  - rewrite the hammer's fire-mode data (projectile object and launch speed);
  - set the game's time dilation for slow motion.
- Hooks the damage calls to scale hits that come from Lara's hammer.

All addresses are for the Steam v1.1 executable; see the `ADDR_*` defines in the source.

## Known issues and tips

- Fireball explosions can hurt Lara. Power does not increase the damage she takes from them.
- x10 power may kill bosses faster than the game's scripts expect. Save first.
- There is no rapid fire: the hammer fires once per attack animation. See [TODO.md](TODO.md).
- If the hammer or HUD acts strangely on an old save, start a new game once.
- Very high frame rates (VSync off, 300+ FPS) can break the game's physics. Enabling VSync is recommended.
- Back up your saves before using mods.

## Credits

- [TheIndra55](https://github.com/TheIndra55) for TRLAU-menu-hook and the Tomb Raider modding research.
- Tomb Raider: Underworld © Crystal Dynamics / Eidos / Square Enix. This is an unofficial fan mod. No game code or assets are included.

## License

[MIT](LICENSE)
