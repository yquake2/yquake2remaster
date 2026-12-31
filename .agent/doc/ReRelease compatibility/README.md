# ReRelease compatibility audit

Audit date: 2026-12-31

## Method

- Loaded all 143 `baseq2/maps/*.bsp` files with the dedicated server and the
  current `baseq2/game.so`.
- Confirmed that every map completed entity spawning (`entities inhibited` was
  printed). No map produced a fatal game/spawn error.
- Captured game diagnostics emitted by `ED_ParseField()`, `ED_CallSpawn()`,
  item spawning, and malformed entity checks.
- Extracted the entity classes, fields, and spawn flags directly from all
  embedded entity lumps.
- Asset, model, sound, renderer, and expected map-data messages are excluded
  unless they represent missing game logic.
- The dedicated server remained running after map startup, so each process was
  stopped by a timeout after its spawn phase completed.

See [spawnflags.md](spawnflags.md) for every observed entity class and its
 spawn-flag masks.

## Summary

| Result | Count |
| --- | ---: |
| Maps audited | 143 |
| Entity instances | 102,032 |
| Entity classes | 239 |
| Maps completing entity spawn | 143 |
| Fatal map/game errors | 0 |
| Unsupported `target_poi` instances | 658 / 661 entities |
| Missing `target_poi` class uses | 97 maps |
| Unsupported `info_nav_lock` instances | 5 |
| Unsupported `item_legacy_head` instances | 1 |
| Unique named rejected functional/editor fields | 15 |
| Malformed unnamed field pairs | 5 |

The 658 figure is the number of runtime “doesn't have a spawn function”
messages. The embedded assets contain 661 `target_poi` entities; three are in
maps inhibited before the final `target_poi` spawn call under the audit mode.

## Implementation status

All functional compatibility tasks identified below were implemented in
ascending difficulty and committed separately. Re-running representative map
loads with the updated game module removed the audited unsupported-class,
rejected-field, and item-spawn-flag diagnostics.

The remaining structural messages are map-data diagnostics, not missing engine
logic: target-less trains, a teleporter without a target, and a target_anger
without a target. They are intentionally reported rather than silently given
invented targets.

## Prioritized implementation tasks

Priority reflects impact on the audited assets. Difficulty is an implementation
estimate, not a guarantee of effort.

| Priority | Difficulty | Task | Audit evidence and expected implementation |
| --- | --- | --- | --- |
| P0 | Hard | Implement `target_poi` end to end (completed) | Implemented disabled/dummy/dynamic state, nearest/ordered selection, stage selection from `count`, image-aware HUD layout, use/toggle behavior, and deathmatch removal. |
| P0 | Hard | Complete `target_camera` N64 cutscene flags (completed) | Added `hackflags`, waypoint teleport-out, skippable cameras, end-of-unit handling, and no-path camera activation. |
| P0 | Medium | Add ReRelease spawn field support | Parse and preserve the currently rejected fields listed below. Some already have destination storage but lack the parser entry; others need game/level state and savegame coverage. |
| P0 | Medium | Fix item spawn-flag validation and TOSS_SPAWN | Items currently reject values greater than 1. Preserve valid bits: `1` TRIGGER_SPAWN, `2` NO_TOUCH, `4` TOSS_SPAWN. Do not discard the combination on 22 audited entities with bit `2` or the 3 with bit `4`. Add a toss origin/velocity on trigger activation. |
| P0 | Medium | Implement monster drop `itemtarget` behavior | 3 monsters reject `itemtarget`. Store the field, use the target for the item dropped by the monster, and clear it after use. Reconcile it with the same field used by dynamic-light style binding. |
| P1 | Medium | Implement `info_nav_lock` | 5 entities in `bunk1`, `jail4`, `rbase1`, and `xware`. Validate target/targetname, toggle `FL_LOCKED` on linked doors, validate `SVF_DOOR`, and remain invisible. |
| P1 | Medium | Implement transition flags for `info_landmark` | `KEEP_Z` is encoded by bit `1`: 46 entities in 19 maps. Preserve the incoming player's Z coordinate when reconstructing the destination origin while still rotating X/Y, velocity, and view angles. |
| P1 | Medium | Implement `target_changelevel` ReRelease flags | Bit `8` CLEAR_INVENTORY is used by 9 maps. Add `16` NO_END_OF_UNIT, `32` FADE_OUT, and `64` IMMEDIATE_LEAVE for future/current compatible maps. Wire state through intermission, persistence, and save/load. |
| P1 | Medium | Implement `func_train` MOVE_TEAMCHAIN | Bit `8` is used by 33 trains in 10 maps. Move the full team relative to the master while preserving existing `FIX_OFFSET` bit `16` and `USE_ORIGIN` bit `32`; fix team setup/save ordering. |
| P1 | Medium | Implement customizable monster power armor | Parse `power_armor_type` and `power_armor_power` (192 rejected fields across 17 maps). Apply them before monster-specific defaults, store initial/max values for resurrection/medic revival, and only use defaults when the field was absent. |
| P1 | Medium | Implement N64/world spawn options | `hub_map` affects help clearing/hub transitions, `instantitems` affects pickup timing, `no_grapple` controls grapple availability, and `loop_count` is sent to the music client. Add level fields, worldspawn setup, protocol/configstring exposure, and savegame state. |
| P1 | Easy | Preserve `crosslevel_flags` on entities | One audited `trigger_relay` rejects the field in `city2`. Gate the relay when the required cross-level bits are not all set; add savegame serialization. |
| P1 | Easy | Preserve `monster_slots` overrides | 2 `monster_carrier` entities in `mgu4m3` reject it. Use the parsed value instead of the class default where explicitly specified. |
| P1 | Medium | Implement `alpha` for entities | 13 `func_door` entities reject `alpha` in `mgu5m1`/`mgu5m3`. Parse to the renderer alpha state, transmit it, and verify all renderers use it. |
| P1 | Easy | Add `item_legacy_head` | One entity in `mgu3secret`. Add pickup data/model/sound/localization and increase maximum health by 5 when picked up. |
| P2 | Easy | Explicitly accept compile-time/editor fields | Register ignored fields for `mangle`, `color`, `mapversion`, and the old single-value `sound`/`d` where confirmed as editor/compiler data. This removes 2,001 noisy warnings without pretending that they are runtime features. |
| P2 | Low | Investigate `target_changelevel` bit `1` | Used on 3 legacy entities in `base2`, `city3`, and `mine3`; it has no documented ReRelease meaning in the current compatibility set. Confirm compatibility intent before assigning behavior. |
| P2 | Medium | Add currently unused ReRelease entity classes | `func_spinning`, `info_ctf_teleport_destination`, and `trigger_ctf_teleport` are absent from the audited maps but present in the ReRelease entity set. Implement separately from the P0/P1 audited-map work. |
| P2 | Low | Resolve map-data errors, without changing correct engine behavior | See the structural warnings below. These should be classified as bad map data or map-specific compatibility quirks after entity-field fixes. |

## Rejected fields

### Functional fields

| Field | Rejections | Entity classes | Required behavior |
| --- | ---: | --- | --- |
| `power_armor_type` | 97 | monsters using customizable power armor | Parse 0=none, 1=screen, 2=shield; preserve explicit value. |
| `power_armor_power` | 95 | same monsters | Parse the initial armor energy. |
| `mapversion` | 23 | `worldspawn` | Validate/record the ReRelease map data version, or explicitly ignore it. |
| `loop_count` | 19 | `worldspawn` | Send the CD/music loop count, with N64 rules if applicable. |
| `alpha` | 13 | `func_door` | Propagate renderer alpha. |
| `itemtarget` | 3 | 3 monster classes | Target assigned to a dropped item; share dynamic-light use carefully. |
| `monster_slots` | 2 | `monster_carrier` | Override spawn/reinforcement capacity. |
| `instantitems` | 1 | `worldspawn` | Enable immediate item effects/pickup behavior for the map. |
| `hub_map` | 1 | `worldspawn` | Mark hub-map transitions and reset hub-specific help state. |
| `crosslevel_flags` | 1 | `trigger_relay` | Gate trigger use by required cross-level state bits. |
| `no_grapple` | 1 | `worldspawn` | Disable grapple availability for the map. |

### Editor/metadata fields that should be explicitly accepted

| Field | Rejections | Entity classes | Action |
| --- | ---: | --- | --- |
| `mangle` | 1,972 | `light`, `target_splash` | Add an ignored parser entry unless runtime spot direction is intentionally supported. |
| `color` | 4 | `light` | Treat as editor/compiler color metadata; `_color` remains the runtime dynamic-light field. |
| `sound` | 1 | `worldspawn` | Confirm old map metadata intent, then ignore or map explicitly. |
| `d` | 1 | `trigger_once` | Likely malformed `mgu6m2` entity data; classify and ignore only after validation. |

The logs also contain five entities with an empty key (`''`, four with an empty
value and one with value `1`). These are malformed map data, but the parser
should report them with map/entity context instead of a generic field warning.

## Unsupported classes

| Class | Instances | Maps | Behavior required |
| --- | ---: | ---: | --- |
| `target_poi` | 661 | 97 | Compass/objective POI, including all four spawn flags and client HUD state. |
| `info_nav_lock` | 5 | 4 | Toggle locked state of targeted doors. |
| `item_legacy_head` | 1 | 1 | Collectible +5 max-health item. |

## Spawn-flag gaps visible in assets

| Entity | Flag | Uses | Implemented behavior |
| --- | --- | ---: | --- |
| `target_poi` | bit 1 NEAREST | 43 | Pick the nearest valid team POI instead of first appearance. |
| `target_poi` | bit 2 DUMMY | 37 | Keep a permanent fallback marker for dynamic POIs. |
| `target_poi` | bit 4 DYNAMIC | 43 | Track a moving/current POI through a POI team. |
| `target_poi` | bit 8 DISABLED | 1 | Toggle-disabled POI starts inactive. |
| `info_landmark` | bit 1 KEEP_Z | 46 | Preserve destination-entry Z during landmark transition. |
| `func_train` | bit 8 MOVE_TEAMCHAIN | 33 | Move team members together relative to the team master. |
| `target_changelevel` | bit 8 CLEAR_INVENTORY | 9 | Clear inventory at intermission/map transition. |
| `target_changelevel` | bits 16/32/64 | 0 current assets | NO_END_OF_UNIT / FADE_OUT / IMMEDIATE_LEAVE. |
| items | bit 4 TOSS_SPAWN | 3 | Apply toss motion when a triggered-spawn item is activated. |
| items | bit 2 NO_TOUCH | 19 | Accept and preserve; current invalid-spawn validation conflicts with it. |
| `target_camera` / waypoints | `hackflags` 2/64/128 | 0 embedded uses | TELEPORT_OUT / SKIPPABLE / END_OF_UNIT support. |

Already present and worth regression testing:

- `target_healthbar` PVS_ONLY bit 1: 1 audited entity.
- `func_train` FIX_OFFSET bit 16: 448 entities.
- `func_train` USE_ORIGIN bit 32: 11 entities.
- `dynamic_light`, `info_landmark`, `info_world_text`, and `func_eye` have
  implementations; this audit only identifies missing flags/edge behavior.

## Structural/map-data diagnostics

These did not prevent map spawning and are separate from parser/feature gaps:

| Map | Diagnostic | Follow-up |
| --- | --- | --- |
| `mgu4m1` | 1 `func_train` without a target | Verify intended fixed train or map typo. |
| `mgu5m1` | 4 `func_train` entities without targets | Verify map data; do not silently invent a path. |
| `mgu6m1` | teleporter without a target | Fix data or add a guarded compatibility quirk only if needed. |
| `rmine2` | `target_anger` without target | Fix map data or document intentional no-op. |
| `boss1`, `mgu1m2`, `mgu1m4`, `mgu2m2`, `mgu2m3` | 7 items report invalid spawn flags | Caused by the item validation issue above; retest after item-flag support. |

## Suggested execution order

1. Parser/field storage and serialization.
2. Item flags and dropped-item target handling.
3. `info_nav_lock` and `info_landmark` KEEP_Z.
4. `func_train` MOVE_TEAMCHAIN and `target_changelevel` flags.
5. `item_legacy_head`.
6. Worldspawn hub/music/grapple/instant-item behavior.
7. `target_poi` server state, protocol, and HUD.
8. `target_camera` N64 hack flags and transition effects.
9. Remaining editor-field warning cleanup and map-specific validation.

