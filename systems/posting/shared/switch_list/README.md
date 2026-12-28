# switch_list

Pure shared helper for `systems/posting`: what a channel would send by itself when it is switched on. The caller hands over
every place through `read(facts, place, &item)`, in any stable order; nothing is stored, allocated or timed here.

- `switch_list_sum_of` counts all things, counts those whose week changed, and builds the code over all of them.
- `switch_list_write` writes one page of 16 lines in sorted order and the code on the last page, or nothing for an empty list.
- `switch_list_code_fits` says whether a given text is exactly the code of a non-empty list.

The caller must supply the places, a stable `read`, the zone and tool name, and a text room that is either large enough or
small enough to be refused whole (`is_full`, `used` unchanged). A list with count 0 writes nothing and fits any code; one
that cannot be read has the largest count and fits none.

Not known here: the text of a thing (its revision stands for it), the clock, `from`, or whether a switch is allowed.

Bounds of each search: a page is found in at most `ceil(count / 16)` passes over `places`; each pass keeps 16 places and
compares each candidate with at most 16 kept places by binary search, so a page costs a small multiple of `places` times
the page number. `sum_of` and `write` scan places or the page once. The first words use `posting_utf8_prefix` once,
bounded by 60 bytes.
