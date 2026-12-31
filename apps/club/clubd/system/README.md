# `system`: the page "System" gets its figures

`clubd_page_system_told(held, ports, ask)` looks whether the person may see a read of the page and only then asks the program for the request times and
fills `ask->system`. The figures are taken once for all reads of a look: again only when the second or the number of requests is another one.
`clubd_page_system_mark(held, ports, now_utc)` hashes only the non-event values shown on the page (rounded as shown) and clears `taken_utc` so the next read refreshes.

It also gives the requests the words that people know: "Money, set income" for `money.set_income`, the title of a page for a page.
