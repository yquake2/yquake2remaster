# Q2Test Demo Protocol 25

This document records the wire format needed to play the bundled
`q2test/baseq2/demos/demo1.dm2` recording. It is based on the protocol
behavior visible in the Q2Test reference executable and on playback traces from
the Remaster client. It describes data formats, not the reference executable's
implementation.

## Source Audit: Commit `d089ed0`

The protocol-specific parsing added in `src/client/cl_parse.c` and
`src/client/cl_tempentities.c` was checked against the bundled Windows
decompilation, [`q2test.exe.c`](./q2test.exe.c), and the corresponding Linux
decompilation, [`q2test.elf.c`](./q2test.elf.c). The named Windows functions
make the clearest cross-check: `CL_ParseServerData` (line 10925),
`CL_ParseServerMessage` (11087), `CL_ParseDelta` (6658),
`CL_ParsePlayerstate` (7111), `CL_ParseFrame` (7217), and `CL_ParseTEnt`
(11392). The Linux decompilation independently confirms the service dispatch,
protocol-25 server-data check, frame calls, and bad-temporary-entity error;
many of its other functions have no recovered names.

The commit's protocol parsing matches the reference in these areas:

- The new player-state reader follows the reference's fixed origin and angle
  fields, optional weapon/blend/FOV/render-definition fields, and 32-bit stats
  mask. Missing optional fields are reset, as in the reference.
- `P_TempEntityConvert` in `src/common/protocol.c` now table-maps the Q2Test
  temporary-entity values to the Remaster enum; unsupported values remain
  errors. The rail-trail reader consumes its extra direction byte, and the
  entity, player, frame, and service-message layouts described below can be
  followed in the reference parser.
- Entity effect and render-effect conversion now lives in
  `src/common/protocol.c`. The tables enumerate all 16 bits of each Q2Test
  field as unsigned 16-bit masks; unrecognized or unsupported bits map to
  zero. The reference confirms the no-interpolation bit and the
  meanings/timing of its animation bits. The render-effect table preserves
  the low-byte flags and translates Q2Test's item-glow bit `0x800` to
  `RF_GLOW`.
- Removing the Q2Test "unsupported" rejection is consistent with the
  reference's protocol-25 demo parser. The changed unknown-service diagnostic
  is local error-reporting policy, not protocol behavior.

There are implementation differences; this commit does not reproduce every
reference visual or player-view behavior:

- Q2Test effect bits `0x0200` and `0x0400` produce translucent red and green
  shells in the reference renderer, respectively. The new effect converter
  drops both bits, so those shells are not rendered by the Remaster client.
- Q2Test effect bit `0x2000` alternates frames 0 and 1 at 10 Hz in the
  reference. The converter maps it to `EF_ANIM01`, which is only the closest
  available Remaster effect and does not preserve that timing.
- Q2Test explosion subtypes 17-20 use the two sprites and frame counts listed
  below in the reference. The commit maps them to the Remaster's existing
  explosion handlers instead: these use the `cl_mod_explo4` model (15 frames
  for 17/18, 19 frames for 19/20), and the existing handlers spawn particles
  for all four. The reference spawns particles only for 19/20, so 17/18 gain
  particles. None of the four gets the reference sprite/frame/height
  treatment. This is a rendering mismatch, not a payload-layout mismatch.
- The new player-state reader does not apply or retain flag `0x40` (disable
  view interpolation) or `0x20` (use transmitted view angles); the reference
  uses these flags in its view handling. The optional payload parsing remains
  as documented, but those view behaviors are not established by this
  implementation.

The Q2Test entity-header reader, frame envelope, and service-opcode dispatch
were already present before this commit; the reference source confirms those
formats, but they should not be attributed to this commit's diff.

## Message Stream

The demo identifies itself as protocol 25 in its server-data message. Service
message opcodes use the Q2Test numbering below:

| Opcode | Message |
| ---: | --- |
| 1 | no-op |
| 2 | disconnect |
| 3 | reconnect |
| 4 | sound |
| 5 | print |
| 6 | stuff-text |
| 7 | server data |
| 8 | config string |
| 9 | entity baseline |
| 10 | temporary entity |
| 11 | center print |
| 12 | muzzle flash |
| 13 | download |
| 14 | player info |
| 15 | choke count |
| 16 | packet entities |
| 17 | delta packet entities |
| 18 | frame |
| 19 | second muzzle-flash form |
| 20 | inventory |
| 21 | layout |

The stream ends at the message boundary. The bundled demo begins with protocol
25 server data and then config-string messages, followed by entity baselines
and frames.

Opcode 15 (choke count) is followed by one byte. Playback consumes and ignores
that byte; it is not a service opcode that can be translated to a no-op.

Opcodes 14, 16 and 17 are only valid inside a frame message; outside of it
they are a fatal "out of place frame data" error.

Server data is: 32-bit protocol (25), 32-bit server count, attract-loop byte,
game-directory string, 16-bit player number and level-name string. There is no
tick-rate byte.

Config-string indexes are 16-bit, below 1312: models at 32, sounds at 288,
images at 544, light styles at 800 and items at 1056. This matches the later
protocol-26 layout up to that limit.

The sound message uses the protocol-26 layout with byte sound indexes: flags
byte, sound byte, then volume (`0x01`), attenuation (`0x02`), time offset
(`0x10`), entity/channel short (`0x08`) and position (`0x04`).

Muzzle-flash opcodes carry a 16-bit entity number and a flash byte. The
player flash numbers (0-14, silenced bit `0x80`) match the release values.

The inventory message carries 256 signed 16-bit counts.

The layout message toggles the layout: if no layout is shown, the string is
shown; otherwise the current layout is cleared and the string is ignored.
There is no layout stat; the layout is drawn whenever one is set.

## Entity Updates

Protocol 25 entity headers differ from the later Q2 demo headers. The first
little-endian 16-bit word contains the entity number in bits 6 through 15 and
six header flags in bits 0 through 5. The entity number is therefore
`word >> 6`; it is not carried in a separate byte or short.

Bits 4 and 5 of the low six flags indicate how many extension bytes follow:

| Bit 4 | Bit 5 | Extension bytes |
| --- | --- | ---: |
| clear | clear | 0 |
| set | clear | 1 |
| clear | set | 2 |
| set | set | 3 |

Each extension byte contributes the next eight flag bits, beginning at bit 8.
The wire flags map as follows:

| Wire flag | Meaning |
| ---: | --- |
| `0x000001` | origin X |
| `0x000002` | origin Y |
| `0x000004` | origin Z |
| `0x000008` | 8-bit frame |
| `0x000100`, `0x000200`, `0x000400` | angle X, Y, Z |
| `0x000800` | model 1 |
| `0x001000`, `0x002000`, `0x004000` | render effects, skin, effects (8-bit forms) |
| `0x010000`, `0x020000`, `0x040000` | 16-bit frame, render effects, effects |
| `0x080000`, `0x100000`, `0x200000` | models 2, 3, 4 |
| `0x400000` | old origin |
| `0x800000` | 32-bit skin value |
| `0x1000000` | sound |

There is no remove flag; the header word 0 ends the entity list.

Fields are read in this order: models 1-4, frame, skin, effects, render
effects, origin, angles, old origin, sound. Each width is independent: when
both the 8-bit and wide flag of a field are set, the byte is read first and
then the wide value (16-bit for frame, effects and render effects, 32-bit for
skin), and the wide value wins. Paired flags do not form a single 32-bit
value as they do in later protocols.

Coordinates and old-origin components are signed 16-bit values in eighth-unit
increments. Angles are signed bytes scaled by `360 / 256`. Model indexes and
sound indexes are bytes. When the old-origin flag is absent, the old origin is
the origin of the state being deltaed from.

Entity effect bits differ from the release values:

| Q2Test bit | Meaning | Release equivalent |
| ---: | --- | --- |
| `0x0001` | rotate | `EF_ROTATE` |
| `0x0002` | gib trail | `EF_GIB` |
| `0x0008` | blaster trail and light | `EF_BLASTER` |
| `0x0010` | rocket trail and light | `EF_ROCKET` |
| `0x0020` | grenade trail | `EF_GRENADE` |
| `0x0040` | flies particles | `EF_FLIES` |
| `0x0080` | do not interpolate this frame | none |
| `0x0100` | BFG particles and green light | `EF_BFG` |
| `0x0200` | translucent red shell | `RF_SHELL_RED` |
| `0x0400` | translucent green shell | `RF_SHELL_GREEN` |
| `0x0800` | animate frames 0-1 at 2 Hz | `EF_ANIM01` |
| `0x1000` | animate frames 2-3 at 2 Hz | `EF_ANIM23` |
| `0x2000` | fast 0-1 frame toggle | none (closest `EF_ANIM01`) |
| `0x4000` | animate all frames at 2 Hz | `EF_ANIM_ALL` |
| `0x8000` | animate all frames at 10 Hz | `EF_ANIM_ALLFAST` |

The Remaster converter currently drops the red/green shell bits. The `0x2000`
mapping is approximate; the reference toggles frames 0-1 at 10 Hz.

Render-effect bits up to `0x80` (`RF_BEAM`) match the release values. Items
(ammo, health, powerups, weapons) carry render effect `0x800`, the item glow;
it maps to `RF_GLOW` (`0x200`), not the release `RF_SHELL_GREEN` (`0x800`).
Other Q2Test render-effect bits in the 16-bit field have no mapped equivalent
in the Remaster conversion table.

## Temporary Entities

The tables below distinguish three protocol namespaces: Quake 1 (WinQuake),
Q2Test, and Quake II. The numeric subtype is meaningful only within its
protocol. Similar effects can have different payloads or visuals; matching
numbers or payload layouts alone do not prove an effect is the same.

### Quake 1 (WinQuake)

The base WinQuake definitions and parser are in
[`protocol.h`](./Quake-master/WinQuake/protocol.h#L145) and
[`cl_tent.c`](./Quake-master/WinQuake/cl_tent.c#L115). Payloads follow the
subtype byte. `pos` is three signed 16-bit coordinates in eighth-unit
increments; `entity` is a signed 16-bit entity number, and colour values are
bytes. These are WinQuake layouts, not QuakeWorld layouts.

| Value | Event | Payload | Effect |
| ---: | --- | --- | --- |
| 0 | `TE_SPIKE` | pos | Spike impact particles and tink or ricochet sound. |
| 1 | `TE_SUPERSPIKE` | pos | Super-spike impact particles and tink or ricochet sound. |
| 2 | `TE_GUNSHOT` | pos | Gunshot impact particles. |
| 3 | `TE_EXPLOSION` | pos | Rocket-explosion particles, dynamic light and sound. |
| 4 | `TE_TAREXPLOSION` | pos | Blob explosion particles and explosion sound. |
| 5 | `TE_LIGHTNING1` | entity, start pos, end pos | Lightning beam using `progs/bolt.mdl`. |
| 6 | `TE_LIGHTNING2` | entity, start pos, end pos | Lightning beam using `progs/bolt2.mdl`. |
| 7 | `TE_WIZSPIKE` | pos | Wizard spike impact particles and sound. |
| 8 | `TE_KNIGHTSPIKE` | pos | Knight spike impact particles and sound. |
| 9 | `TE_LIGHTNING3` | entity, start pos, end pos | Lightning beam using `progs/bolt3.mdl`. |
| 10 | `TE_LAVASPLASH` | pos | Lava splash particles. |
| 11 | `TE_TELEPORT` | pos | Teleport splash particles. |
| 12 | `TE_EXPLOSION2` | pos, colour start, colour length | Colour-mapped explosion particles, dynamic light and sound. |
| 13 | `TE_BEAM` | entity, start pos, end pos | Grappling hook beam using `progs/beam.mdl`. |

The same WinQuake source contains two additional events under `#ifdef QUAKE2`;
they are **not** base Quake 1 events:

| Value | Event | Payload | Effect |
| ---: | --- | --- | --- |
| 14 | `TE_IMPLOSION` | pos | Implosion sound. |
| 15 | `TE_RAILTRAIL` | start pos, end pos | Rocket trail, endpoint explosion particles and light, and sounds. |

QuakeWorld differs: for example, values 12 and 13 are `TE_BLOOD` and
`TE_LIGHTNINGBLOOD`, and its gunshot payload includes a count byte. See
[`QW/client/protocol.h`](./Quake-master/QW/client/protocol.h#L219) and
[`QW/client/cl_tent.c`](./Quake-master/QW/client/cl_tent.c#L294).

### Q2Test

Service opcode 10 is followed by a one-byte temporary-entity subtype. Subtype
numbers differ from the release values. `pos` is three signed 16-bit
components in eighth-unit increments, `dir` is one direction-table byte.
The reference dispatches directly on this byte in
[`CL_ParseTEnt`](./q2test/q2test.exe.c#L11392); the `TE_*` names below are semantic
Remaster mappings, not Q2Test wire values. Any subtype not listed is an error.

Subtype `0x0f` is exactly wire value 15, but the decompilation does not identify
it by a `TE_RAILTRAIL` or `TE_RAILTRAIL2` enum name. Its branch reads start and
end positions plus a direction byte, calls a helper that emits particles
along the segment, creates a short-lived model/light effect, and starts the
railgun sound. The direction is consumed but is not passed to the segment
particle helper. The `QUAKE2`-conditional WinQuake source calls subtype 15
`TE_RAILTRAIL` and describes a similar effect, but reads no direction byte.
This supports the mapping, not proof of Q2Test's original enum name; there is
no evidence that it is specifically `TE_RAILTRAIL2`. See
[`case 0x0f`](./q2test/q2test.exe.c#L11524), its segment-particle helper
[`FUN_00405d03`](./q2test/q2test.exe.c#L8770), and
[`TE_RAILTRAIL` in WinQuake](./Quake-master/WinQuake/cl_tent.c#L271).
The Windows reference registers `weapons/railgf1a.wav` in
[`FUN_00409ac0`](./q2test/q2test.exe.c#L11244) and passes the same sound
handle to `S_StartSound` at the endpoint in subtype 15. The client registers
that exact path as `cl_sfx_railg` and plays it at the endpoint too. Actual
audio depends on the loaded asset.

| Subtype | Payload | Observed reference behavior | Remaster mapping |
| ---: | --- | --- | --- |
| 2 | pos, dir | Gunshot impact particles. | `TE_GUNSHOT` |
| 12 | pos, dir | Blood particles. | `TE_BLOOD` |
| 14 | pos, dir | Blaster impact particles/model effect and impact sound. | `TE_BLASTER` |
| 15 (`0x0f`) | start pos, end pos, dir | Segment particle trail, short-lived model/light, railgun sound; direction is consumed but unused. | `TE_Q2TEST_RAILTRAIL` (internal type; original name unproven) |
| 16 (`0x10`) | pos, dir | Shotgun impact particles and smoke/flash. | `TE_SHOTGUN` |
| 17 (`0x11`) | pos | `s_explo3` sprite, 8 frames; rocket-explosion sound. | `TE_ROCKET_EXPLOSION` |
| 18 (`0x12`) | pos | `s_explo2` sprite, 13 frames, raised 64 units; rocket-explosion sound. | `TE_EXPLOSION1` |
| 19 (`0x13`) | pos | `s_explo3` sprite, 8 frames, explosion particles, grenade-explosion sound. | `TE_GRENADE_EXPLOSION` |
| 20 (`0x14`) | pos | `s_explo2` sprite, 13 frames, raised 64 units, explosion particles, grenade-explosion sound. | `TE_EXPLOSION2` |
| 21 (`0x15`) | pos, dir | Sparks particles. | `TE_SPARKS` |
| 22 (`0x16`) | count byte, pos, dir, splash-kind byte | Splash particles using the kind to select a colour; spark splash also plays a random spark sound. | `TE_SPLASH` |
| 23 (`0x17`) | start pos, end pos | Bubble trail between the positions. | `TE_BUBBLETRAIL` |
| 24 (`0x18`) | pos, dir | Green screen-spark particles and impact sound. | `TE_SCREEN_SPARKS` |
| 25 (`0x19`) | pos, dir | Shield-spark particles and impact sound. | `TE_SHIELD_SPARKS` |
| 26 (`0x1a`) | pos, dir | Bullet-spark particles, smoke/flash, occasional ricochet sound. | `TE_BULLET_SPARKS` |
| 27 (`0x1b`) | count byte, pos, dir, colour byte | Laser-spark particles using the colour index. | `TE_LASER_SPARKS` |
| 28 (`0x1c`) | 16-bit entity, start pos, end pos | Entity-associated parasite beam and sound. | `TE_PARASITE_ATTACK` |

### Effect comparisons

These are behavioral comparisons, not claims that the wire formats or
original enum names are interchangeable. A dash means no close match was
identified in the tables, not that no related visual effect exists.

| Effect | Quake 1 / conditional WinQuake | Q2Test | Quake II | Important difference |
| --- | --- | --- | --- | --- |
| Gunshot impact | `TE_GUNSHOT` (2) | subtype 2 | `TE_GUNSHOT` (0) | Quake 1 reads pos; Q2Test and Quake II read pos, dir. |
| Rocket explosion | `TE_EXPLOSION` (3) | subtype 17 | `TE_ROCKET_EXPLOSION` (7) | All read pos; particle, sprite/model and sound behavior differs. |
| Beam | `TE_LIGHTNING1/2/3` (5/6/9), `TE_BEAM` (13) | subtype 28 | `TE_PARASITE_ATTACK` (16), `TE_MEDIC_CABLE_ATTACK` (19) | All read entity, start pos, end pos; beam models and behavior differ. |
| Rail trail | `TE_RAILTRAIL` (15), only under `QUAKE2` | subtype 15 | `TE_RAILTRAIL` (3) | Q2Test additionally consumes dir; particle and endpoint effects differ. |
| Blood impact | — | subtype 12 | `TE_BLOOD` (1) | Both read pos, dir; QuakeWorld has a separate `TE_BLOOD` format. |
| Bubble trail | — | subtype 23 | `TE_BUBBLETRAIL` (11) | Both read start pos, end pos. |
| Splash | `TE_LAVASPLASH` (10), broadly similar | subtype 22 | `TE_SPLASH` (10) | Quake 1 reads pos; Q2Test and Quake II additionally carry count, dir and splash kind. |

### Quake II payload comparison

The following lists the Quake II temporary-entity enum and the payloads
consumed by this repository's non-Q2Test
[`CL_ParseTEnt`](./src/client/cl_tempentities.c#L679). Values 0-55 include
the original game and mission-pack events; values 56-63 are ReRelease
extensions, and 64 is an RTX extension. The decimal value in parentheses is
the Quake II enum value, not the Q2Test subtype.

Fields are listed in wire order, after the subtype byte. In the classic Quake
II protocol, `pos` is three signed 16-bit coordinates in eighth-unit
increments and `dir` is a direction-table byte. `short` and `long` are
little-endian signed 16- and 32-bit integers. `entity` and `id` are shorts;
`count`, `colour`, and `kind` are bytes. A dash means no Q2Test subtype in
the table above has the same ordered payload. Matching fields do **not** by
themselves establish that the visual effects or enum identities are the same.

| Quake II temporary entities (enum value) | Payload | Q2Test subtype examples with the same payload |
| --- | --- | --- |
| `TE_GUNSHOT` (0), `TE_BLOOD` (1), `TE_BLASTER` (2), `TE_SHOTGUN` (4), `TE_SPARKS` (9), `TE_SCREEN_SPARKS` (12), `TE_SHIELD_SPARKS` (13), `TE_BULLET_SPARKS` (14) | pos, dir | 2, 12, 14, 16, 21, 24, 25, 26 |
| `TE_GREENBLOOD` (26), `TE_BLUEHYPERBLASTER` (27), `TE_BLASTER2` (30), `TE_MOREBLOOD` (42), `TE_HEATBEAM_SPARKS` (43), `TE_HEATBEAM_STEAM` (44), `TE_ELECTRIC_SPARKS` (46), `TE_FLECHETTE` (55) | pos, dir | 2, 12, 14, 16, 21, 24, 25, 26 |
| `TE_BLUEHYPERBLASTER_2` (56), `TE_BERSERK_SLAM` (58), `TE_FLARE` (64) | pos, dir | 2, 12, 14, 16, 21, 24, 25, 26 |
| `TE_EXPLOSION1` (5), `TE_EXPLOSION2` (6), `TE_ROCKET_EXPLOSION` (7), `TE_GRENADE_EXPLOSION` (8), `TE_ROCKET_EXPLOSION_WATER` (17), `TE_GRENADE_EXPLOSION_WATER` (18) | pos | 17, 18, 19, 20 |
| `TE_BFG_EXPLOSION` (20), `TE_BFG_BIGEXPLOSION` (21), `TE_BOSSTPORT` (22), `TE_PLASMA_EXPLOSION` (28), `TE_FLAME` (32), `TE_PLAIN_EXPLOSION` (35) | pos | 17, 18, 19, 20 |
| `TE_CHAINFIST_SMOKE` (45), `TE_TRACKER_EXPLOSION` (47), `TE_TELEPORT_EFFECT` (48), `TE_DBALL_GOAL` (49), `TE_NUKEBLAST` (51), `TE_WIDOWSPLASH` (52), `TE_EXPLOSION1_BIG` (53), `TE_EXPLOSION1_NP` (54), `TE_EXPLOSION1_NL` (62), `TE_EXPLOSION2_NL` (63) | pos | 17, 18, 19, 20 |
| `TE_RAILTRAIL` (3), `TE_BUBBLETRAIL` (11), `TE_BFG_LASER` (23), `TE_RAILTRAIL2` (31), `TE_DEBUGTRAIL` (34), `TE_BUBBLETRAIL2` (41), `TE_BFG_ZAP` (57) | start pos, end pos | 23 |
| `TE_SPLASH` (10) | count, pos, dir, kind | 22, 27 (same field widths/order; last byte has different meaning) |
| `TE_LASER_SPARKS` (15), `TE_WELDING_SPARKS` (25), `TE_TUNNEL_SPARKS` (29) | count, pos, dir, colour | 22, 27 (same field widths/order; subtype 22 uses a splash kind) |
| `TE_PARASITE_ATTACK` (16), `TE_MEDIC_CABLE_ATTACK` (19), `TE_HEATBEAM` (38), `TE_MONSTER_HEATBEAM` (39), `TE_GRAPPLE_CABLE_2` (59), `TE_LIGHTNING_BEAM` (61) | entity, start pos, end pos | 28 |
| `TE_GRAPPLE_CABLE` (24) | entity, start pos, end pos, offset pos | — |
| `TE_LIGHTNING` (33) | source entity, destination entity, start pos, end pos | — |
| `TE_FLASHLIGHT` (36) | pos, entity | — |
| `TE_FORCEWALL` (37) | start pos, end pos, colour | — |
| `TE_STEAM` (40) | id, count, pos, dir, colour, magnitude short; then duration long only if id is not -1 | — |
| `TE_WIDOWBEAMOUT` (50) | id, pos | — |
| `TE_POWER_SPLASH` (60) | entity, kind | — |

In particular, Q2Test subtype 15 has an extra `dir` after its two positions,
so it is not an exact payload match for Quake II `TE_RAILTRAIL` or
`TE_RAILTRAIL2`. The client consumes that additional byte specifically for
`TE_Q2TEST_RAILTRAIL`; `MSG_ReadDir` still validates it as a direction index.
The internal type value is outside the byte-sized wire subtype range.

Subtype 16 is a shotgun impact and subtype 19 is a grenade explosion; neither
uses the later parasite-beam or medic-cable payload.

Explosions 17-20 are drawn as sprites, not the release `r_explode` model,
which q2test does not ship. Subtypes 17 and 19 use `sprites/s_explo3.sp2`
(8 frames); 18 and 20 use `sprites/s_explo2.sp2` (13 frames) raised by 64
units. All four are fullbright, with a 350-unit (1, 0.5, 0.5) light that fades
with the animation. Only 19 and 20 also spawn explosion particles.

## Frame Messages

A frame message has a Q2Test-specific envelope:

1. Advance the local server-frame number by one.
2. Read a 32-bit time value. The reference playback interprets it in tenths of
   a second; the Remaster client's millisecond clock should use `value * 100`.
3. Read one byte giving the area-bit count, followed by that many area bytes.
4. Read an opcode. If it is player info (14), read the player-state payload
   and then the next opcode. Player info is optional; when it is absent the
   previous player state is kept.
5. The opcode must now be packet entities (16), followed by its entity deltas.
   Anything else is a fatal error.

There is no transmitted server-frame number, delta-frame number, or suppression
count in this envelope. Every entity delta is taken against that entity's
baseline, never against the previous frame. Only entities listed in the frame
exist in it; there is no carry-over of unchanged entities.

## Player State

The player-info payload begins with a 16-bit flags value, followed by fixed
data:

- Three signed 16-bit origin components in eighth-unit increments.
- Three signed 16-bit view angles, followed by three signed 16-bit delta
  angles. Both use the standard 16-bit angle scale. There is no velocity.

The flags select optional data, read in this order:

| Flag | Payload |
| ---: | --- |
| `0x04` | view-weapon model index, second view-weapon model index (bytes) |
| `0x08` | view-weapon frame, second view-weapon frame (bytes), then three gun-offset and three gun-angle signed bytes in quarter-unit increments |
| `0x01` | four blend bytes, scaled by `1 / 255` |
| `0x02` | one FOV byte; default FOV is 90 when absent |
| `0x80` | one render-definition flags byte |

The parser maps Q2Test bits `0x01`, `0x02`, `0x04`, `0x08`, and `0x80` to the
Quake II `PS_BLEND`, `PS_FOV`, `PS_WEAPONINDEX`, `PS_WEAPONFRAME`, and
`PS_RDFLAGS` flags before reading optional fields. Q2Test bits `0x20` and
`0x40` do not select payload fields.

Every optional field that is absent is reset to zero (FOV to 90); nothing is
carried over from the previous frame. The second view-weapon model is drawn
over the first when non-zero; the release protocol has no equivalent.

Other flag bits are not followed by data: `0x40` disables view interpolation
for this frame, and `0x20` (forced on during demo playback) selects the
transmitted view angles instead of delta angles plus local input.

After those fields, a 32-bit stats mask is read. Each set bit, from bit 0 to
bit 31, is followed by one signed 16-bit stat value; unset stats are zero.

The bundled `demo1.dm2` trace is the primary playback check for this
implementation.

## Validation

Build and run the demo with a bounded protocol trace from the repository root:

```sh
make -j2 DEBUG=1
timeout --signal=TERM 40s ./debug/quake2 -datadir q2test \
  +set vid_renderer gl3 +set vid_pauseonfocuslost 1 \
  +set cl_shownet 2 +demomap demo1.dm2
```

`demomap` supplies the `demos/` directory. A timeout is expected for an
interactive trace; inspect the final output for the first parser error. A
successful check reaches the end of `demo1.dm2` without a protocol or message
parse error.
