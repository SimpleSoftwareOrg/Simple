# Simple's ideas carried into UI (draft, lead)

| Simple rule (docs/architecture.md) | What it becomes in UI |
|---|---|
| Modules are pure: events in, events out (§4.1) | A screen is a pure `view(state) → node table`. Input is a pure `hit(node table, input events) → UI events`. No widget holds state: "checked", "open", caret and scroll position are selectors |
| All state is selectors over the stored log (§5) | Focus, hover, scroll, text being typed are folded from logged input events. The frame is derived state: never stored, recomputed on replay |
| Every event is stored, reads included (§1) | Raw input is logged once per frame as one batch event (pointer, keys, the frame's time). The renderer driver logs "frame presented" with the display-list hash. Replay compares hashes, not pixels |
| Static memory, every cap is designed behaviour (§4.5) | Fixed node, primitive, glyph and per-tile capacities. Overflow is visible and decided ("12 more", a marked tile), and a generated test fills each cap |
| No recursion, bounded stack and instructions (§3.1) | Layout with no cycles: information flows one way per pass, the pass count is a constant, every loop has a constant bound. No fixpoint, no relayout |
| Drivers do I/O only, decide nothing (§12.1) | Two drivers: OS input → input event; display list → GPU → "presented" event. Layout, hit testing and focus are pure modules |
| Time and randomness arrive as events (§4.1) | Animation is a function of the frame's logged time stamp, never of a clock read inside the UI |
| Catalogs are append-only and hashed (§6) | Component kinds, the node layout and the design tokens are catalog entries. Changing a token is a new entry |
| Deterministic gates on every change (§13) | Frame invariants (containment, overlap, tap size, text fits, contrast, tokens only) run as a gate, over every width, and under fuzzing |
| One test and one proof shape per module | Every view is tested the same way: state bytes in, node table bytes out; layout is checked the same way for every screen |

## Layout without cycles

CSS-style layout has cycles: a parent's height depends on children whose wrapping depends on the parent's width;
percentages and intrinsic sizes need several passes. The UI analogue of "no recursion" is a fixed direction:

- Nodes are stored parent-first (`parent < index`), so the tree cannot contain a cycle and every pass is a
  single loop in index order.
- Sizes flow top-down only: a node's rect is a function of its parent's rect, the parent's grid (tracks in
  token units) and its own slot. Children never size their parent.
- Content that does not fit is clipped, ellipsized or put in a scroll container, as designed overflow.
- Integer pixels everywhere logic can see them, so layout is bit-exact on any CPU and any GPU.
