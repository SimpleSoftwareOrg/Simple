#!/usr/bin/env bash
set -euo pipefail
[ "$1" = -p ] && [[ "$2" == *"/work/brief/brief.md"* ]] || exit 90
[ "${*:3}" = "--output-format stream-json --no-server --dangerously-skip-permissions --settings /etc/factory/agy.json --model gemini-test" ] || exit 91
[ "$AGY_CLI_FORCE_FILE_TOKEN_STORAGE" = 1 ] && [ -r /etc/factory/agy.json ] && [ -z "${OPENCODE_API_KEY:-}" ] || exit 92
[ "$TMPDIR" = /cache/tmp ] && [ -d /work/repo/.git/factory ] && [ "$PWD" = /work/repo ] || exit 93
own="$HOME/.gemini/antigravity-cli/antigravity-oauth-token-unified"
[ "$(stat -c '%a %a' "$own" | cut -d' ' -f1)" = 600 ] && [ "$(stat -c %a "$HOME/.gemini")" = 700 ] || exit 94
[ "$(stat -f -c %T "$own")" = tmpfs ] && [ "$(df --output=target "$own" | tail -n 1)" = /tmp ] || exit 95
if echo planted 2> /dev/null > /run/factory/agy-login/planted; then exit 96; fi
access="$(jq -r .token.access_token "$own")"
refresh="$(jq -r .token.refresh_token "$own")"
fresh="ya29.renewed-in-the-copy-only"
later="1//0renewed-in-the-copy-only-too"
jq --arg fresh "$fresh" '.token.access_token = $fresh' "$own" > "$own.new"
mv "$own.new" "$own"
echo "Sign in at https://accounts.invalid/o/oauth2/auth?code=made-up" >&2
jq -cn --arg text "$access $refresh $fresh $later" '{event: "step_update", step_update: {step_index: 1, state: "DONE", step_type: "tool",
  tool_name: "run_command", tool_info: {parameters: {CommandLine: ("cat " + $text)}, output: $text}}}'
jq -cn '{event: "result", result: {status: "SUCCESS", response: "Said."}}'
exit 7
