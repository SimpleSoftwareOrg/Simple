# tools/e2e/desk/kit: scene value and reply helpers

The small stateless helpers of the desk end-to-end scene kit. The parent `tools/e2e/desk` package
holds the scene state and cases, and depends on this package.

## Layout

| File | What it holds |
|---|---|
| `desk_scene_kit.h` | kit API: conversions, hashing, JSON and key-run parsers, club reply helpers |
| `src/scene_util.c` | bounds-checked value conversions, byte helpers, JSON key extraction and key-run extraction |
| `src/scene_club.c` | scripted club action detection, JSON-RPC reply building, request recording and report field parsing |

## Behaviour and limits

All helpers work on caller buffers and caller `desk_scene` storage; nothing is allocated and no file-scope
state is mutable. Parsers return false on a missing key, a truncated or malformed value, a control byte in
a JSON string, or a destination buffer overflow. `desk_scene_parse_u64_span` accepts only digits and
refuses a value above the 64-bit maximum or a text longer than 20 bytes. The key-run parser returns false
for an unknown line shape or a QMP key line without a `down` flag. Club reply building returns false when
the output buffer cannot hold the escaped envelope; recording keeps at most the scene's request, body,
authorization and header capacities, and truncates longer fields at those capacities.
