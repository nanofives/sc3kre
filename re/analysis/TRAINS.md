# TRAINS.md: how the street sim builds a surface train (STRTSIM), and the modern-train switch

Round 2026-12-02 stream moderntrain (Pitouk, Simtropolis: "a steam locomotive next to a fusion plant"). Results and
pictures: `verify/moderntrain/RESULTS.md`. Mod: sc3simrun MODTRAIN (`re/harness/src/sc3simrun_modtrain.c`).

## 1. Where trains come from

- Every rail end cap occupant (type 17002 = 0x426a, `Rail Endcaps` in `CitySim.ini`) gets a train producer when it is
  inserted: STRTSIM `0x10013ac3` allocates 0x28 bytes (ctor `0x10017974`) and attaches the occupant (+0x14) and the
  shared train producer attrib `DAT_10033054` (+4) with `0x100179c5` `[CONFIRMED @ 0x10013ac3, 0x100179c5]`.
- The producer tick `0x10017a36` adds dt to +0x1c; when it reaches +0x20 it calls CreateATrain (the only call, at
  `0x10017a4c`) and draws the next wait from attrib +0x18..+0x1c `[CONFIRMED @ 0x10017a36]`.
- Live, Berlin: producers at end caps (138,123), (172,122), (180,45), (203,16), (217,45), (222,22), (64,80); 18 trains
  in about 160 s of real time at the default speed (`verify/moderntrain/RESULTS.md` run 1 log).

## 2. The attrib: TRNPROD.IXF

`Apps/Res/TRNPROD.IXF`, type 0x22cefd99, group 0x62cefddb (the pair `sc3_strtsim_layer_init` resolves into
`DAT_10033054`, STRTSIM.md). Plain text, parsed by `0x10017b12` `[CONFIRMED @ 0x10017b12]`:

```
"%d %d"            wait min / max, each x 1,000,000      -> attrib +0x18 / +0x1c
"%d"               number of train types
per type:          a blank line, then the loco id, then 4 lists (a count line and that many id lines)
                   -> tTrainType (0x34 bytes) pushed onto the vector at attrib +0x20 {first, last, end}
```

tTrainType: +0x00 loco, +0x04 list A, +0x10 list B, +0x1c list C, +0x28 list D, each list a {first, last, end}
vector of u32 vehicle ids. Instance 1 = surface trains (`30 90`, 4 types), instance 2 = subway (`60 120`, 1 type).

Stock instance 1:

| type | loco | A (one) | B (1..5) | C (1..4) | D (one) |
|---|---|---|---|---|---|
| 1 | 59 | 60 | 63, 64 | 67, 90 | 87 |
| 2 | 59 | 90 | 67, 90 | - | - |
| 3 | 59 | 60 | 63, 64 | 68, 91, 58 | 87 |
| 4 | 59 | 60 | - | 68, 58, 91 | - |

Subway (instance 2): loco 89, A none, B 92, C 92, D none.

## 3. CreateATrain `0x100175c9`

Linux / iOS `cSSTrainProducer::CreateATrain` (same body, `[LINUX-HINT]`). After an end-cap direction test it picks
`RandomUint32Uniform((attrib+0x24 - attrib+0x20) / 0x34)` and creates, through `0x1001751e` (vehicle object 0x15c bytes,
attrib key {0xc25c2bf7, 0x025c2c45, id} via vt+0x13c): the loco, one of A, `RandomSint32RangeUniform(1,4)` of C,
`RandomSint32RangeUniform(1,5)` of B, one of D. Then it links the cars front to back (vt+0x38 / +0x34 on the
vehicle's +0x18 interface) and places each (vt+0xc) `[CONFIRMED @ 0x100175c9]`. At most 19 vehicles (local array).
The attrib is only read, so pointing +0x20..+0x28 at another table for one call changes that one train.

## 4. Vehicles and art

`Apps/Res/SSimData/VATTRIB.IXF` (type 0xc25c2bf7, group 0x025c2c45, instance = vehicle id), 49-byte `BIN` records:
byte 5 u32 sound id (the vehicle reads its sound id at descriptor `vehicle+0xe0` +0x30, SIRENS.md; that this descriptor is the shared attrib object is `[UNCERTAIN]`, not traced), byte 18 a u32 (0x4c loco, 0x43 subway, 0x44..0x49
cars) `[UNCERTAIN: role, likely car length; not traced]`, bytes 22..33 the anim-sprite key (type 0x222b7ee4, group
0x822b7e6b, instance = sprite object id, `ANSPRATT.IXF`), bytes 34..45 a script key (group 0xe22b51c4: 2001 lead, 2002
car). Sprites: `Apps/Res/Sprites/00000006_Vehicles.DAT`, 144 frames per object.

| vehicle | name (SC3StrtSimLayer.ini key list) | sprite | look |
|---|---|---|---|
| 59 | Locomotive | 11994 | streamlined steam engine, sound 150 `VehicleTrain` |
| 60 | Coal Car | 11993 | coal tender |
| 63 / 64 | | 11491 / 11490 | boxcar / gondola |
| 67 / 90 | | 11487 / 11521 | 1930s passenger coaches |
| 68 | Tanker Car | 11485 | tank car |
| 91 / 58 | | 11522 / 11997 | lumber flat / pipe flat |
| 87 | | 11519 | caboose |
| 89 / 92 | (subway) | 18098 | blue and white electric unit; 89 sound 169 (`;169="VehicleSubwayTrain"`, commented out in `Res/Sound/AUDIO.INI`) |

No year or era switch exists for any automaton. The only date-driven art switch in STRTSIM is the holiday calendar
(`0x10009b35`, `*_Holidays.IXF`), by day of year, and the holiday art holds no rail vehicle. No second locomotive
sprite exists in any of the 30 sprite archives (checked by object id; holiday archive objects looked at). Unused
vehicle-archive object 23118 is a jet fighter, not a train.

## 5. The city year

`cISC3City` vt+0x1e4 `GetDate(&month, &day, &year)` = SIMCITY `0x100052fd` (`*param_3 = cRZDate::Year`) `[CONFIRMED]`.
STRTSIM `0x100094cf` calls it with the same order and feeds `cRZDate(m, d, y)` (`cRZDate::Jday` `0x00475f24` takes the
month first).

## 6. Options (cost) and what was built

1. Built: sc3simrun MODTRAIN, from a city year (default 1960) the producer gets a modern table for the call: two EMU
   types (89 + 92 units) and two freight types led by 89, freight cars as stock, no tender, no caboose, no 1930s coaches.
   Off switch `SC3SIMRUN_MODTRAIN=0`, mods page row "Modern trains (1960+)".
2. Built (task trainsound, 2026-12-02, `verify/trainsound/RESULTS.md`): the lead unit of a modern train is vehicle 8900, a
   new VATTRIB record (copy of 89 with the sound id of 59, 150 `VehicleTrain`) appended to an overlay copy of
   `VATTRIB.IXF` by `re/tools/netmod/trainsound.py`. Vehicle 89 and the subway producer are untouched. sc3simrun uses 8900
   only when that record is in the overlay file (else 89, silent). Switch `[modtrain] sound=1`, env
   `SC3SIMRUN_MODTRAIN_SOUND=0`. The sound id is read per vehicle at `[this+0xe0]+0x30` in `0x100172fe`, so it is the
   descriptor of each record, not shared with 89 `[CONFIRMED live: vehicle 8900 -> 150, vehicle 89 -> 169, same game]`.
3. Not built: a real diesel or electric locomotive. 144 frames (4 zooms x 36 directions) of own or CC0 art through the
   importer pipeline, plus a VATTRIB and an ANSPRATT record. Several days and an art source.
4. Not built: recolour of sprite 11994 (`sprite_patch.py --import-png`, same size). Keeps the steam shape.
