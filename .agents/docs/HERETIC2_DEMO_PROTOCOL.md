# Heretic II and Quake II Demo Protocol Differences

## Scope

This document compares Heretic II `.hd2` demos using protocol 51 with the
Quake II `.dm2` protocol family supported by this repository. The concrete
Heretic II example is
[`heretic2-assets/baseq2/demos/loop.hd2`](heretic2-assets/baseq2/demos/loop.hd2).

The Heretic II reference implementation is under
[`heretic2`](heretic2). It also defines
protocol 55, an extended Heretic II Remaster protocol. The example file uses
protocol 51, so protocol-55-only fields are identified separately.

The Quake II client recognizes protocols 26, 31, 32, 34, 2022, 2023, and 2024.
Those variants differ among themselves. Unless stated otherwise, "Quake II"
below means the common DM2 structure used by this client's parser, with
variant-specific handling selected by the protocol number.

## Summary

An HD2 file is not a DM2 file with a different extension. The outer file
container is the same, but the messages inside it use different opcode
numbers and substantially different state encodings.

| Area | Heretic II protocol 51 | Quake II family |
| --- | --- | --- |
| File extension | `.hd2` | `.dm2` |
| Outer container | 32-bit message length, payload, final `-1` | Same |
| Protocol number | 51 | 26, 31, 32, 34, 2022, 2023, or 2024 |
| Service opcodes | Heretic-specific table, 0 through 31 | Quake II/KEX table, 0 through 33 |
| Serverdata | Adds downloadable type and client-effects version | No equivalent fields |
| Player-state flags | Sparse 17-byte bitset, up to 129 named bits | 16-bit base mask; RR22 may add another 16 bits |
| Entity header | Sparse five-byte bitset selected by one byte | Chained bytes selected by `U_MOREBITS*` |
| Models | FlexModel node, joint, color, and swap-frame state | Up to four model indices plus protocol extensions |
| Effects | Client-effects bytecode and persistent effects | Muzzle flashes, temp entities, and KEX additions |
| Configstrings | H2 ranges, including 768 sounds | Different range starts and limits |

Consequently, extension recognition is only the file-opening step. Correct
playback requires a protocol-51 message dispatcher and protocol-specific
serverdata, frame, player-state, entity, configstring, sound, and effect
decoders.

## Demo Container

Both formats are streams of length-prefixed server messages:

```text
repeat:
    int32_le message_length
    byte[message_length] message

int32_le -1
```

The length applies to the complete payload, not to one service command. A
payload can contain several `svc_*` commands. The first byte is normally a
service opcode, and parsing continues until the payload length is consumed.

Heretic II writes this structure in `CL_Record_f()` and writes `-1` in
`CL_Stop_f()` in
[`cl_demo.c`](heretic2/src/quake2/src/client/cl_demo.c).
Quake II uses the same framing in
[`src/client/cl_main.c`](src/client/cl_main.c).

## Protocol Numbers

Heretic II defines:

```text
51  original Heretic II protocol
55  Heretic II Remaster extension
```

The constants and protocol flag definitions are in
[`qcommon.h`](heretic2/src/qcommon/qcommon.h). Protocol 55
adds fields such as `U_BBOX`; these fields must not be assumed for a protocol
51 demo.

The Quake II protocol constants are in
[`src/common/header/common.h`](src/common/header/common.h). Protocol selection
must happen before interpreting any service opcode because the value 11, for
example, means `svc_serverdata` in Heretic II but `svc_stufftext` in Quake II.

## Service Opcode Table

The two enum tables are shifted and repurposed from their first nonzero
entry. Dispatching an HD2 payload through the Quake II switch will therefore
desynchronize immediately.

| Value | Heretic II | Quake II target |
| ---: | --- | --- |
| 0 | `svc_bad` | `svc_bad` |
| 1 | `svc_layout` | `svc_muzzleflash` |
| 2 | `svc_inventory` | `svc_muzzleflash2` |
| 3 | `svc_client_effect` | `svc_temp_entity` |
| 4 | `svc_nop` | `svc_layout` |
| 5 | `svc_disconnect` | `svc_inventory` |
| 6 | `svc_reconnect` | `svc_nop` |
| 7 | `svc_sound` | `svc_disconnect` |
| 8 | `svc_print` | `svc_reconnect` |
| 9 | `svc_gamemsg_print` | `svc_sound` |
| 10 | `svc_stufftext` | `svc_print` |
| 11 | `svc_serverdata` | `svc_stufftext` |
| 12 | `svc_configstring` | `svc_serverdata` |
| 13 | `svc_spawnbaseline` | `svc_configstring` |
| 14 | `svc_centerprint` | `svc_spawnbaseline` |
| 15 | `svc_gamemsg_centerprint` | `svc_centerprint` |
| 16 | `svc_gamemsgvar_centerprint` | `svc_download` |
| 17 | `svc_levelmsg_centerprint` | `svc_playerinfo` |
| 18 | `svc_captionprint` | `svc_packetentities` |
| 19 | `svc_obituary` | `svc_deltapacketentities` |
| 20 | `svc_download` | `svc_frame` |
| 21 | `svc_playerinfo` | `svc_splitclient` |
| 22 | `svc_packetentities` | `svc_configblast` |
| 23 | `svc_deltapacketentities` | `svc_spawnbaselineblast` |
| 24 | `svc_frame` | `svc_level_restart` |
| 25 | `svc_removeentities` | `svc_damage` |
| 26 | `svc_changeCDtrack` | `svc_locprint` |
| 27 | `svc_framenum` | `svc_fog` |
| 28 | `svc_demo_client_effect` | `svc_waitingforplayers` |
| 29 | `svc_special_client_effect` | `svc_bot_chat` |
| 30 | `svc_gamemsgdual_centerprint` | `svc_poi` |
| 31 | `svc_nameprint` | `svc_help_path` |
| 32 | - | `svc_muzzleflash3` |
| 33 | - | `svc_achievement` |

The authoritative H2 enum is in
[`qcommon.h`](heretic2/src/qcommon/qcommon.h). The target
enum and matching diagnostic strings are in
[`src/common/header/common.h`](src/common/header/common.h) and
[`src/client/cl_parse.c`](src/client/cl_parse.c).

Heretic II also adds client opcode 5, `clc_startdemo`. A recording client sends
it so the server transmits persistent effects needed at demo startup. Quake II
has client opcodes 0 through 4 only.

## Serverdata

Heretic II protocol 51 encodes `svc_serverdata` as:

| Order | Type | Field |
| ---: | --- | --- |
| 1 | `int32` | protocol, 51 |
| 2 | `int32` | server count |
| 3 | `byte` | attract-loop flag |
| 4 | NUL string | game directory |
| 5 | `byte` | downloadable game-data type |
| 6 | NUL string | client-effects compatibility string |
| 7 | `int16` | player number |
| 8 | NUL string | level name or cinematic name |

This order is implemented by `CL_ParseServerData()` in
[`Heretic II cl_parse.c`](heretic2/src/quake2/src/client/cl_parse.c)
and by the demo writer in
[`cl_demo.c`](heretic2/src/quake2/src/client/cl_demo.c).

Quake II has no downloadable-type or client-effects string at this location.
In this target, RR22 instead inserts a server-FPS byte immediately after the
attract-loop flag. Reusing the Quake II parser for protocol 51 therefore
causes the H2 fields to be interpreted as `playernum` and `levelname`.

## Configstrings

Both protocols encode a configstring update as:

```text
uint16 index
NUL-terminated string
```

The index spaces are different:

| Range | Heretic II | Quake II target |
| --- | ---: | ---: |
| `CS_MODELS` | 32 | 34 |
| Maximum models | 256 | 512 |
| `CS_SOUNDS` | 288 | 546 |
| Maximum sounds | 768 | 512 |
| `CS_IMAGES` | 1056 | 1058 |
| Maximum images | 256 | 256 |
| `CS_LIGHTS` | 1312 | 1314 |
| `CS_ITEMS` | 1568 | 1826 |
| `CS_PLAYERSKINS` | 1824 | 2338 |
| Final count | 1860 | 3106 |

Heretic II reserves index 5 for `CS_LEVEL_NUMBER`, starts statusbar data at 6,
has no target-style `CS_STORY`, `CS_SKIP`, or `CS_SHADOWLIGHTS` ranges, and
reserves four `CS_WELCOME` strings at the end. Its limits are defined in
[`q_ClientServer.h`](heretic2/src/qcommon/q_ClientServer.h)
and its ranges in
[`q_Shared.h`](heretic2/src/game/src/q_Shared.h).

The target ranges are in
[`src/common/header/shared.h`](src/common/header/shared.h). Protocol-51
support needs an H2-to-internal index conversion; storing the received index
directly will put models, sounds, items, and player skins in the wrong tables.

## Frame Envelope

An H2 `svc_frame` payload contains:

```text
int32 serverframe
int32 deltaframe
byte  areabits_length
byte[areabits_length] areabits
byte  svc_playerinfo       // H2 value 21
...   H2 player-state delta
byte  svc_packetentities   // H2 value 22
...   H2 packet entities
```

H2 derives server time as `serverframe * 100`, giving a fixed 10 Hz frame
interval. It does not read Quake II's legacy suppress-count byte. The target
uses `cl.frame_msec`, reads a suppress count for all but protocol 26, and has
RR22-specific frame-rate negotiation.

The H2 implementation is `CL_ParseFrame()` in
[`cl_entities.c`](heretic2/src/quake2/src/client/cl_entities.c).
The target implementation is in
[`src/client/cl_parse.c`](src/client/cl_parse.c).

## Player-State Delta

Heretic II does not use Quake II's `PS_*` integer mask. It defines 17 flag
bytes, covering named bits 0 through 128, and compresses those flag bytes with
a three-byte nonzero mask:

```text
byte nonzero_flag_bytes[3]
for flag_byte_index in 0..16:
    if bit(nonzero_flag_bytes, flag_byte_index):
        byte flags[flag_byte_index]
for each set H2 PS_* bit:
    field payload in the fixed parser/writer order
float leveltime                    // always present
```

The flags include these groups:

| Bits | Main contents |
| ---: | --- |
| 0-7 | view angles, frame information, split XY/Z origin and velocity, forward velocity |
| 8-15 | lower/upper animation sequences and moves, autotarget, ground-plane state, idle time |
| 16-28 | movement type/time/flags, weapon flags, gravity, delta angles, remote camera, view height, FOV, render flags |
| 29-47 | fog, map and mission state, bounds, inventory changes, ground/water state, grab point, side/up velocity |
| 48-72 | entity flags, weapon/defense state, armor and weapon variants, hand/plague/skin state, death/turn state, old Z velocity |
| 73-121 | 48 individual stat bits |
| 122-128 | cinematic state, PIV, meteor count, camera delta angles, timers, quick turn, advanced staff |

Important wire differences include:

- movement origin and velocity are split into XY and Z updates;
- view angles use three 16-bit angles;
- remote-camera state, bounds, inventory changes, ground plane, water state,
  animation sequences, weapons, defenses, and game state have no direct Q2
  player-state equivalents;
- 48 stats are individual player-state flag bits rather than a trailing Q2
  stats mask;
- `leveltime` is sent every player-state update, even without a flag.

The exact flag definitions are in
[`qcommon.h`](heretic2/src/qcommon/qcommon.h), and the exact
payload order is in `CL_ParsePlayerstate()` in
[`cl_entities.c`](heretic2/src/quake2/src/client/cl_entities.c).

Quake II starts with a 16-bit `PS_*` mask. RR22 may append another 16-bit mask
when `PS_MOREBITS` is set. Its stats are decoded separately after the normal
player-state fields. The target definitions are in
[`src/common/header/common.h`](src/common/header/common.h).

## Entity Delta

H2 has 34 entity delta bits stored in five bytes. The wire header begins with
one byte whose low five bits say which of those five flag bytes follow:

```text
byte nonzero_entity_flag_bytes
for flag_byte_index in 0..4:
    if bit(nonzero_entity_flag_bytes, flag_byte_index):
        byte entity_flags[flag_byte_index]
uint8 entity_number, or uint16 when U_NUMBER16 is set
... field payloads ...
```

Quake II instead starts with one flag byte and uses `U_MOREBITS1` through
`U_MOREBITS4` to chain additional bytes. Its bit positions and payload order
are different, so translating only the header is insufficient.

Notable H2 entity fields are:

- `U_ORIGIN12` combines X and Y while `U_ORIGIN3` carries Z;
- `U_MODEL` is one byte and there are no Q2-style model2/model3/model4 fields;
- `U_SCALE` is a byte multiplied by `0.01`;
- `U_SOUND` carries both an index byte and a `sound_data` byte;
- `U_COLOR_R/G/B/A` and `U_ABSLIGHT` carry per-entity color and lighting;
- `U_FM_INFO` carries per-FlexModel-node frame, color, flags, and skin;
- `U_JOINTED` carries skeletal joint updates;
- `U_SWAPFRAME` carries a skeletal swap frame;
- `U_CLIENT_EFFECTS` carries an entity effects buffer;
- `U_USAGE_COUNT`, `U_CLIENTNUM`, `U_BMODEL`, and `U_ENT_FREED` have no
  direct Q2 entity-state equivalents;
- `U_BBOX` is protocol-55-only.

Coordinates use signed shorts at one-eighth-unit precision:

```text
wire = (int16)(position * 8)
position = wire * (1 / 8)
```

Byte angles use 256 steps per revolution and 16-bit angles use 65536 steps.
These scalar conversions match legacy Quake II, but the surrounding field
selection does not.

Header writing is in `MSG_WriteEntityHeaderBits()` and entity writing is in
`MSG_WriteDeltaEntity()` in
[`netmsg_write.c`](heretic2/src/qcommon/netmsg_write.c).
The matching parser is in
[`cl_entities.c`](heretic2/src/quake2/src/client/cl_entities.c).

## Sound and Effects

H2 `svc_sound` uses this order:

```text
byte   flags
uint16 sound_index
if SND_PRED_INFO: byte event_id, float leveltime
if SND_VOLUME: byte volume
if SND_ATTENUATION: byte attenuation
if SND_OFFSET: byte millisecond_offset
if SND_ENT: uint16 packed_entity_and_channel
if SND_POS: int16 position[3]
```

The two-byte sound index is required because H2 supports 768 sounds. Quake II
protocol variants use different index widths and do not have H2's
`SND_PRED_INFO` payload.

H2 replaces Quake II muzzle-flash and temp-entity messages with a client
effects system. Relevant messages and fields include:

- `svc_client_effect` for normal client effects;
- `svc_demo_client_effect` for persistent effects captured at demo startup;
- `svc_special_client_effect`, which includes a 16-bit payload size;
- `U_CLIENT_EFFECTS` inside entity deltas;
- `U_FM_INFO`, joint data, and swap-frame data for animated FlexModels.

`svc_demo_client_effect` and `svc_special_client_effect` can be bounded by
their size fields. Ordinary `svc_client_effect` is parsed by the effects
module and cannot be skipped safely without understanding that effect's wire
format. Visual omission and wire consumption should therefore be separate:
an initial implementation may ignore rendering only after it can consume the
complete payload correctly.

### Effect code and parameter list

An ordinary `svc_client_effect` payload starts with a one-byte effect count.
Each effect entry is little-endian in two bytes:

```text
byte  count
repeat count:
    byte  effect_id_low
    byte  effect_id_high
    if effect_id_high & 0x40: byte event_id
    if effect_id_high & 0x80: byte effect_flags
    if effect_flags & 0x0a:
        if effect_flags & 0x04: int16 owner_id
        else:                    byte owner_id
    if !(effect_flags & 0x01):
        int16 origin_x
        int16 origin_y
        int16 origin_z
    effect-specific parameters
```

Protocol 51 coordinates are H2 signed 16-bit position values, scaled by
`1/8`; the effect-specific format table does not assign names or units beyond
what is known to the effect implementation.

Each format character is one wire parameter. The character gives the parameter
size and representation; a register-specific field meaning, where one is
known to the effect implementation but not represented in this table, must be
supplied by the effect handler and is not inferred from the character alone.

| Character | Size | Field representation / field sense |
| --- | ---: | --- |
| `b` | 1 byte | Unsigned byte scalar, byte ID, byte flag, or effect-specific value |
| `d` | 1 byte | Packed normalized direction, decoded to a 3-component vector |
| `s` | 2 bytes | Signed 16-bit scalar or short field |
| `u` | 2 bytes | Packed direction and magnitude, decoded to a 3-component vector |
| `x` | 2 bytes | Packed yaw/pitch, decoded to a 3-component angle vector |
| `i` | 4 bytes | Signed 32-bit integer |
| `f` | 4 bytes | IEEE-754 32-bit float |
| `t` | 4 bytes | Packed short yaw/pitch/length, decoded to a 3-component vector |
| `p` | 6 bytes | Three 16-bit position components; H2 position scale is 1/8 |
| `v` | 6 bytes | Three 16-bit vector components; interpretation is effect-specific |

The following 145 effect codes and argument descriptions correspond to the
effect registry in `src/client/cl_parse.c`, which pairs each name with its
precomputed argument byte count. Unless an entry says otherwise, its common
envelope supplies `origin (pos_x, pos_y, pos_z)` unless
`effect_flags & CEF_OWNERS_ORIGIN (0x01)` is set. The envelope may also supply
`event_id`, `effect_flags`, and `owner_entity_number`; see the preceding wire
layout. Parameter names below come from Heretic II handlers and are in exact
wire order.

| Code | Effect | Format | Named effect parameters |
| ---: | --- | --- | --- |
| 0 | `FX_REMOVE_EFFECTS` | `s` | `effect_type` |
| 1 | `FX_TEST` | none | none |
| 2 | `FX_EXPLOSION1` | none | none |
| 3 | `FX_EXPLOSION2` | none | none |
| 4 | `FX_SPLASH` | `b` | `splash_count` |
| 5 | `FX_GIB_TRAIL` | none | none |
| 6 | `FX_BLOOD` | `u b` | `blood_velocity_and_magnitude (packed)`, `blood_amount` |
| 7 | `FX_BLOOD_TRAIL` | `d` | `surface_normal` |
| 8 | `FX_LINKEDBLOOD` | `b b` | `particle_lifetime`, `reference_point_index` |
| 9 | `FX_SPARKS` | `d` | `normalized_direction` |
| 10 | `FX_PLAYER_TELEPORT_IN` | none | none |
| 11 | `FX_PICKUP_HEALTH` | none | none |
| 12 | `FX_PICKUP_WEAPON` | `b` | `item_tag` |
| 13 | `FX_PICKUP_DEFENSE` | `b` | `item_tag` |
| 14 | `FX_PICKUP_PUZZLE` | `b v` | `item_tag`, `pickup_angles (pitch, yaw, roll)` |
| 15 | `FX_PICKUP_AMMO` | `b` | `item_tag` |
| 16 | `FX_WEAPON_FLYINGFIST` | `t` | `velocity (packed 32-bit vector)` |
| 17 | `FX_WEAPON_FLYINGFISTEXPLODE` | `d` | `normalized_direction` |
| 18 | `FX_SPELL_BLUERING` | none | none |
| 19 | `FX_SPELL_METEORBARRIER` | none | none |
| 20 | `FX_SPELL_METEORBARRIER1` | none | none |
| 21 | `FX_SPELL_METEORBARRIER2` | none | none |
| 22 | `FX_SPELL_METEORBARRIER3` | none | none |
| 23 | `FX_SPELL_METEORBARRIER_TRAVEL` | none | none |
| 24 | `FX_SPELL_METEORBARRIEREXPLODE` | `d` | `normalized_direction` |
| 25 | `FX_SPELL_LIGHTNINGSHIELD` | none | none |
| 26 | `FX_WEAPON_SPHERE` | `s` | `caster_entity_number` |
| 27 | `FX_WEAPON_SPHEREGLOWBALLS` | `s` | `caster_entity_number` |
| 28 | `FX_WEAPON_SPHEREEXPLODE` | `d b` | `normalized_direction`, `sphere_size` |
| 29 | `FX_WEAPON_SPHEREPOWER` | `x b b` | `normalized_direction`, `sphere_size`, `beam_length` |
| 30 | `FX_WEAPON_SPHEREPLAYEREXPLODE` | `d b` | `normalized_direction`, `sphere_size` |
| 31 | `FX_WEAPON_MAGICMISSILE` | `s s` | `yaw`, `pitch` |
| 32 | `FX_WEAPON_MAGICMISSILEEXPLODE` | `d` | `normalized_direction` |
| 33 | `FX_WEAPON_BLAST` | `s s s s s s s` | `yaw`, `pitch`, `shot_length[0..4]` |
| 34 | `FX_WEAPON_REDRAINMISSILE` | `t` | `velocity (packed 32-bit vector)` |
| 35 | `FX_WEAPON_REDRAIN` | none | none |
| 36 | `FX_WEAPON_REDRAINGLOW` | `b` | `glow_lifetime` |
| 37 | `FX_WEAPON_MACEBALL` | none | none |
| 38 | `FX_WEAPON_MACEBALLBOUNCE` | `d` | `surface_normal` |
| 39 | `FX_WEAPON_MACEBALLEXPLODE` | `d` | `normalized_direction` |
| 40 | `FX_WEAPON_PHOENIXMISSILE` | `t` | `velocity (packed 32-bit vector)` |
| 41 | `FX_WEAPON_PHOENIXEXPLODE` | `t d` | `move_direction (packed short yaw/pitch/length)`, `scorch_direction` |
| 42 | `FX_SPELL_MORPHMISSILE` | `b b` | `yaw`, `pitch` |
| 43 | `FX_SPELL_MORPHMISSILE_INITIAL` | `b s s s s s s` | `initial_yaw`, `morph_value[0..5]` |
| 44 | `FX_SPELL_MORPHEXPLODE` | `d` | `normalized_direction` |
| 45 | `FX_WEAPON_FIREWAVE` | `s s` | `yaw`, `pitch` |
| 46 | `FX_WEAPON_FIREWAVEWORM` | `t` | `move_direction (packed 32-bit vector)` |
| 47 | `FX_WEAPON_FIREBURST` | `s s` | `yaw`, `pitch` |
| 48 | `FX_WEAPON_RIPPEREXPLODE` | `v b s s s s s s s s` | `caster_pos (x,y,z)`, `byte_yaw`, `short_yaw`, `short_pitch`, `length1..5`, `ripper_flags` |
| 49 | `FX_WATER_ENTRYSPLASH` | `b d` | `splash_size`, `surface_normal` |
| 50 | `FX_WATER_RIPPLES` | none | none |
| 51 | `FX_WATER_WAKE` | `s b v` | `creator_entity_number`, `yaw`, `velocity (x,y,z)` |
| 52 | `FX_BUBBLER` | `b` | `bubbles_per_minute` |
| 53 | `FX_SCORCHMARK` | `d` | `surface_normal` |
| 54 | `FX_DEBRIS` | `b b d b` | `debris_size`, `material`, `mins_or_direction`, `magnitude` |
| 55 | `FX_FLESH_DEBRIS` | `b d b` | `debris_size`, `mins_or_direction`, `magnitude` |
| 56 | `FX_SHADOW` | `f` | `shadow_scale` |
| 57 | `FX_ANIMATE` | `b b b v` | `animation`, `scale`, `skin_number`, `angles (pitch,yaw,roll)` |
| 58 | `FX_FOUNTAIN` | `v s b` | `direction (x,y,z)`, `drop_speed`, `frame` |
| 59 | `FX_WATERFALLBASE` | `b b b` | `x_scale`, `y_scale`, `yaw` |
| 60 | `FX_DRIPPER` | `b b` | `drips_per_minute`, `frame` |
| 61 | `FX_MIST` | `b` | `mist_scale` |
| 62 | `FX_PLAGUEMIST` | `v b` | `direction (x,y,z)`, `lifetime` |
| 63 | `FX_PLAGUEMISTEXPLODE` | `b` | `lifetime` |
| 64 | `FX_SPELLHANDS` | `b` | `lifetime` |
| 65 | `FX_LENSFLARE` | `b b b f` | `tint_red`, `tint_green`, `tint_blue`, `alpha` |
| 66 | `FX_STAFF` | `b b` | `power_level`, `lifetime` |
| 67 | `FX_SPOO` | none | none |
| 68 | `FX_HALO` | none | none |
| 69 | `FX_REMOTE_CAMERA` | `s` | `target_entity_number` |
| 70 | `FX_WEAPON_HELLBOLT` | `t` | `velocity (packed 32-bit vector)` |
| 71 | `FX_WEAPON_HELLBOLTEXPLODE` | `d` | `normalized_direction` |
| 72 | `FX_WEAPON_HELLSTAFF_POWER` | `t b` | `direction`, `beam_length` |
| 73 | `FX_WEAPON_HELLSTAFF_POWER_BURN` | `t` | `direction` |
| 74 | `FX_SPELL_CHANGE` | `d b` | `normalized_direction`, `spell_type` |
| 75 | `FX_STAFF_CREATE` | none | none |
| 76 | `FX_STAFF_CREATEPOOF` | none | none |
| 77 | `FX_STAFF_REMOVE` | none | none |
| 78 | `FX_DUST_PUFF` | none | none |
| 79 | `FX_FIRE` | `b` | `fire_scale` |
| 80 | `FX_SOUND` | `b b b b` | `style`, `attenuation`, `volume`, `wait` |
| 81 | `FX_PICKUP` | none | none |
| 82 | `FX_HITPUFF` | `d b` | `normalized_direction`, `particle_count` |
| 83 | `FX_DUST` | `b d b` | `particle_count`, `particle_size`, `magnitude` |
| 84 | `FX_ENVSMOKE` | `b d b b b` | `scale`, `direction`, `speed`, `wait`, `maximum_range` |
| 85 | `FX_SPOO_SPLAT` | `d` | `normalized_direction` |
| 86 | `FX_BODYPART` | `s s b b b` | `frame`, `body_part`, `damage`, `model_index`, `owner_entity_number` |
| 87 | `FX_PLAYER_TELEPORT_OUT` | none | none |
| 88 | `FX_PLAYER_PERSISTANT` | none | persistent-effect state fields may be attached by the effect flags |
| 89 | `FX_PLAYER_TORCH` | none | none |
| 90 | `FX_TOME_OF_POWER` | none | none |
| 91 | `FX_FIRE_ON_ENTITY` | `b b b` | `fire_scale`, `lifetime`, `style` |
| 92 | `FX_FLAREUP` | none | none |
| 93 | `FX_SHRINE_PLAYER` | `b` | `shrine_style` |
| 94 | `FX_SHRINE_MANA` | none | none |
| 95 | `FX_SHRINE_LUNGS` | none | none |
| 96 | `FX_SHRINE_LIGHT` | none | none |
| 97 | `FX_SHRINE_REFLECT` | none | none |
| 98 | `FX_SHRINE_ARMOR` | none | none |
| 99 | `FX_SHRINE_HEALTH` | none | none |
| 100 | `FX_SHRINE_STAFF` | none | none |
| 101 | `FX_SHRINE_GHOST` | none | none |
| 102 | `FX_SHRINE_SPEED` | none | none |
| 103 | `FX_SHRINE_POWERUP` | none | none |
| 104 | `FX_ROPE` | `s s b v v v` | `grab_entity_number`, `end_entity_number`, `model_type`, `top_pos (x,y,z)`, `grab_pos (x,y,z)`, `end_pos (x,y,z)` |
| 105 | `FX_FIREHANDS` | `b` | `lifetime` |
| 106 | `FX_SHRINE_BALL` | `d b` | `offset`, `shrine_type` |
| 107 | `FX_SHRINE_BALL_EXPLODE` | `d b` | `offset`, `shrine_type` |
| 108 | `FX_OGLE_HITPUFF` | `v` | `normalized_direction (x,y,z)` |
| 109 | `FX_HP_MISSILE` | `v b` | `velocity (x,y,z)`, `effect_type` |
| 110 | `FX_I_EFFECTS` | `b v` | `effect_index`, `velocity_or_direction (x,y,z)` |
| 111 | `FX_CHICKEN_EXPLODE` | none | none |
| 112 | `FX_FLAMETHROWER` | `d f` | `normalized_direction`, `distance` |
| 113 | `FX_TELEPORT_PAD` | none | none |
| 114 | `FX_QUAKE` | `b b b` | `quake_count`, `quake_time`, `quake_direction` |
| 115 | `FX_LIGHTNING` | `v b b` | `target_pos (x,y,z)`, `beam_width`, `duration` |
| 116 | `FX_POWER_LIGHTNING` | `v b` | `target_pos (x,y,z)`, `beam_width` |
| 117 | `FX_BUBBLE` | none | none |
| 118 | `FX_TPORTSMOKE` | none | none |
| 119 | `FX_WATER_PARTICLES` | none | none |
| 120 | `FX_M_EFFECTS` | `b v` | `effect_index`, `velocity_or_direction (x,y,z)` |
| 121 | `FX_HP_STAFF` | `b s` | `effect_type`, `entity_number` |
| 122 | `FX_WATER_BUBBLE` | none | none |
| 123 | `FX_MAGIC_PORTAL` | `v b b` | `normalized_direction (x,y,z)`, `color`, `duration` |
| 124 | `FX_TB_EFFECTS` | `b v` | `effect_index`, `velocity_or_direction (x,y,z)` |
| 125 | `FX_TEST_BBOX` | `f f f` | `radius`, `bottom`, `top` |
| 126 | `FX_THROWWEAPON` | `s s b b b` | `frame`, `body_part`, `damage`, `model_index`, `owner_entity_number` |
| 127 | `FX_SSITHRA_ARROW` | `b v` | `effect_type`, `velocity (x,y,z)` |
| 128 | `FX_PE_SPELL` | `b v` | `effect_type`, `velocity (x,y,z)` |
| 129 | `FX_LIGHTNING_HIT` | `t` | `direction (packed 32-bit vector)` |
| 130 | `FX_FOOTSTEP` | none | none |
| 131 | `FX_FALLSHORT` | none | none |
| 132 | `FX_WEAPON_STAFF_STRIKE` | `d b` | `normalized_direction`, `power_level` |
| 133 | `FX_ARMOR_HIT` | `d` | `normalized_direction` |
| 134 | `FX_BARREL_EXPLODE` | none | none |
| 135 | `FX_CWATCHER` | `b v` | `effect_id`, `velocity (x,y,z)` |
| 136 | `FX_CORPSE_REMOVE` | none | none |
| 137 | `FX_SHOW_LEADER` | none | none |
| 138 | `FX_TORNADO` | none | none |
| 139 | `FX_TORNADO_BALL` | none | none |
| 140 | `FX_TORNADO_BALL_EXPLODE` | none | none |
| 141 | `FX_FOOT_TRAIL` | none | none |
| 142 | `FX_BLOCK_SPARKS` | `d` | `normalized_direction` |
| 143 | `FX_CROSSHAIR` | none | none |
| 144 | `FX_COMPASS` | none | none |

### Reusable Quake II effect building blocks

Heretic II's named effects are registered in
[`ce_Effects.c`](<heretic2/src/client effects/src/ce_Effects.c>) and implemented
across its `Effects` directory. Several effect *primitives* have close Quake II
counterparts and can be rendered with existing client facilities after the H2
effect ID and its arguments have been decoded:

| Heretic II effect family | Quake II building block | Reuse boundary |
| --- | --- | --- |
| `FX_EXPLOSION1/2`, `FX_ARMOR_HIT`, impact puffs | Explosion entities and impact particles (`TE_*` cases in `cl_tempentities.c`) | Reuse transient sprites/models, particles, and light presentation; H2 effect timing, models, and spell-specific visuals are not equivalent. |
| `FX_BLOOD`, `FX_BLOOD_TRAIL`, `FX_GIB_TRAIL`, `FX_DEBRIS` | Blood/spark temp entities and particle effects | Reuse particle allocation, motion, and rendering. Material-specific H2 debris and blood decals/splats need H2 data and behavior. |
| `FX_SPARKS`, `FX_DUST`, `FX_DUST_PUFF`, `FX_MIST`, smoke/fire-like bursts | Q2 spark, steam, and generic particle effects | Reuse transient particle mechanics and optionally generic appearances; H2 colors, scale, lifetime, and persistent emitters must come from H2 state. |
| Player teleport effects | `CL_TeleportParticles()` and teleport temp-entity rendering | Reuse a generic teleport burst only; H2 portal/persistent effects and their attachment/lifetime are not represented by the Q2 event. |
| Water splash, entry splash, and bubbles | Splash temp entities and `CL_BubbleTrail()` / `CL_BubbleTrail2()` | Reuse splash/bubble particles. H2 ripples, wakes, and surface-following effects need H2-specific logic. |
| `FX_LIGHTNING` and `FX_ROPE` | Q2 beam and lightning rendering in `cl_tempentities.c` | Reuse beam geometry/rendering only. H2 endpoint IDs, update rules, width, models, and ownership must be decoded and maintained separately. |
| Effects with attached colored/decaying lights | Q2 dynamic-light allocation and rendering in `cl_effects.c` | Reuse the generic light facility where its color/intensity/lifetime model suffices; H2 light fades and effect ownership may require adapting the H2 values. |

Q2 provides useful lower-level facilities in
[`cl_particles.c`](../../src/client/cl_particles.c),
[`cl_tempentities.c`](../../src/client/cl_tempentities.c), and
[`cl_effects.c`](../../src/client/cl_effects.c). H2's particle representation and
effect lifecycle are richer and distinct (see
[`ce_Particles.c`](<heretic2/src/client effects/src/ce_Particles.c>) and
[`ce_DLight.c`](<heretic2/src/client effects/src/ce_DLight.c>)); this is a
mapping of rendering capabilities, not a claim that the implementations or
wire formats are interchangeable.

Do not map H2 spell, monster, pickup, player-persistent, or environmental
effects directly to similarly shaped Q2 temp entities. Their models, assets,
parameters, and entity relationships are game-specific. Also, this source
inventory does not establish which named effects occur in `loop.hd2`: the
demo's ordinary client-effect payloads must first be decoded using the H2
effect registry and argument formats. Even when a visual is omitted or
replaced, its H2 payload must still be fully consumed to preserve message
alignment.

### Effect structure and renderer requirements

The comparison below describes the checked-in client and the local Heretic2R
reference, not a runtime visual validation. Existing loaders and scene
primitives are useful foundations, but do not by themselves reproduce H2
effects.

| Area | Heretic II requirement | Current client support and gap |
| --- | --- | --- |
| Particle state | [`client_particle_t`](<heretic2/src/client effects/src/ce_Particles.h>) has RGBA color, type, scale and scale rate, duration, velocity, and acceleration. Its 62 types select atlas images; flags add coordinate modes, additive blending, and other behavior. | [`cparticle_t`](../../src/client/header/client.h) has color, alpha fade, and Cartesian motion. The renderer's [`particle_t`](../../src/client/vid/header/ref.h) has no per-particle size, texture, or blend mode. |
| Particle drawing | Normal and additive particles are submitted separately, using the particle images registered in [`gl1_Draw.c`](heretic2/src/ref_gl1/src/gl1_Draw.c). Particles can move relative to their effect owner, or use absolute coordinates. | [`CL_AddParticles`](../../src/client/cl_particles.c) submits one list; the GL3 renderer, for example, uses a global point size. Generic particles approximate colors and movement but not the individual fire, smoke, and bubble images. |
| Sprites and lines | [`q_Sprite.h`](heretic2/src/qcommon/q_Sprite.h) describes billboards, dynamic quads, variable polygons, and textured lines. Line endpoints and widths can evolve independently. | SP2 loading, scaled billboards, and additive flares exist. [`GL3_DrawSpriteModel`](../../src/client/refresh/gl3/gl3_main.c) draws billboards; existing beams are not equivalent to textured line sprites. Software-renderer blending also needs separate verification. |
| Models and images | Effects use SP2 sprites and animated FM models, including debris and environmental objects. | FM conversion is already selected in [`models.c`](../../src/common/models/models.c); SP2 and Heretic II BK sprites are handled in [`sprites.c`](../../src/common/models/sprites.c). M8/M32 image support exists. Verify actual effect assets, skins, animation, and compatibility rather than assuming every model works. |
| Effect lifecycle | [`client_entity_t`](<heretic2/src/client effects/src/ce_Entities.h>) supports owned and independent effects, scheduled updates, motion, animation, particle lists, dynamic lights, and collision. | Temporary explosions, beams, lasers, and sustains exist in [`cl_tempentities.c`](../../src/client/cl_tempentities.c), but they do not provide the full owner-linked lifecycle. |
| Lights and collision | Attached lights can change color and intensity; effects such as debris may collide with the world and entities. | Dynamic lights and collision queries exist. [`CL_PMTrace`](../../src/client/cl_prediction.c) uses player-movement collision semantics; effect-specific masks and behavior need verification or a suitable interface. |
| Model attachments | Some hand, staff, and foot effects follow animated reference points. | FM models load, but the H2 joint payload is currently skipped in [`cl_parse.c`](../../src/client/cl_parse.c); accurate reference-point transforms need additional support. |

Motion must also be translated carefully: H2 particle evaluation uses
`0.5 * acceleration * time^2`, whereas the current Q2 particle path uses
`accel * time^2`. Copying acceleration values unchanged would alter motion.
The existing renderer limits are 512 entities, 4096 particles, and 32 dynamic
lights per scene; a port needs explicit allocation, culling, and degradation
behavior when those budgets are exhausted.

### Expected coverage from textured particles

Adding a custom texture and atlas coordinates would improve particle
**appearance**, but would not by itself implement complete H2 effects. A
static scan of the 83 C files under `Heretic2R/src/client effects/src/Effects`
found 50 that directly call `ClientParticle_new`. This is a measure of source
files referencing particle creation, not a percentage of effects supported:
files can contain multiple effects, call helpers, or combine particles with
other visuals.

With the required assets and UV rectangles, the renderer could represent the
62 particle type entries in
[`ce_Particles.h`](<heretic2/src/client effects/src/ce_Particles.h>),
including fire, smoke, sparks, and bubbles. Some entries share atlas regions.
H2 uses separate textures and blending for normal and additive particles; see
[`gl1_Main.c`](heretic2/src/ref_gl1/src/gl1_Main.c). Atlas selection
alone does not reproduce those blending modes.

For useful visual fidelity, particle rendering and simulation also need:

- Per-particle size, size change, color, alpha, and normal/additive blending.
- Correct lifetime and motion, including owner-relative versus world-space
  positions and, where needed, cylindrical or spherical movement.
- Effect-specific emission, decoded protocol parameters, ownership, and
  cleanup. Persistent fire, for example, also requires a spawner and light.

Lightning, ropes, water ripples, and body-attached effects additionally need
features such as textured line sprites, surface orientation, or animated model
attachments. Existing Q2 effects should retain their current default rendering.
A practical renderer interface would carry a texture handle, UV rectangle,
size, and blend mode for each particle. Confirm asset licensing separately and
test representative effects before estimating end-to-end coverage.

### Suggested implementation order

1. Decide whether the goal is protocol-51 demo playback or broader H2/H2R
   compatibility. The existing dispatch is gated on `PROTOCOL_H2DEMO_VERSION`;
   it does not establish protocol 55 or live-game compatibility.
2. Decode and retain effect-specific arguments, owner, flags, and origin.
   Process entity-attached effect blocks and removal events, preserving message
   boundaries and keeping H2 protocol handling separate from Quake II.
3. Add a bounded effect runtime for owner tracking, timed updates, movement,
   cleanup, particles, and lights. Reuse existing scene submission and
   temporary-entity facilities where their semantics match.
4. Add textured, per-particle sizing and normal/additive blending; then add
   textured line sprites. Implement other sprite geometry, collision behavior,
   and animated reference points as individual effects require them. Provide
   explicit renderer fallbacks where full support is unavailable.
5. Start with a simple explosion, persistent fire, a moving missile with a
   trail, and lightning. These exercise increasing combinations of particles,
   sprites, lights, timing, ownership, and line geometry.
6. Compare recorded reference scenes across frame rates and renderers, including
   pause, owner removal, collision, resource exhaustion, and visual fidelity.

### Effect groups prioritized by difficulty

This order targets **faithful protocol-51 demo playback**, not just coarse Q2
substitutions. Difficulty estimates are relative and assume each earlier
group's shared infrastructure is available. An individual variant can require
more work than its family; prioritize variants actually observed in demos once
their payloads can be decoded.

| Priority | Difficulty | Initial effects | Main requirements and reason for ordering |
| --- | --- | --- | --- |
| 0 | Foundation | All effect groups | Decode typed arguments and preserve owner, origin, flags, and removal events. Handle attached effect blocks and lifecycle cleanup before claiming faithful playback. Existing byte skipping alone is insufficient. |
| 1 | Low | Standalone `FX_EXPLOSION1/2` particle bursts | Start with finite, independent particle effects. The existing Q2 approximation is a baseline; matching H2 appearance still needs per-particle size, texture, blend, timing, and motion semantics. |
| 2 | Low to medium | Simple sprite/model flashes and animated environmental models, such as selected `FX_ANIMATE` variants | Reuse SP2/FM loading, frame selection, scale, alpha, and scene submission. Validate required assets and animation; not every animated model has the same behavior. |
| 3 | Medium | Standalone mist and persistent fire, such as `FX_MIST` and `FX_FIRE` | Add scheduled updates, bounded emitters, ownership/removal where applicable, textured particles, and dynamic-light changes. Fire and smoke must retain distinct additive and normal blending. |
| 4 | Medium to high | `FX_WATER_RIPPLES`, splash, wake, and bubble variants | Add water-surface queries and appropriate orientation for fixed surface sprites; support multi-stage emission and lifetimes. Simple bubble bursts can be implemented earlier, but wake and ripple behavior is not just a billboard. |
| 5 | Medium to high | `FX_WEAPON_MAGICMISSILE`, `FX_LIGHTNING`, and other projectile/beam variants | Decode direction and endpoints; add moving effect entities, trails, textured line sprites, additive blending, and attached lights. Existing beams provide an approximation, not identical geometry. |
| 6 | High | `FX_DEBRIS`, flesh debris, body parts, and collision-dependent blood | Add material-specific models, collision masks, bouncing, contents checks, trails, and cleanup. Surface marks and liquid behavior may need further rendering and world-query support. |
| 7 | High | `FX_ROPE` and complex spell/monster effects | Coordinate multiple moving entities or endpoints, persistent state, textured lines, and effect-specific updates. Complexity varies considerably by effect and variant. |
| 8 | Very high | Player-persistent effects, hand/staff trails, and effects attached to animated body parts | Preserve entity state and joint data, calculate interpolated model reference points, and handle attachment changes, entity removal, and animation timing. |

For each group, test one representative effect end-to-end before expanding to
other variants. Compare spawn position, duration, motion, appearance, ownership,
and cleanup against reference playback; record unsupported variants rather than
silently substituting a similar-looking effect.

Heretic2R's root [`LICENSE`](heretic2/LICENSE) contains GPLv3, while
the inspected effect headers attribute copyright to Raven. Confirm the rights
and license compatibility of specific material before reusing code. If
compatibility is uncertain, use an independently written functional
specification and a separate clean-room implementation. Game assets are
separate: the Heretic2R [`README`](heretic2/README.md) requires Heretic II
game data; do not assume the source license grants asset redistribution rights.

## Observations from `loop.hd2`

The following values were read directly from the example file, without using
the H2 game runtime:

| Property | Value |
| --- | ---: |
| File size | 75,811 bytes |
| Length-prefixed payloads | 514 |
| Final `-1` marker offset | 75,807 |
| First payload size | 2,438 bytes |
| Protocol | 51 |
| Server count | 505,248,125 |
| Attract loop | 1 |
| Game directory | empty string |
| Downloadable type | 0 |
| Client-effects string | `Heretic II v1.06` |
| Player number | 0 |
| Level name | `Silverspring Docks` |

Counting only the first opcode of each outer payload gives:

| Leading opcode | Payload count |
| --- | ---: |
| `svc_serverdata` | 1 |
| `svc_configstring` | 27 |
| `svc_spawnbaseline` | 4 |
| `svc_client_effect` | 8 |
| `svc_levelmsg_centerprint` | 2 |
| `svc_frame` | 468 |
| `svc_special_client_effect` | 4 |

These are payload-leading counts, not total command counts, because one
payload can contain multiple commands. The first payload starts with
serverdata and continues immediately with `svc_configstring` commands.

## Playback Support in This Fork

Protocol-51 parsing is implemented in
[`src/client/cl_parse.c`](src/client/cl_parse.c), with coordinate and angle
decoding in [`src/common/movemsg.c`](src/common/movemsg.c), configstring
translation in [`src/common/protocol.c`](src/common/protocol.c), and the H2
sound limit in [`src/common/header/shared.h`](src/common/header/shared.h).
The implementation currently:

- detects H2 serverdata, consumes its extra fields, and translates H2
  configstring ranges;
- consumes H2 sound prediction metadata and uses H2 coordinate/angle
  encodings;
- parses the H2 frame envelope, sparse player-state flags, sparse entity
  headers, common entity fields, and baseline deltas;
- maps H2 FlexModel per-node hide flags to the renderer's mesh-hide mask;
- uses argument sizes for all 145 registered effect IDs to skip effect-specific
  arguments, renders coarse Quake II analogues for explosions, blood, sparks,
  teleport, and water-like effects, and logs effects without an analogue.
  Owner numbers are read but not retained, and owner-relative origins are not
  resolved for those approximations;
- consumes FlexModel node animation, color, skin, joint, and attached
  entity-effect payloads that do not yet have native rendering; and
- decodes/logs H2 message-table notifications that cannot be translated to
  Quake II text.

The parser keeps H2 camera delta state separately and normalizes it into the
standard frame view. The local camera is positioned 63 units behind the
received view direction without collision tracing; remote camera changes snap
instead of interpolating between cameras.

This is not a complete Heretic II renderer. Per-node visibility is rendered,
but H2 FlexModel animations, skeletal joints, attached and persistent client
effects, message tables, inventories, and game-specific player-state fields
are not presented as native H2 visuals or UI. Protocol 55-only `U_BBOX` is
consumed defensively but has no supported rendering path.

The implementation has been compiled, and the effect name/format tables have
been checked to contain 145 entries each. A runtime test of `loop.hd2` with
the software renderer loaded `maps/ssdocks.bsp` and decoded frames through
server frame 888. The earlier `unknown fileid` error did not indicate an
unsupported BSP: renderer registration ran before the collision loader had
loaded and converted the map.

Unlike `map ssdocks`, which loads the collision map on the server first,
demo playback initially has no world map cached. H2 attract-loop precaching
now uses the local-demo path: load the collision map, register sounds, then
prepare the renderer, without waiting for downloads of H2 resources through
Quake II filename conventions. H2 configstrings 30 and 31 retain their
max-client and checksum meanings instead of being shifted with statusbar
strings.

The test used `+set paused 0 +set cl_loadpaused 0 +demomap loop.hd2`.
After the demo server shut down, the client reported
`CL_ParseStartSoundPacket: unexpected message end` while parsing subsequent
server messages. End-of-demo handling remains unvalidated, as does visual
fidelity; successful map loading does not establish complete H2 rendering.

The parser keeps protocol-specific wire decoding separate from the Quake II
field decoders where their layouts differ. This helps preserve byte alignment
while allowing common state and transient visual primitives to reuse existing
Quake II facilities.

## Primary Source Map

- H2 protocol constants, opcodes, and delta bits:
  [`heretic2/src/qcommon/qcommon.h`](heretic2/src/qcommon/qcommon.h)
- H2 limits:
  [`heretic2/src/qcommon/q_ClientServer.h`](heretic2/src/qcommon/q_ClientServer.h)
- H2 configstrings and coordinate macros:
  [`heretic2/src/game/src/q_Shared.h`](heretic2/src/game/src/q_Shared.h)
- H2 demo writer:
  [`heretic2/src/quake2/src/client/cl_demo.c`](heretic2/src/quake2/src/client/cl_demo.c)
- H2 server-message and serverdata parser:
  [`heretic2/src/quake2/src/client/cl_parse.c`](heretic2/src/quake2/src/client/cl_parse.c)
- H2 frame, player-state, and entity parser:
  [`heretic2/src/quake2/src/client/cl_entities.c`](heretic2/src/quake2/src/client/cl_entities.c)
- H2 entity writer:
  [`heretic2/src/qcommon/netmsg_write.c`](heretic2/src/qcommon/netmsg_write.c)
- Quake II protocol constants and masks:
  [`src/common/header/common.h`](src/common/header/common.h)
- Quake II limits and configstrings:
  [`src/common/header/shared.h`](src/common/header/shared.h)
- Quake II demo/message parser:
  [`src/client/cl_parse.c`](src/client/cl_parse.c)
