# lib/sim/guardhost

A test alone: `lib/mod/stepguard` in a real host (`lib/rt/evhost`, refusal limit 8) with the real clock driver
(`lib/drv/clock`), on a simulated disk and clock. A second module is refused on every `till.ask`, and on every tick when
the test says so.

`guardhost_test` shows that the report is stored after the third refused step of one a minute and that the host stops at
the eighth; that eight at once, or eight refused ticks, are reported by the next start; and that a replay of the file
(`lib/rt/evreplay`) gives the same bytes and the same state.
