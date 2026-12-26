# lib/sim/nastyserve

Makes a good fake of an outside service misbehave on purpose. It sits between `lib/sim/hostsim` and the fake:
`nastyserve_serve` is the `serve` of the host, each fake keeps the same signature and is never changed. Nothing leaves
the process. The storage is the caller's: `nastyserve`, the fakes, the orders and the clock live as long as the host.

A `nastyserve_fake` has a host name, `serve`, and `knows`, which says whether the fake has an answer for a request.

## What can happen

| Kind | The app gets | Work done | `value` |
|---|---|---|---|
| `LATE` | the answer, late; a time-out when it comes after the deadline | yes | milliseconds, drawn up to 20,000 |
| `LOST` | a time-out at the deadline | yes | none |
| `NOT_REACHED` | `HTTPS_UNREACHABLE` | no | none |
| `BUSY`, `BUSY_WAIT` | status 429, without or with a time to wait | no | seconds, drawn up to 600; `BUSY`: none |
| `SERVER_ERROR` | the status, no body | no | 500 to 599, drawn up to 504 |
| `TOO_LARGE` | `HTTPS_TOO_LARGE` | yes | none |
| `CUT` | the first `value - 1` bytes | yes | modulo the length |
| `EMPTY_LIST`, `MISSING_FIELD`, `OTHER_TYPE`, `LONG_TEXT`, `EDGE_NUMBER`, `FOREIGN_LETTERS` | one changed place in the JSON | yes | place and variant, modulo their number |
| `MESSAGE_LATE`, `MESSAGE_TWICE` | a message from outside, late, or now and again later | | milliseconds, drawn up to 3,600,000 |

`value` 0 lets the seed choose; a kind with "none" takes only 0. `LONG_TEXT` has 10,000 letters. Changed JSON stays
valid (`nastyserve_keeps_json`), only `CUT` may break it. When an answer has no such place, or no room for the change,
the good answer goes out and `counts.passed_over` grows.

## Two ways to choose

- **Orders**: "the 3rd exchange with this host: late, 8 seconds". One order for each exchange or message of a host.
- **A seed and `share_ppm`**, a share per kind in parts per million. Exchanges and messages have separate shares.

An order goes before the seed. Each choice hangs only on the seed, the host's name and the number of the exchange, so
taking one order away, or adding a fake, moves no other choice. A request that `knows` refuses has no number.

`nastyserve_log_at` gives the first 1,024 misbehaviours as orders with their values. Given back as orders, with the
same requests, they repeat the run without a seed.

## What it finds

- `nastyserve_unknown` names the first request that no fake knows; `counts.unknown` counts them. The app gets
  `HTTPS_UNREACHABLE`. There are two ways to get there:
  - No fake has the host, or `knows` refuses the request. The fake is not called, and no order applies.
  - `knows` accepts the request, but the fake returns `HTTPS_UNREACHABLE` without an exchange. This request has taken
    a number. `NOT_REACHED`, `BUSY`, `BUSY_WAIT` and `SERVER_ERROR` never call the fake, so at that number they go
    first and the request is not counted as unknown.

  So `knows` must be exact, and a fake must not use that answer to play a service that is down: order `NOT_REACHED`.
- `nastyserve_done_twice` gives, one by one, the requests carried out more than once at a fake with `once`. The same
  request means the same method, host, path and body. `GET` and `HEAD` are never named. A request counts as carried
  out when the fake answered below status 400, or when its answer was lost after the exchange.
- Up to 1,024 different requests are kept; more count in `counts.not_kept`.

Headers are not compared. A service that recognises a repeat by a header needs a fake without `once`.

`nastyserve_message` says when, and how often, the caller hands over a message from outside. It hands over nothing.

## Checks

| File | Shows |
|---|---|
| `nastyserve_outside_test.c` | each kind over `hostsim`, with a small app that stores what it read |
| `nastyserve_strange_test.c` | strange data, as the app reads it |
| `nastyserve_seed_test.c` | the same seed, the log as orders, one order less |
| `nastyserve_place_test.c` | which places are changed, and that the JSON stays valid |
| `nastyserve_edge_test.c` | refused settings, limits, shares, the same work |
| `nastyserve_fuzz.c` | any answer body, any kind of strange data (`CUT` to `FOREIGN_LETTERS`) |
