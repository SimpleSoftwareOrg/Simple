# lib/view/a2ui

Pure, fixed-capacity view library that turns a caller-owned A2UI surface description (components and data model)
into A2UI v1.0 JSON-lines messages using `lib/fmt/jw` and `lib/fmt/a2uiwire`. No allocation, no recursion,
no I/O, and no mutable static data.

## Contract

- Capacities are supplied at `a2ui_view_init` via `a2ui_view_caps_t` (`component_cap`, `prop_cap`, `data_cap`,
  `text_cap`) together with caller-owned storage in `a2ui_view_mem_t`. `data_cap` is at most 4,096; a larger
  `data_cap` is refused at `a2ui_view_init` with `A2UI_VIEW_CAP_DATA`.
- `a2ui_view_scratch_t` is 131,704 bytes (`0x20278` on x86_64 Linux): it holds `a2ui_out_scratch_t`, `jpull_t`,
  and a 65,536-byte `json_room` buffer.
- Refusals return a specific `a2ui_view_rc_t` (`A2UI_VIEW_CAP_COMPONENTS`, `A2UI_VIEW_CAP_PROPS`,
  `A2UI_VIEW_CAP_DATA`, `A2UI_VIEW_CAP_TEXT`, `A2UI_VIEW_DUP_ID`, `A2UI_VIEW_DUP_PROP`, `A2UI_VIEW_DUP_PATH`,
  `A2UI_VIEW_BAD_JSON`, `A2UI_VIEW_BAD_UTF8`, `A2UI_VIEW_DEPTH`, `A2UI_VIEW_OVERFLOW`, `A2UI_VIEW_BAD_PATH`,
  `A2UI_VIEW_MIXED_CONTAINER`, `A2UI_VIEW_SECRET_FIELD`, `A2UI_VIEW_BAD_ARG`) and leave the surface unchanged and the output buffer
  length unchanged (never a cut line).
- After any refusal, the caller must keep its previous description as the current one and advance to `next`
  only after the emit returns `A2UI_VIEW_OK` and the bytes are sent.
- After `A2UI_VIEW_OVERFLOW` caused by the caller's output buffer, `core_buf_t`'s sticky overflow flag stays
  set; the caller must re-initialise the output buffer with `core_buf_init` before reusing it.
- `a2ui_view_set_meta` requires `"version"` to be `"1.0"` and copies metadata into caller text memory.
- Components are added in order with `a2ui_view_begin_component`, then properties with `a2ui_view_prop_json`,
  `a2ui_view_prop_str`, or `a2ui_view_prop_children`. Component JSON keys are emitted in the order
  `id`, `component`, then properties in the order described by the caller.
- Property keys `"id"` and `"component"` are reserved and refused with `A2UI_VIEW_DUP_PROP`; nothing is added
  or emitted.
- No password field: `"variant"` with `"obscured"`, or with an object (a binding or a call that could give it later), is
  refused with `A2UI_VIEW_SECRET_FIELD`. A renderer keeps what is typed into such a field and sends it back as an action,
  which the server stores. A secret is typed into the native field of the key page, which the server never sees.
- Property and data-model JSON fragments are validated and compacted via `lib/fmt/jpull` and `lib/fmt/jw`
  before storage. Data-model paths must be valid RFC 6901 JSON Pointers starting with `/` (for example `/count`).
- Build-time data-path refusals (typed, leaving the surface unchanged and emitting nothing):
  - Empty segments (for example `//a`, `/a//b`, `/a/`) are refused with `A2UI_VIEW_BAD_PATH`.
  - Forbidden segments (`__proto__`, `constructor`, `prototype`) are refused with `A2UI_VIEW_BAD_PATH`.
  - Numeric segments (all ASCII digits) that are not valid array indices (leading zero, more than 9 digits,
    or value over 4095) are refused with `A2UI_VIEW_BAD_PATH`.
  - Duplicate or overlapping paths where one is a prefix of the other at a segment boundary (for example `/a`
    with `/a/b`, in either order) are refused with `A2UI_VIEW_DUP_PATH`. Non-overlapping siblings that share
    only a string prefix (for example `/a` with `/ab`) are allowed.
  - A container below the top level with both numeric and non-numeric child segments (for example `/a/0` and
    `/a/name`) is refused with `A2UI_VIEW_MIXED_CONTAINER`. Because the data-model root is always an object,
    digit keys next to named keys at the top level (for example `/0` and `/x`) are allowed.
  - A data path whose top-level JSON value is `null` (including whitespace-padded `" null "`) is refused at
    build with `A2UI_VIEW_BAD_JSON`; nothing is added or emitted. `null` values nested inside objects or
    arrays remain allowed.
  The overlap and mixed-container checks scan existing entries linearly on each insert, so building `n` paths
  costs `n(n-1)/2` comparisons (about 8.4 million comparisons at `data_cap = 4,096`).
- Strict renderers require a `root` component on every component update; the caller must supply one.
- `a2ui_view_emit_full` emits a full resend for a new connection:
  1. `createSurface`
  2. `updateComponents` (when at least one component is present)
  3. `updateDataModel` without `path` containing single-segment entries as a root JSON object (when present),
     followed by one `updateDataModel` with `path` for each multi-segment entry.
- `a2ui_view_send_data_first` turns 2 and 3 round for one surface, in a full resend and in a diff: the values go before the
  components. A page whose buttons have `@checks` needs it: a renderer may draw between two lines, and a button whose value
  has not come yet is off for that moment, so a press on it is lost. `a2ui_view_reset` takes it back. The example session
  (`tests/skeleton.server.jsonl`) keeps the order above.
- `a2ui_view_emit_diff` compares `prev_surface` and `next_surface` (requiring matching `surface_id`) and is
  all-or-nothing (any refusal drops every line):
  - When any component id present in `prev_surface` is absent from `next_surface`, it emits `deleteSurface`
    followed by a full resend of `next_surface`. Because `deleteSurface` tears down the surface, the peer
    loses its own view state for that surface, the caller's buffer must hold the complete resend, and all
    components must fit in a single `updateComponents` wire line.
  - Otherwise, it emits `updateComponents` with only added or changed components (omitted when none changed),
    then applies the top-level key reset rule before ordinary data updates. For each top-level data-model key
    under which any path was removed or any container changed kind (primitive to container or back, object to
    array or back), it emits one `updateDataModel` with `value: null` on that top-level key, followed by every
    path of `next_surface` under that key in description order, and skips ordinary updates for that key so no
    line is sent twice. The cost of this rule is that a removal or kind change under a top-level key resends
    every surviving path under that key rather than only the changed leaf. Reset decisions are computed once
    per distinct top-level key in a single pass over `prev_surface`, stored in `scratch->json_room` alongside
    a fixed-size open-addressed hash table (8,192 slots; `data_cap` is at most 4,096). Deciding resets is
    `O(n * k)` for `k` top-level keys needing a reset: linear when one key holds all paths, growing with the
    number of keys needing a reset up to about `n²/2`. Emitting resets and skipping their ordinary updates is
    also `O(n * k)`. Remaining added or changed paths are emitted as ordinary `updateDataModel` updates.
    Equal surfaces emit nothing.
- All wire lines are written through `lib/fmt/a2uiwire` (`a2ui_encode_create_surface`,
  `a2ui_encode_update_components`, `a2ui_encode_update_data_model`, `a2ui_encode_delete_surface`); encoder
  refusals (including lines over `A2UI_MAX_OUTBOUND_LINE`, 65,536 bytes) are propagated as `a2ui_view_rc_t`
  refusals with the output buffer truncated back to its starting length. All changed components in one diff
  must fit in a single `updateComponents` wire line.

## Fixture

`tests/skeleton.server.jsonl` is a byte-for-byte copy of `lib/fmt/a2uiwire/tests/session.server.jsonl`.
The `skeleton_matches_fixture_byte_for_byte` test in `tests/a2ui_test.c` verifies that `a2ui_view_emit_full`
produces lines 1–3 exactly and `a2ui_view_emit_diff` from `count: 0` to `count: 1` produces line 4 exactly.

## Tests and fuzz target

- `a2ui_peer` (`tests/a2ui_peer.{c,h}`, `tests/a2ui_peer_tree.c`, `tests/a2ui_peer_check.c`) is a real tree
  model matching the renderer's data-model rules: empty path segments are dropped, no path or `/` replaces the
  whole model with any value type (`null` gives an empty object), `~0` and `~1` are decoded, forbidden segments
  (`__proto__`, `constructor`, `prototype`) are refused, missing containers are created as arrays when the next
  segment is all digits and as objects otherwise, existing objects keep treating digit segments as keys, array
  indices allow no leading zero / at most 9 digits / value at most 4095 with gap null padding, sets replace the
  whole subtree, `null` at an object key deletes the key while keeping an empty parent, `null` at an array
  index sets that element to `null` keeping length, `null` at a missing path is a no-op, a `null` whose final
  parent is a primitive or whose final array index is invalid is a silent no-op, a `null` node in the middle
  of a path counts as missing (a set through it creates the container in its place; a `null` through it is a
  no-op), and setting or nulling through a non-null primitive or bad index above the final parent is refused.
  Every refusal fails the test. In strict mode, `createSurface` on an active surface, `updateComponents` on an
  inactive surface, and `updateComponents` without a `root` component are refused. Components are upserted by
  id, `deleteSurface` clears everything, and after each component update reachability from `root` is checked
  at full depth. Expected states are built by applying the next description's paths in order to an empty tree.
  Objects compare without regard to member order; arrays compare in order.
- `a2ui_test` checks: skeleton fixture byte-for-byte match (with peer equality and transitive reachability),
  equal input emits nothing, list data growth by one row (one `updateDataModel` line, not a resend),
  removed data path emits `null`, ancestor-to-descendant and descendant-to-ancestor transitions, component
  removal emitting `deleteSurface` followed by a full resend all-or-nothing, overlapping and reserved key
  refusals, capacity limits and limit+1 refusals, bad-arg/bad-JSON/overflow refusals, and the 65,536-byte wire
  line cap.
- `a2ui_tree_test` checks: list shrinking at the end and in the middle, removing the last child of a group
  (leaving no empty object), nested arrays and objects inside arrays, removing a whole top-level key and
  removing everything, primitive-to-container and back, object-to-array and back, build-time path,
  mixed-container (below top level only, allowing `/0` with `/x`), and top-level `null` refusals, the peer's
  corrected null rules (including setting and nulling through a padded hole), strict surface lifecycle and
  missing-`root` refusals, a single-key diff at `data_cap = 4,096` shrinking and growing by one row, and
  the refusal of `data_cap` above 4,096.
- `a2ui_fuzz` links `a2ui_peer`, generates connected component trees with `root` and nested children, data
  paths including numeric segments (`/lst/0`, `/lst/1`, `/lst/2`), holes (`/lst/5`), top-level digit keys
  (`/0`, `/1`), kind changes and removals, checks that top-level `null` values are refused at build without
  changing `data_count`, varies its refusal buffer size from fuzz bytes (`16` to `1,036` bytes) so cuts can
  land between any two lines, verifies after a refused emit that the buffer length is 0, the peer state is
  unchanged, and `prev_surface` and its backing storage are unchanged, and checks both `peer_equals` and
  `peer_all_reachable_from_root`.
- Acceptance by JUI is not checked here and is left to #281.
