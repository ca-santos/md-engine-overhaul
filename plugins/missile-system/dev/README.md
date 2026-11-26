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
