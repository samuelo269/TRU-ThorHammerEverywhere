# TODO

See [CLAUDE.md](CLAUDE.md) for context, addresses and findings.

## v0.6.5: release candidate

User-tested in 0.6.4: all bolt types, and Power on lightning (log: 1000 -> 3000 / 10000). Bolts per shot removed in 0.6.5.

- [ ] Quick check: Power with a single Inferno shot at an enemy should log `Power: hit ...` as well as `Power: explosion ...`.
- [ ] User uploads `ThorHammerEverywhere-v0.6.5.zip` as a GitHub Release.

## Ideas / future work

- [ ] **Rapid fire, done properly:** the hammer fires once per attack animation (no cooldown timer exists).
  - Investigate speeding up Lara's hammer attack animation, or re-triggering the fire state.
  - Starting points from the probe: player `+0x588`/`+0x58C`, hammer instance `+0x220`, inventory `+0x134`.
- [ ] **More spawnable enemies:** check `objectlist.txt` plus `bigfile.py list` for existing `.drm` files (for example `bat_enemy`, `cat_panther`, `small_albino_spider`, sharks in water). Avoid bosses and scripted actors.
- [ ] Spawn several enemies at once, or a "horde" option.
- [ ] Chain lightning.
- [ ] Option: no self-damage from Lara's own fireballs (`Hook_ExplosionHitsLara`).
- [ ] Use the hammer's concentrated fire mode settings (mode 1: speed 4000, `+0x70` = 2.0) for something fun.
- [ ] Separate mod: main/title menu lag (unmodded game issue; the game-loop hook doesn't run there).

## Known issues

- Old saves may have a broken HUD/hammer state; starting a new game fixes it.
- Very high FPS (VSync off) can break physics; recommend VSync.
