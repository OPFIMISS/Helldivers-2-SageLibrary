# Offline Field Query Tool (Archived Homepage)

This preserves the original usage guide and historical notes. See the [Skill index](../skills/README.md) for navigation. Run commands from the repository root.

[简体中文](field-query.md) · [Bingus Shared Loader](https://github.com/CowboyBingus/BingusSharedLoader)

A small **read-only** field finder for Helldivers 2 mod authors and AI agents. Build a local SQLite index once; then query resource names, 64-bit resource hashes, damage IDs, or projectile IDs through JSON CLI output or an optional MCP tool. Requires Python 3.10+; the CLI uses only the standard library. The repository ships **no game data**, cannot automatically decode newly wrapped game files, and never writes to the game process.

> **Lua MOD prerequisite:** Searching the index does **not** require Bingus. To develop/run the Lua mods described by this skill, install [BingusSharedLoader](https://github.com/CowboyBingus/BingusSharedLoader). It loads Lua addons; it is **not** a general-purpose game-field API. Match your loader and game versions.

## Static fields and projectiles: DBS-2 example

**A separate 15-round automatic mode is under investigation and is not part of the four-shell addon.** Changing the fire-rate or mode enum alone cannot create an independent magazine. Both DBS-2 and Stoker have underbarrel model sockets, but the child-entity binding, switching behavior and network synchronization still require verification.

Index your own decoded entities and run `python sagelib.py search 0x72170A55A1F37FF1`. In the verified build, `WeaponRoundsComponentData` maps this resource at offset 624 to **record index** 8, not capacity 8. Data begins at 800; stride is 136; the record begins at `800 + 8 * 136 = 1888`. Record +72 holds float32 shell capacity 2.0, +76 secondary capacity 0.0, +80/+84 spare/refill 40/40. A four-shell edit only changes `00000040→00008040` (float32). Check the indexed game EXE/DLL hashes; **the resulting addon has not yet been validated in gameplay**.

Use `python sagelib.py search damage:206` for damage, durable damage, penetration angles and demolition; use `python sagelib.py search projectile:96` for projectile speed, linked damage ID and impact explosion. Resource hashes, damage IDs and projectile IDs are distinct. Verify weapon binding and shared projectiles before changing a payload. C4 `DepositComponentData` integer reserve values and rifle `WeaponMagazineComponentData` integer magazine values do not apply to this float capacity.

## Quick start

Provide your own **decoded** files: an LDLD entity blob (raw or gzip), optionally decoded damage settings and a projectile table, plus optional newline-separated resource names and type names. [Filediver](https://github.com/xypwn/filediver) can help inspect game assets; extraction alone does not prove the data is decoded or establish field semantics. Supply only the inputs you actually have:

### Three steps: find the C4 backpack by ID

Clone the repository, enter it, then replace the example path with **your own decoded** entity data. A missing file or still-wrapped game data cannot yield field results.

```bash
git clone git@github.com:OPFIMISS/Helldivers-2-SageLibrary.git
cd Helldivers-2-SageLibrary
python sagelib.py build --entities /data/generated_entities.decoded.gz --source historical
python sagelib.py search 0x2A18F81C44A26771
```

The sample ID `0x2A18F81C44A26771` identifies the **C4 backpack resource**; it is not a damage ID. The search returns JSON. Relevant excerpt (the full result also includes input SHA-256):

```json
{
  "evidence": "historical_not_current",
  "results": [{
    "table_name": "DepositComponentData",
    "record_index": 10,
    "record_offset": 2448,
    "fields": {"starting": 6, "maximum": 6, "refill": 3}
  }]
}
```

`historical_not_current` means **this value comes from historical decoded input**, not a verified current-game reading. With a newline-separated `cracked.txt`, add `--names /data/cracked.txt` when building and search `python sagelib.py search c4_charge_backpack` instead. Build once, then search other IDs without rebuilding: with decoded damage data indexed, `python sagelib.py search damage:206` looks up a **damage ID**; use `projectile:96` for a projectile ID. For game-update checks, see “Updates and provenance” below.

### More inputs: damage and projectiles

```bash
python sagelib.py build --entities /data/generated_entities.decoded.gz --damage /data/generated_damage_settings.decoded.dl_bin --projectiles /data/ProjectileSettings.bin --names /data/cracked.txt --types /data/dl_type_names.txt --source historical
python sagelib.py search c4_charge_backpack
python sagelib.py search 0x2A18F81C44A26771
python sagelib.py search damage:206
python sagelib.py search projectile:96
```

Use `--db /path/index.sqlite3` to choose the database location. Name files contain one original resource path per line; hash searches work without them. Supported semantic candidates are Deposit starting/maximum/refill, WeaponReload Ability/Duration, and self-ID-checked damage/projectile records. With a type-name file, other components produce only `candidate_mapping_only_unknown_layout` resource references; unknown bytes are never interpreted as fields. Each JSON result includes provenance, source SHA-256 hashes, and offsets; stdout contains JSON only.

## Updates and provenance

| `evidence` | Meaning |
| --- | --- |
| `historical_not_current` | Historical reference. A coincidental executable hash match never promotes it to current. |
| `matching_build_export_not_live` | User-declared runtime export; current executable and game DLL hashes match the hashes recorded during indexing. **Not a live reading.** |
| `stale_game_build` | Installed game hashes changed. Do not reuse historical offsets. |
| `unverified_current_install` | Installed game unavailable/unset; current-version match cannot be checked. |

For a one-time **read-only export from one build**, rebuild with `--source runtime-export --game-root /path/to/game` and query with `--game-root /path/to/game`. `runtime-export` is **the indexer's assertion about the supplied files**, not independently verified proof of where those files came from. Do not mix old references and new exports under this label. On every game update, obtain and validate newly decoded data or take a new read-only export and rebuild. This tool does **not** automatically unwrap the game's `data/game/generated_*.dl_bin` format, attach to a game process, or guarantee a fresh field value when inputs are stale.

## Optional MCP server

Run `python -m pip install "mcp>=1.30,<2"`, configure your stdio MCP client to launch `python /absolute/path/Helldivers-2-SageLibrary/mcp_server.py`, and set `SAGELIB_DB` to the absolute path of the indexed SQLite file. Optionally set `SAGELIB_GAME_ROOT` to the game install root. The read-only tool `search_fields(query_text, limit=20)` does not accept arbitrary file paths, rebuild indexes, or modify the game. Client configuration formats vary. This optional entry point targets the official SDK 1.x; SDK 2.x has breaking API changes.

## HellForge native stratagems and HUD

The new [TV missile camera reference](../skills/helldivers2-hellforge-stratagem/references/tv-missile-camera.md) preserves late-render camera ownership, independent heartbeats, fresh camera handles, input release and failed approaches, with native/Lua source snapshots. The user confirmed camera takeover on 2026-11-28. The newly added Shift toggle between 30 and 90 m/s has only passed compilation and targeted offline checks.

The [HellForge 0.4 capacity reference](../skills/helldivers2-hellforge-stratagem/references/hellforge04-capacity.md) includes a source patch against the exact 0.4 baseline: 48 to 96 added stratagems, 64 to 128 added projectiles, and 64 to 256 entity/behaviour definitions each. It covers picker stack storage, unwind metadata and fixed-array guards while retaining the original network widths. Compilation and targeted offline checks passed; in-game and multiplayer verification remain pending.

The 2026-11-28 [native Spear and rocket HUD reference](../skills/helldivers2-hellforge-stratagem/references/native-spear-rockets.md)
records target handles and targeting nodes, persistent missile tracking, native scope, projected lock brackets,
persistent GUI objects and generated Chinese pixel text. The user approved the main targeting and HUD result;
airburst firing still needs in-game verification after the latest gate fix. Additional notes cover
[AC130 lifecycle](../skills/helldivers2-hellforge-stratagem/references/ac130-lifecycle.md),
[speed-based cloak energy](../skills/helldivers2-hellforge-modules/references/movement-energy.md) and
[overrestrictive spawn guards](../skills/helldivers2-lua-mod/references/HELLFORGE_SPAWN_GUARD.md).
Examples contain source and a glyph-generation algorithm, not game data, memory images, DLLs or system fonts.

The [HellForge stratagem skill](../skills/helldivers2-hellforge-stratagem/SKILL.md) covers native registration, icons, localization and user-verified SEAF transport support, compound projectiles and Spear range changes for HellForge 0.4 / SDK16. The [persistent Lua HUD reference](../skills/helldivers2-hellforge-stratagem/references/native-lua-hud.md) preserves the historical Optical 0.3.3 presentation script: a separate UI world, 3x5 pixel percentages and change-only updates at up to 10 Hz. The user confirmed the HUD on 2026-11-25; later cloak fixes are recorded below. Multiplayer and frame-time cost remain separately unverified. These references and scripts include no game assets or memory exports and do not change the query tool's read-only behavior.

## Composite weapons and BFV audio

The [belt-feed initialization reference](../skills/helldivers2-hellforge-stratagem/references/composite-belt-weapons.md) records component-index exhaustion, actual backpack identity, deferred projectile references and independent readiness gates. The user confirmed Field Support 0.4.10 on 2026-11-29; this does not verify multiplayer or unrelated stratagems.

The [BFV audio and F9 settings reference](../skills/helldivers2-lua-mod/references/BFV_HELLFORGE_AUDIO.md) explains why Base64 data stored under a legacy hex field name prevented bank registration, and how to adapt Chef settings privately. All embedded BF1/BF5/BF6 cues passed the native decoder, format and upload checks; audible in-game playback remains unverified. No audio assets or game archives are included.

## Independent modules and cloak fixes

The [independent module skill](../skills/helldivers2-hellforge-modules/SKILL.md) preserves the user-verified air-drop pickup transaction that installs an ability without occupying the native backpack slot, together with original source snapshots. On 2026-11-26 the user confirmed backpack coexistence and the final skinned-refraction fix. The 2026-11-30 update adds exoskeleton movement, slow resistance, reload integration and prefix-free short inputs. Version 0.6.3 passed compilation and focused offline checks only; gameplay and multiplayer are not validated.

The [skinned-refraction reference](../skills/helldivers2-hellforge-stratagem/references/skinned-refraction.md) records bind-pose silhouettes, static versus skinned vertex shaders, userdata material slots and reversible backpack visibility. The [HP HUD+ case](../skills/helldivers2-lua-mod/references/HP_HUD_FIX.md) records the automatic classification and failed-cache fix. Snapshots contain no extracted game assets, SDK, compiled mods or memory exports.

## Tests and skill

Run `python -m unittest discover -s tests -v`. Tests use synthetic bytes and no copyrighted assets. See the [HD2 Lua mod skill](../skills/helldivers2-lua-mod/SKILL.md) and [C4 case study](../skills/helldivers2-lua-mod/references/C4_CASE.md). A candidate number is not a confirmed gameplay effect; correlate peer records, lock the version, and verify behavior in game when needed.
