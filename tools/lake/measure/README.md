# tools/lake/measure

Writes the figures of machines and the times of steps, lines and taps into the lake as Parquet, by day and by minute, and removes them at
their end date. The rows come from the files of the collector (`tools/measure/file`), printed by `tools/measure/print`.

```
python3 -I -B tools/lake/measure/measures.py CONFIG import [--dry]
```

Made for a run each minute. DuckDB is `duckdb==2.0.1` through `uv run --offline`, as in `../tables`; `--dry` needs none.

## Configuration

A private text file. Blank lines and lines that begin with `#` are left out. Paths are whole or begin with `~`.

| Line | Meaning |
|---|---|
| `lake FILE` | the configuration of `../tables`: folder of the lake, `free` and `most` |
| `measureprint FILE` | the built program |
| `files HUB DIR` | a folder with files of one collector; HUB is 1 to 999 and stays the same for ever; 1 to 16 such lines |
| `keep WORD DAYS` | another end date, 1 to 3650 days |

| WORD | Kinds | Kept without a line |
|---|---|---|
| `machine` | `machine`, each second | 14 days |
| `minute` | the minute values | 731 days |
| `trace` | `step`, `wire`, `tap`, all rows | 14 days |
| `few` | of these the slow, the failed and 1 of 100 | 90 days |
| `use` | `visit`, `seen`, `trouble` | 30 days |
| `rest` | `source`, `count`, `lost`, `closed` | 14 days |

`few` is not shorter than `trace`, `minute` not shorter than `machine`. Days count from the end of the UTC day, so each row is kept at least so long.

## Files

| File | Holds |
|---|---|
| `LAKE/measure/<kind>/<yyyy-mm-dd>/part-<hub>-<time>-<start>-<writer>-<first>-<last>.parquet` | new rows of one run, out of `m-<time>-<start>.raw` |
| `.../day.parquet` | all rows of a day that is over, joined 10 minutes after its end |
| `.../few.parquet` | what is left of a day of `step`, `wire` or `tap` after 14 days |
| `LAKE/minute/machine/<yyyy-mm>.parquet` | the minute values |
| `LAKE/measure/marks/<yyyy-mm-dd>.json` | how far each file of the collector was read. **Without it the rows come twice: never delete one by hand** |
| `LAKE/measure/batch/` | the change that is being made. It belongs to the program: never put anything there |

Ask with `measure/<kind>/*/*.parquet`.

- **Columns:** `hub`, `file_start` (the start number in the name of the file), then those of `measureprint` with its names and its writing of texts.
  Not known is empty; an empty `element` is an empty text, because it has a meaning. `hub`, `file_start`, `writer` and `number` name a row.
- **Day:** that of `time_us`. Without a time, or with one that lies two days or more after the day of the file, a row lies on the day of its file.
  An earlier time keeps its own day.
- A `source` that a new file tells again is stored once.
- **Minute values:** `machine`, `minute_us` (begin), `seconds` (different seconds that have a line; 59 is normal now and then), and for each figure
  `_mean`, `_least` and `_most`. The mean counts each line by its `span_ms` and is rounded down, so parts may miss their sum by a little.
  `lost` and `bent` are added up, and all three columns hold the sum. A figure that no line of the minute knows is empty.
  Lines of `fold` 1 only. They are made when the day is joined, not before.

## What stays after 14 days

These borders are a judgement, not a measurement:

- `tap`: failed or without an answer; reaction over 100 ms; answered or drawn after more than 1 s; or 1 of 100 (`press_session` + `press_number` can be
  divided by 100).
- `wire`: each line of a tap that stays, and of the same 1 of 100; without a press 1 of 100 (`connection` + `line`).
- `step`: something was refused; one step of over 100 ms, or a single step that waited over 100 ms; or 1 of 100 (`seq`, for a sum `number`).
- **The steps of a slow tap do not stay because of the tap**: only the stored events join the two.

## Rules

- **R6. The seconds of a day go only when its minutes are stored and read back.** A shortened day is read back too. Nothing is made from `use` and
  `rest` here, so their days go at their date.
- Files that arrive late join their day, and the rows that are there make their minutes anew. Older rows may be gone, so a stored minute stays when no
  row of it is there, or when it holds more seconds than the rows that are. When a day goes at its end date, only missing minutes are added.
- A row whose last date has passed is not taken, only counted. Files of the collector are read up to 90 days after the day in their name.
- Each change is made aside, synced and renamed; the next run finishes or drops one that was cut off. Old files go before new ones come: a reader may
  miss rows of a day for a moment, but never sees one twice.
- Only regular files with exactly these names are read or removed. The one exception is `measure/batch`: each run removes that folder with everything
  in it, whatever its name. `--dry` prints what would go: `remove FILE`, `shorten FOLDER`.
- Old days are put in order before the check for room, so a full lake still gets smaller.
- **Made again:** without `LAKE/measure` and `LAKE/minute`, two runs make the same tables from the same files. The collector keeps its files 48 hours:
  older days have no other source. The minute values are the ones to back up, because after 14 days nothing else holds them.

## Exit codes

Those of `../tables/lake_files.py`: 0 done, 1 usage, 2 configuration, 3 lake folder or notes, 4 a file or folder of a collector cannot be read and the
others are done, 5 too little room, 6 DuckDB, `measureprint` or writing failed, 7 another import is at work.

## Tests

CI does not run them. They need no built program: a stand-in prints made-up rows in the form of `measureprint`.

```
python3 -B tools/lake/measure/tests/test_measures.py -v
python3 -B tools/lake/measure/tests/test_measures_cut.py -v
python3 -B tools/lake/measure/tests/test_measures_names.py -v
```
