# `line.linebook`

What the log says about the lines of a helper, as one selector, `line.lines`. It has folds only and emits nothing. An application puts
`linebook_module` next to its own module; `lib/drv/linelink` reads the state between two groups, so it knows only what is stored.

Per place (`connection` 1 to 4): `came`, the last `line.in`; `went`, the last `line.out` that was kept; `taken`, the last line the
helper has; and the text of the last 256 kept lines. After a restart all of it comes from the log again.

- A `line.out` is kept when its number is the next one and fewer than 256 lines wait. Else `refused` says why, until a
  `line.refused` is stored. `faults` counts how often that began.
- The state is 16 MiB of static memory: 4 places, 256 lines, 16 KiB. With `check_states` each step reads it all.
- `came` and `taken` are believed as they are: the driver is the only one to push them.
