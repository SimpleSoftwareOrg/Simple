# desk system composition root

Declares `desk_system` (system number 8) with its two subsystems (`guest` in slot 1 with 4 instances, `work` in slot 2
with 9 instances including `club_calls`, `outcall.queue` and `verify_client`), fail-closed initial states, 70 declared
inputs, and 65 external outlets. The `guestmon` and `consolelock` library entries are appended to the catalog and bound
here as inputs and outlets, so both drivers push into the desk log through the ordinary inlet. The
`outcall.request_headers`, `outcall.answered_headers` and `framecheck.wanted` / `framecheck.done` library entries are
appended to the catalog and bound here as outlets and inputs; `work.screen_checks_loaded` is a declared input so the
playbook's local screen checks reach `work.verify_client`. Step budget is 4,194,304 bytes and inbox budget is 131,072
bytes.

`work.verify_client` consumes step questions, folds `work.run_started`, `work.screen_checks_loaded` and
`framecheck.done`, answers local hash and crop checks with `framecheck.wanted` first, and falls back to the vision model
path through `outcall.queue` only on `ASK_MODEL`. Read-back and landmark questions keep the old model path.

See [../README.md](../README.md) for the full route table, cross-subsystem bridge seam, and what stays external.
