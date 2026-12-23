# disk_rules

Pure rules that label one disk folder as unknown, garbage, rebuild, or keep with a reason code.
It does no I/O, holds no state, allocates nothing, and sees only the values it is given.

`disk_rules_run` says which run a folder belongs to. The caller looks that run up in the ledger, gives its values as `disk_run` (or NULL when
the ledger has none) and gets the verdict from `disk_rules_judge`. A row with another number counts as no row.

## Rules (first match wins)

| Order | Place | Condition | Verdict |
|---|---|---|---|
| 1 | RUNS, CACHES | Name is not a decimal run number from 1 to 2^56 - 1 with no leading zero | unknown |
| 2 | RUNS, CACHES | No row for that run is given, or one of another run | unknown |
| 3 | RUNS, CACHES | Folder `newest_us` is before the row's `asked_us` | unknown |
| 4 | RUNS, CACHES | Stage is at work (preparing, running, harvesting, publishing, discarding) | keep |
| 5 | RUNS, CACHES | Stage is discarded | garbage |
| 6 | RUNS, CACHES | Stage is published, `pull` is non-zero, and `pull_state` is merged | garbage |
| 7 | RUNS, CACHES | Stage is published otherwise | keep |
| 8 | RUNS, CACHES | Stage is ready | keep |
| 9 | RUNS, CACHES | Stage is failed or any other value | unknown |
| 10 | WORK | Name is `mirror`, `gate-mirror`, `hooks`, `gh`, `runs`, `cache`, `briefs`, or `publish` | keep |
| 11 | WORK | Name is `mirror.aside-TIME` or `gate-mirror.aside-TIME` with TIME a real moment in UTC | garbage if 7 days have passed since the later of TIME and `newest_us`, `mirror_whole`, and no run preparing; else unknown |
| 12 | WORK, OTHER | Read whole, `bytes > 0` and `rebuild_bytes >= 95%` of `bytes` (overflow-free) | rebuild |
| 13 | any | Nothing above matched | unknown |

The numbers of the reasons and labels are stored in the log for ever: never reuse or reorder one, only append. `stored_numbers_never_move` pins them beside the words.

## Global guards

- NULL `facts`, an invalid `name` pointer with non-zero length, or unknown `place` returns unknown with reason 0.
- Any garbage verdict becomes unknown if `whole` is false or `changed` is true.
- OTHER folders are never labeled garbage.
- A WORK or OTHER folder that was not read whole is unknown, unless rule 10 or 11 says what it is: 95 % of the part we saw says nothing about the rest.
- A change or a TIME in the future is never seven days old.
- A `CACHEDIR.TAG` comes from whoever writes the folder, a run of an agent included. So "rebuild" is a hint for a person and never a reason to delete by itself.

## What each garbage rule would get wrong without its guards

- **Discarded run (rule 5):** Without the age check (rule 3), a new log reusing an old run number could delete an older folder from a previous run. Without `whole` and `!changed`, an unread or changing folder could be removed.
- **Merged pull request (rule 6):** Without `pull != 0`, a row marked merged without a real pull could be deleted. Without rule 4 checking active phases first, a merged run that is running again would be deleted. Without rule 3, a reused number could remove an unrelated folder.
- **Set-aside mirror (rule 11):** Without the seven-day wait and `now_us >= newest_us`, a freshly rotated or clock-skewed mirror could be deleted. Without TIME, a mirror that nobody fetched for a week would be garbage in the moment it is set aside, because a rename does not touch the time of its files. Without `mirror_whole`, a mirror could be removed while the current one is incomplete. Without checking that no run is preparing, an in-flight clone step could lose its fallback. Without the global `whole` and `!changed` guard, a half-read or changing directory could be removed.
