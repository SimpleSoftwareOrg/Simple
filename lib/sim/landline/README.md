# lib/sim/landline

A whole landing line in one test: `intake`, `hands` and `order` in one pretended application on the real host of `lib/rt/evhost`, with a simulated
disk and clock. For tests only.

| Target | Does |
|---|---|
| `:app` | the application, its records and the first settings; `order_app_invite` adds one more module as a guest |
| `:world` | runs it: gives records, takes started programs and stored texts, starts the server again at any record, and keeps notes of what happened |
| `:sim` | pretends the repository and the build service, with faults at chosen times (`lib/sim/landworld`) |

A test that has the real programs takes `:world` alone and starts them itself.

`tests/landline_test.c`: 200 changes land in order, each red one goes back with its reason and the next goes on. With 60 changes the server starts
again after every 41st input, with two changes after every single one. The trials fall silent for 20 seconds to 11 hours, some changes never get an
answer, or the settings have a gap.

`tests/landline_promise_test.c`: random courses of offers, withdrawals, stops, starts of the server, changes without an answer or without a
commit, and a missing *latest*. Then all input stops and only one waiting change gets answers. Within a bounded time (600 s for each waiting
change, and the limits of the work that runs) a change lands, leaves, or a door that waits for a person is shut, again and again until nobody
waits; then no door is shut. When nobody gets an answer any more, a door is shut or each waiting change is held with its reason.
