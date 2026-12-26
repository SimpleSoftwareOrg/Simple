# `viewerscreens`: per-person A2UI screens with dirty marks

A pure view library beside `lib/view/uiscreens`. It turns application state into A2UI JSON lines for up to 16 viewers, each with their own person number, layout text, open surfaces, and pending press answer. It never allocates, never touches a socket, a clock, or a file, and never decides rights (the look decides what each viewer may see).

## Interface

- `viewerscreens_init(screens, config)` validates `slot_count` (1 to 16), `surface_count` (1 to 16), caller-provided `slots`, `held` and `next` surface arrays (`slot_count * surface_count` initialised `a2ui_view_surface_t` entries), one shared `a2ui_view_scratch_t`, and optional `surface_marks`. Backing-buffer byte sizes are checked for overflow before use. All slots, surface backing buffers, and the scratch buffer are wiped on init.
- `viewerscreens_join(screens, slot, viewer)` clears the slot and scratch, copies the viewer's `person` number and `layout` text (up to `VIEWERSCREENS_LAYOUT_MAX` = 1024 bytes; longer layouts are refused and leave the slot untouched), and marks the slot active. `person == 0` is valid. The layout may point into the slot's own layout, so `viewerscreens_viewer_of` followed by `viewerscreens_join` starts a new session for the same person with the same layout.
- `viewerscreens_set_layout(screens, slot, layout)` stores the new layout (up to 1024 bytes; it too may point into the slot's own layout), wipes every layout byte behind it, and marks all surfaces undrawn so the next refresh redraws them even with `changed == 0`.
- `viewerscreens_leave(screens, slot)` wipes the slot struct, every backing array (`comps`, `props`, `data`, `text`) of both `held` and `next` surfaces for that slot, resets those surfaces, and wipes the shared scratch buffer. Every wipe writes through a `volatile` pointer to `memset`.
- `viewerscreens_refresh(screens, slot, step)` redraws only surfaces of that slot that are not yet drawn or whose marks intersect `step->changed` (64-bit mask, bits 0 to 63). `step` holds `state`, `bytes`, and `changed`. It calls `look->render(draw)` with `state`, `bytes`, `slot`, `viewer`, `surface`, `marks`, `out`, and `scratch`. The look may update `draw->marks` to declare which marks the surface needs. When `step->changed` shares no bit with a drawn surface's marks, `render` is not called. If `look->answered` is set and `step->state != NULL`, it is asked once after the surface loop so a press is answered even when nothing on the page changed.
- `viewerscreens_refresh_all(screens, step)` calls `viewerscreens_refresh` for every active slot.
- `viewerscreens_next(screens, slot, out)` emits the next unit for an active slot: a full surface (`createSurface`, `updateComponents`, `updateDataModel`) the first time, a diff when the slot holds the exact previous drawn generation of that surface with the same id, `deleteSurface` plus full when further behind or the id changed, and `deleteSurface` when a held surface is absent. After all surface units, it emits one `juiAnswered` line if a new press is waiting. A unit larger than `out->room` returns `VIEWERSCREENS_ROOM` and changes nothing. A broken surface, an id over 32 bytes, or a unit that overflows `out->cap` or exceeds 65536 bytes is skipped for the rest of the session and counted once (`viewerscreens_skipped`, capped at `VIEWERSCREENS_SKIP_MOST` = 255; at most `surface_count` <= 16 in practice).
- `viewerscreens_active`, `viewerscreens_viewer_of`, `viewerscreens_skipped`, and `viewerscreens_gen` inspect slot state. The layout from `viewerscreens_viewer_of` points into the slot: its bytes change with the next join, leave or `viewerscreens_set_layout` of that slot.

## The answer to a press

- `answered(state, slot, viewer, &press)` in the look is optional. It names the last press of this connection whose step is stored.
- **It must return false until this connection of exactly this person has itself sent a number.** This package cannot see what a client sent. An answer that names presses only by slot would tell one person about the press of another.
- `viewerscreens_leave` and `viewerscreens_join` forget the last press and drop a waiting answer, because nothing of the session before may stay (R1). This differs from `uiscreens_reset`, which remembers the press named last. A press that `answered` still names after a new join is told again.
- So the application must drop the named press of a slot whenever it calls leave or join.

## Limits

- Slots: 1 to 16 (`VIEWERSCREENS_SLOTS_MAX`).
- Surfaces per slot: 1 to 16 (`VIEWERSCREENS_SURFACES_MAX`).
- Surface id: at most 32 bytes (`VIEWERSCREENS_ID_MAX`).
- Layout text: at most 1024 bytes (`VIEWERSCREENS_LAYOUT_MAX`).
- Dirty marks: 64 bits (`uint64_t`, `VIEWERSCREENS_MARKS_MAX`). A surface with marks `0` is static after its first draw until `viewerscreens_set_layout` or a new `viewerscreens_join`.
- Output unit: at most 65536 bytes (`VIEWERSCREENS_UNIT_MAX`; buffer cap `VIEWERSCREENS_UNIT_ROOM` = 65537).
- Skip counter: counted once per skipped surface in a session, capped at `VIEWERSCREENS_SKIP_MOST` = 255 (at most `surface_count` <= 16 in practice).

## What it does NOT do

- No network, no sign-in, no rights policy, no storage, and no allocation.
- It does not verify that backing buffers passed for different slots or surfaces are disjoint; the caller must supply separate backing memory per slot and per surface.
- When `viewerscreens_refresh` is called with `state == NULL`, `look->answered` is not called, matching `uiscreens`. Note that `look->render` is still called for surfaces that need drawing.

## Memory

Measured on 64-bit Linux with `clang -std=c17 -O2` via `one run he-1588`:

- `sizeof(viewerscreens)` = 184 bytes
- `sizeof(viewerscreens_slot)` = 2,256 bytes
- `sizeof(a2ui_view_surface_t)` = 160 bytes (2 per surface per viewer)
- `sizeof(a2ui_view_comp_t)` = 48 bytes, `sizeof(a2ui_view_prop_t)` = 32 bytes, `sizeof(a2ui_view_data_t)` = 32 bytes
- `sizeof(a2ui_view_scratch_t)` = 131,704 bytes (shared once across all viewers)
- Example 8-surface per-viewer budget (32 components, 64 props, 32 data entries, 8,192 text bytes per surface, double-buffered): **209,616 bytes (204.70 KiB)** per viewer, under the 256 KiB aim.

## Tests

- `viewerscreens_test`: R1 after `leave` and after a direct `join` (every byte of both page buffers and of the scratch is zero, both surface structs are empty, and the slot holds nothing but the new viewer), `a_change_elsewhere_draws_nothing`, dynamic and static marks including bit 63, limits, room handling, skipped surfaces, press answers (including same-press suppression and `state == NULL` skipping `answered`), layout updates, and invalid arguments.
- `viewerscreens_edges_test`: diff emission on consecutive refresh, `VIEWERSCREENS_SURFACES_MAX` (16), exact `VIEWERSCREENS_UNIT_MAX` (65536) and 65537-byte skip with larger `out->cap`, exact 32-byte `VIEWERSCREENS_ID_MAX` limit, skipped surfaces staying skipped, `answered` returning false clearing a waiting press, join and `viewerscreens_set_layout` with the slot's own layout, and leave and join forgetting the last press.
- `viewerscreens_model_test`: 100,000 random steps with 16 viewers checked against a full-page reference model, and a slow viewer taking no lines for 1,000 steps then receiving one whole page.
- `viewerscreens_fuzz`: fuzzes join, leave, layout, marks, refresh, press, room limits, and draining.
