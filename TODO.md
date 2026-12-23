# TODO

See [CLAUDE.md](CLAUDE.md) for context, addresses and findings.

## Next release: v0.6.4 (cleanup after the v0.6.3 test)

Results from the v0.6.3 test:
- The enemy spawner works.
- The fire-rate probe found no cooldown timer.
- Power has no effect.
- Grenade gets stuck.
- The adrenaline fireball does more damage.

Tasks:
- [ ] **Bolt types:** keep only Lightning (71), Natla's Fireball (64) and the adrenaline fireball (792). Remove Grenade (78) from `g_bolts`.
- [ ] **Rename** "Natla's Fireball (Adrenaline)" to **"Natla's Inferno"** (chosen by the user) in the menu, INI comment and README.
  - Waiting for the user's choice between "Natla's Inferno", "Natla's Wrath" and "Empowered Fireball". Ask if not decided.
  - Existing INI `BoltType` indexes 0–2 stay valid; 3 (Grenade) must clamp to 0.
- [ ] **Remove Power:**
  - `g_powerLevels`, `g_power`, `kDamageOfs`, `FireOrig.damage`;
  - the damage writes in `ApplyBolt`;
  - the menu item, the INI key and the README.
- [ ] **Remove the fire-rate probe:** `StartProbe`, `UpdateProbe`, `FinishProbe`, `FormatDword`, the `g_probe*` globals, the menu item and the `UpdateProbe()` call. Drop `<stdlib.h>` if unused.
- [ ] **Fix spawn direction:** enemies currently appear behind Lara. In `SpawnEnemy`, use `pos[0] += sinf(yaw) * 350; pos[1] -= cosf(yaw) * 350;` and verify the rotation so the enemy faces Lara.
- [ ] Menu order after cleanup:
  1. Hammer bolts
  2. Slow motion
  3. Slow-motion speed
  4. Debug: enemy type
  5. Debug: spawn enemy
  6. Give Thor's Hammer now

  Update `info2` ("1-N select"), the `TextWidth("[N]")` width and the README controls table.
- [ ] Update `src/ThorHammerEverywhere.ini` and the user's game-folder INI: remove `Power`, keep the user's values.
- [ ] Bump `MOD_VERSION` to 0.6.4, build, install, have the user test, read the log.
- [ ] Update README (features, controls, config, known issues), commit and push.
- [ ] Package `ThorHammerEverywhere-v0.6.4.zip` for the user to upload as a GitHub Release.

## Ideas / future work

- [ ] **Rapid fire, done properly:** the hammer fires once per attack animation (no cooldown timer exists).
  - Investigate speeding up Lara's hammer attack animation, or re-triggering the fire state.
  - Starting points from the probe: player `+0x588`/`+0x58C`, hammer instance `+0x220`, inventory `+0x134`.
- [ ] **Hammer damage boost:** damage comes from the projectile object.
  - Find the damage field in `pr_thorbolt` / `pr_natla_fireball*` ObjectData (compare `pr_natla_fireball` vs `pr_natla_fireball_adren`, which does more damage). Then scale it at runtime.
- [ ] **More spawnable enemies:** check `objectlist.txt` plus `bigfile.py list` for existing `.drm` files (for example `bat_enemy`, `cat_panther`, `small_albino_spider`, sharks in water). Avoid bosses and scripted actors.
- [ ] Spawn several enemies at once, or a "horde" option.
- [ ] Chain lightning or multi-bolt (needs RE of the projectile spawn code).
- [ ] Use the hammer's concentrated fire mode settings (mode 1: speed 4000, `+0x70` = 2.0) for something fun.
- [ ] Separate mod: main/title menu lag (unmodded game issue; the game-loop hook doesn't run there).

## Known issues

- Old saves may have a broken HUD/hammer state; starting a new game fixes it.
- Very high FPS (VSync off) can break physics; recommend VSync.
