#!/usr/bin/env bash
set -euo pipefail
[ "$1" = -p ] && [[ "$2" == *"/work/brief/brief.md"* ]] || exit 90
[ "${*:3}" = "--verbose --output-format stream-json --permission-mode dontAsk --model claude-test --settings /etc/factory/claude.json" ] || exit 91
[ -z "${OPENCODE_API_KEY:-}" ] && [ -r /etc/factory/claude.json ] || exit 92
[ "$CLAUDE_CODE_OAUTH_TOKEN" = "$(cat /run/factory/claude-token)" ] || exit 93
[ "$NODE_EXTRA_CA_CERTS" = /run/factory/out/ca.crt ] && (: < /dev/tcp/127.0.0.1/443) || exit 89
[ "$TMPDIR" = /run/factory/tmp ] && [ "$CLAUDE_CONFIG_DIR" = "$HOME/.claude" ] && [ "$PWD" = /work/repo ] || exit 94
if tr '\0' ' ' < "/proc/$$/cmdline" | grep -q sk-ant; then exit 95; fi
token="$CLAUDE_CODE_OAUTH_TOKEN"
later=sk-ant-oat01-renewed_in_the_run-0123456789
echo "made-up trouble with $token and $later" >&2
if [ "${STUB_ENDS:-}" = login ]; then
  jq -cn '{type: "assistant", error: "authentication_failed", message: {content: [{type: "text", text: "Not logged in"}]}}'
  jq -cn '{type: "result", subtype: "success", is_error: true, result: "Not logged in"}'
  exit 1
fi
jq -cn '{type: "system", subtype: "init", tools: ["Bash"]}'
jq -cn --arg text "$token" '{type: "assistant", message: {content: [{type: "tool_use", name: "Bash", input: {command: ("echo " + $text)}}]}}'
jq -cn --arg text "$token $later" '{type: "user", message: {content: [{type: "tool_result", is_error: true, content: $text}]}}'
jq -cn '{type: "rate_limit_event", rate_limit_info: {status: "allowed", unifiedWindows: {seven_day: {utilization: 0.29}}}}'
jq -cn '{type: "assistant", message: {content: [{type: "thinking", thinking: "hm"}, {type: "text", text: "Said \"error\":\"authentication_failed\"."}]}}'
jq -cn '{type: "result", subtype: "success", is_error: false, result: "Said.", num_turns: 2,
  usage: {input_tokens: 2, cache_creation_input_tokens: 30, cache_read_input_tokens: 400, output_tokens: 7}}'
exit "${STUB_ENDS:-7}"
