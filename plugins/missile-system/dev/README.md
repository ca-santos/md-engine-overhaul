# missile-system dev tools

Kept on purpose (owner decision 2026-11-23): diagnostics and probes are reused by the next feature. Injector snippets run in the live game with `./hoi4nf inject <file>`; all reads go through `mag::rd`.

| File | What it does |
|---|---|
| `inject/subreload.cc` | per launcher ship: in port, owner of the fleet province, wings (count, real capacity from `FUN_10004dc20`, equipment entries), game hour |
| `inject/stockdump.cc` | the player's missile stockpile (variant, amount) |
| `inject/draininport.cc` | takes 4 missiles from the ship named in `/private/tmp/nf_shipname` (default Boise) to test a reload |
| `inject/raidicons.cc` | dump of the raid map icons: per province icon the targets, their raid types (names, flags), mod-only targets, lone icons, rows and icons-per-row histograms |
| `inject/raidchance.cc` | success chance of a live raid factor by factor (raid pointer in `/private/tmp/nf_raid`, taken from the `P51 raid ... created` log line) |
| `make_raid_icons.sh` | builds the 32x32 DDS icons of the seven ship strikes that share a state row (glyph of a base raid icon or a drawn one plus a badge of the mod's missile icon); needs ImageMagick; usage `make_raid_icons.sh <out dir> [preview dir]` |

Files of other work in this folder (`aiscan.cc`, `mapmode.cc`, `wingwin_dump.cc`) are described by their own headers.

## AI probes (2026-11-26, `docs/missile-ai-research.md`)
- `inject/aiscan.cc` (read only): every country, launcher bases (wings, empty wings with their marked type, missiles per class, ship cell stats, port), stockpile of missile variants. Tables in `/private/tmp/nf_ai_scan_<hour>*.tsv`. Run twice a few game days apart to see production and refills.
- `inject/aiprod.cc` (read only): production lines per country, missile lines with requested factories.
- `inject/aicreate.cc` (WRITES one command): posts a deploy command for an AI ship (input `/private/tmp/nf_ai_create` = `<tag> <ship name part>`); the reference for `src/mk_aiwings.h`.

## Raid map view probes (2026-11-26, `docs/missile-system.md`)
- `inject/mapmode.cc` (read only): current map mode id from the dispatcher and from `FUN_1025871d0`.
- `inject/ctrlvfn.cc` (read only): address of the controller test `vfn +0x3b0` ("unit counters visible").
- `inject/shipunits.cc` (read only): every missile ship with its fleet key, province and the units listed in that province.
- `inject/raidmap_set.cc` (writes four exported switches): `mk_raidmap_filter`, `mk_raidmap_show`, `mk_raidmap_silo`, `mk_raidmap_port`; `mk_raidmap_probe = 1` turns on the `P61`, `P62`, `P63`, `P64` logs.
- `inject/aiw_switch.cc`: sets `mk_ai_wings` (AI wing creation) to the value in `/private/tmp/nf_aiw_value` (0 = off).
- `inject/setflag.cc` + `mod/zz_mk_dbg_war.txt`: force three wars between AI countries (SOV-ENG, CHI-JAP, RAJ-PAK) to see AI raids. Copy the mod file to `md-expansion/common/on_actions` for the test only and remove it afterwards; set `mk_dbg_war_go` with the snippet (name in `/private/tmp/nf_flag_name`). Back up the autosave first (the war ends up in it).
- `inject/aiwtime.cc` (read only): times the read work of `src/mk_aiwings.h` over every country without posting anything (8.4 ms for 564 ship bases on 2026-11-26).
