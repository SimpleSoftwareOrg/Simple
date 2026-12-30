# posting_zone

Pure shared helper for `systems/posting`: the arithmetic between UTC seconds and the local time of a zone given as a
setting, and the calendar days under it. No catalog, no state, no allocation, no libc time functions.

`posting_zone_setting` (16 bytes) is the helper's own type. Each user converts its zone to it, field by field.

| Field | Meaning |
|---|---|
| `std_offset_s`, `dst_offset_s` | offsets from UTC in seconds, -64800 to 64800 |
| `dst_start_month`, `dst_end_month` | 1 to 12, different; summer time switches on the last Sunday of the month |
| `dst_start_hour_utc`, `dst_end_hour_utc` | 0 to 23, the UTC hour of the switch |
| `reserved` | all zero |

A zone without summer time has both months and both hours zero and two equal offsets. The all-zero setting is UTC.
The start month may be later than the end month (summer over new year).

| Function | Result |
|---|---|
| `posting_zone_valid(zone)` | true when the setting obeys the table above; false for NULL |
| `posting_zone_is_dst(zone, utc)` | true inside summer time |
| `posting_zone_offset_s(zone, utc)` | the offset at that instant |
| `posting_zone_local_date(zone, utc, &date)` | the local date, minute and week day (0 Monday .. 6 Sunday) |
| `posting_zone_floor_div`, `_weekday`, `_month_days`, `_day_from_civil`, `_civil_from_day` | calendar primitives |

## Limits and failure cases

- A NULL or invalid setting has offset 0 and no summer time, so its local date is the UTC date.
- `is_dst` and `offset_s` clamp `utc` to 1970-01-01 .. 2199-12-31 23:59:59.
- `local_date` returns false for a NULL `date`, when `utc` plus the offset overflows, or when the local day is outside
  day 0 (1970-01-01) to day 84005 (2199-12-31).
- `month_days` of a month outside 1 to 12 is 31. The other primitives expect values of the supported years.

`lib/fmt/eutime` knows only the European Union rule; here the rule is a setting.

`posting_zone_day_from_civil` answers for the years 1 to 9999: a month that is none gives a day long before them, and a day behind the end of its month goes on in the next. `posting_zone_civil_from_day` gives the first or the last day of these years for a day outside them.
