#!/usr/bin/env bash
set -euo pipefail
[ "$1 $2 $3 $4 $5 $6" = "run --standalone --auto --format json -m" ] || exit 90
[ "$7" = opencode-go/deepseek-v4.1-flash ] || exit 91
[ "$OPENCODE_API_KEY" = fake-key-for-tests ] || exit 92
[ "$OPENCODE_CONFIG" = /etc/factory/opencode.json ] && [ -r "$OPENCODE_CONFIG" ] || exit 93
[ "$TMPDIR" = /cache/tmp ] && [ -d /work/repo/.git/factory ] && [ "$PWD" = /work/repo ] || exit 94
[ "${JUI_TOOLS_CACHE:-}" = "${STUB_TOOLS:-}" ] || exit 99
cat <<'EVENTS'
{"type":"step_start","part":{"type":"step-start"}}
{"type":"tool_use","part":{"tool":"shell","state":{"status":"completed","input":{"command":"printf 'a\nb'\nls"}}}}
{"type":"tool_use","part":{"tool":"edit","state":{"status":"error","input":{"path":"README.md"},"error":"no match"}}}
{"type":"text","part":{"text":"Done.\nThe key is fake-key-for-tests."}}
{"type":"step_finish","part":{"reason":"stop","tokens":{"input":12,"output":3}}}
{"type":"error","error":{"name":"APIError","data":{"message":"bad request"}}}
{"type":"other"}
{"type":"tool_use","part":"plain fake-key-for-tests"}
{"type":"step_finish","part":"plain"}
EVENTS
exit 7
