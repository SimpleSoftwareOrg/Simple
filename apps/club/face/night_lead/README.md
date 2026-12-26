# night_lead

Pure package that builds the opening words (`lead` row) for the "Tonight" join from the rows already read by `night`, calling `lead_write_into` from `apps/club/face/lead`.

It performs no new read, reads no clock, stores no state, and allocates no memory.

## Public API (`night_lead.h`)

- `night_lead_emit(rows *builder, const night_lead_source *source, const night_lead_cols *cols, night_lead_skip *skip)` returns `true` when `lead_write_into` succeeds and the `lead` row is emitted (with empty columns omitted). On refusal (including invalid UTF-8), it emits nothing, clears `*skip` (`active = false`), and returns `false`.
- `night_lead_is_calm_same(core_str_t text)` returns `true` when `text` equals `"No event on this night."`.

## Mapping

- Events: valid running events from `source->running` (when `running_state == NIGHT_LEAD_STATE_READ` and `cal_has_night`) come first with `is_running = true`, `from` empty, and `until` formatted from `end` (`0..1439`) as `HH:MM`. Valid events of this night (`event_first_bits`) follow with `is_running = false`, `is_over` from `over == "1"`, and `from`/`until` split from `time_words` on the first `" to "`.
- More than `LEAD_EVENTS_MAX` (8) events: non-over events beyond the first 8 and `cal_rest` are added into `events_left` (saturating at `UINT32_MAX`).
- Shift: `LEAD_SHIFT_UNKNOWN` if calendar or shifts were not read, were not for the asker, or were cut off (`rows_data_rest` > 0 or more than 40 shift rows). `LEAD_SHIFT_NONE` only when shifts were read whole with no shift for this night, no running shift, no gone/undated/orphan shift, and no running-event shift past the event limit. A shift of an earlier night that still runs is `LEAD_SHIFT_RUNNING`; a shift of this night is `LEAD_SHIFT_BEFORE`; `LEAD_SHIFT_OVER` is not used. `place`, `from`, and `until` are parsed from `work_words`.
- `next`: left empty because `calendar_view_night_table` provides no separate name for the next night's event.
- `skip`: records the leading event id (running or this night) and the shown shift row id so `night` omits duplicated name/hours/shift lines while preserving notes, tickets, state, and line-up.

## Stack frames and bounded work

- `src/night_lead_call.c` chains three non-recursive stack frames (`name[200]`, `first[260]`, `second[260]`) so every frame stays under 512 bytes without mutable static memory or heap allocation.
- Every loop over source rows is bounded by `NIGHT_LEAD_ROWS_MAX` (40); string scans (`night_lead_text_split_to`, `night_lead_text_last_comma`) are single linear passes over the cell text.
