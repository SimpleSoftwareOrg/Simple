# Reads a screen may use

`club_screens_sources` is the application's answer for `rows_sources_check` (`lib/view/rows`): the reads that have named
columns (`shifts.mine`, `calendar.upcoming`) and the reads that are never a source, each with the sentence an agent gets.
`closed_test` fails when a closed read is given columns. A new source is added here, beside its columns.
