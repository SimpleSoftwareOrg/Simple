#!/usr/bin/env bash
set -euo pipefail
[ "$1 $2 $3 $4 $5 $6" = "run --standalone --auto --format json -m" ] || exit 90
[ "$7" = opencode-go/deepseek-v4.1-flash ] || exit 91
[ "$OPENCODE_API_KEY" = stand-in-for-tests ] || exit 92
[ "$OPENCODE_CONFIG" = /etc/factory/opencode.json ] && [ -r "$OPENCODE_CONFIG" ] || exit 93
[ "$TMPDIR" = /run/factory/tmp ] && [ "$NODE_EXTRA_CA_CERTS" = /run/factory/out/ca.crt ] && [ -r "$NODE_EXTRA_CA_CERTS" ] && [ -d /work/repo/.git/factory ] && [ "$PWD" = /work/repo ] || exit 94
[ "${JUI_TOOLS_CACHE:-}" = /cache/jui-tools ] && [ -w "$JUI_TOOLS_CACHE" ] || exit 99
if [ -n "${STUB_TOOLS:-}" ]; then
  [ "$("$JUI_TOOLS_CACHE/esbuild-$STUB_TOOLS/package/bin/esbuild")" = "$STUB_TOOLS" ] || exit 80
  mkdir -p "$JUI_TOOLS_CACHE/esbuild-9.9.9" && echo made > "$JUI_TOOLS_CACHE/esbuild-9.9.9/made" || exit 81
  if echo planted 2> /dev/null > "$JUI_TOOLS_CACHE/esbuild-$STUB_TOOLS/planted"; then exit 82; fi
  if echo planted 2> /dev/null > "$JUI_TOOLS_CACHE/esbuild-$STUB_TOOLS/package/bin/esbuild"; then exit 83; fi
fi
cat <<'EVENTS'
{"type":"step_start","part":{"type":"step-start"}}
{"type":"tool_use","part":{"tool":"shell","state":{"status":"completed","input":{"command":"printf 'a\nb'\nls"}}}}
{"type":"tool_use","part":{"tool":"edit","state":{"status":"error","input":{"path":"README.md"},"error":"no match"}}}
{"type":"text","part":{"text":"Done.\nThe key is stand-in-for-tests."}}
{"type":"step_finish","part":{"reason":"stop","tokens":{"input":12,"output":3}}}
{"type":"error","error":{"name":"APIError","data":{"message":"bad request"}}}
{"type":"other"}
{"type":"tool_use","part":"plain stand-in-for-tests"}
{"type":"step_finish","part":"plain"}
EVENTS
exit 7
