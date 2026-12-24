#!/usr/bin/env bash
set -euo pipefail
own="$HOME/.gemini/antigravity-cli/antigravity-oauth-token-unified"
kept="$(< "$own")"
[ "${STUB_RENEWS:-}" != place ] || : > "$own"
[ "${STUB_RENEWS:-}" != rename ] || { printf '{}\n' > "$own.new" && chmod 600 "$own.new" && mv "$own.new" "$own"; }
[ -z "${STUB_ENDS:-}" ] || exit "$STUB_ENDS"
[ "$1" = -p ] && [[ "$2" == *"/work/brief/brief.md"* ]] || exit 90
[ "${*:3}" = "--output-format stream-json --no-server --dangerously-skip-permissions --settings /etc/factory/agy.json --model gemini-test" ] || exit 91
[ "$AGY_CLI_FORCE_FILE_TOKEN_STORAGE" = 1 ] && [ -r /etc/factory/agy.json ] && [ -z "${OPENCODE_API_KEY:-}" ] || exit 92
[ "$SSL_CERT_FILE" = /run/factory/out/ca.crt ] && (: < /dev/tcp/127.0.0.1/443) || exit 89
[ "$TMPDIR" = /run/factory/tmp ] && [ -d "$TMPDIR" ] && [ -d /work/repo/.git/factory ] && [ "$PWD" = /work/repo ] || exit 93
[ "$(stat -c '%a %a' "$own" | cut -d' ' -f1)" = 600 ] && [ "$(stat -c %a "$HOME/.gemini")" = 700 ] || exit 94
[ "$(stat -f -c %T "$own")" = tmpfs ] && [ "$(df --output=target "$own" | tail -n 1)" = /tmp ] || exit 95
starts() { printf '#!/bin/sh\n' > "$1/probe" && chmod 700 "$1/probe" && "$1/probe" 2> /dev/null; }
starts "$TMPDIR" || exit 97
if starts "$HOME" || starts "$HOME/.gemini" || starts "${own%/*}"; then exit 98; fi
rm -f "$TMPDIR/probe" "$HOME/probe" "$HOME/.gemini/probe" "${own%/*}/probe"
[ "${JUI_TOOLS_CACHE:-}" = /cache/jui-tools ] && [ -w "$JUI_TOOLS_CACHE" ] || exit 99
if [ -n "${STUB_TOOLS:-}" ]; then
  [ "$("$JUI_TOOLS_CACHE/esbuild-$STUB_TOOLS/package/bin/esbuild")" = "$STUB_TOOLS" ] || exit 80
  mkdir -p "$JUI_TOOLS_CACHE/esbuild-9.9.9" && echo made > "$JUI_TOOLS_CACHE/esbuild-9.9.9/made" || exit 81
  if echo planted 2> /dev/null > "$JUI_TOOLS_CACHE/esbuild-$STUB_TOOLS/planted"; then exit 82; fi
  if echo planted 2> /dev/null > "$JUI_TOOLS_CACHE/esbuild-$STUB_TOOLS/package/bin/esbuild"; then exit 83; fi
fi
if echo planted 2> /dev/null > /run/factory/agy-login/planted; then exit 96; fi
access="$(jq -r .token.access_token <<< "$kept")"
refresh="$(jq -r .token.refresh_token <<< "$kept")"
fresh="ya29.renewed-in-the-copy-only"
later="1//0renewed-in-the-copy-only-too"
bearer="eyJyZW5ld2Vk.eyJyZW5ld2Vk.cmVuZXdlZA"
sleep 0.0$((RANDOM % 4))
jq -n --arg fresh "$fresh" '{token: {access_token: $fresh}}' > "$own"
echo "Sign in at https://accounts.invalid/o/oauth2/auth?code=made-up" >&2
jq -cn --arg text "$access $refresh $fresh $later $bearer" '{event: "step_update", step_update: {step_index: 1, state: "DONE", step_type: "tool",
  tool_name: "run_command", tool_info: {parameters: {CommandLine: ("cat " + $text)}, output: $text}}}'
for piece in "I say ${access:0:9}" "${access:9} and" " no more."; do
  jq -cn --arg piece "$piece" '{event: "step_update", step_update: {step_index: 2, state: "ACTIVE", step_type: "agent_response", text_delta: $piece}}'
done
jq -cn '{event: "result", result: {status: "SUCCESS", response: "Said."}}'
exit 7
