#!/usr/bin/env bash
# needs: //lib/fmt/landmark:landmark_real_git
set -euo pipefail

fail() {
  echo "landmark real_git: $*" >&2
  exit 1
}

helper="$1"
question="sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

check_case() {
  local mode="$1" expected="$2"
  local actual
  actual="$("$helper" "$mode" | git interpret-trailers --parse)"
  if [ "$actual" != "$expected" ]; then
    printf 'expected:\n%s\nactual:\n%s\n' "$expected" "$actual" >&2
    fail "mismatch in mode $mode"
  fi
}

check_case basic "$(printf 'Landing: 412 2/3\nLanding-change: 57.2\nLanding-question: %s' "$question")"
check_case empty "$(printf 'Landing: 412 2/3\nLanding-change: 57.2\nLanding-question: %s' "$question")"
check_case title "$(printf 'Landing: 412 2/3\nLanding-change: 57.2\nLanding-question: %s' "$question")"
check_case full "$(printf 'Signed-off-by: Alice <alice@example.invalid>\nLanding: 412 2/3\nLanding-change: 57.2\nLanding-change: 61.1\nLanding-question: %s\nLanding-takes-back: 398\nLanding-breaks: lib/fmt/alpha\nLanding-breaks: tools/beta' "$question")"
check_case offer "$(printf 'Co-Authored-By: Bob <bob@example.invalid>\nLanding: 412 2/3\nLanding-change: 57.2\nLanding-question: %s\nLanding-breaks: lib/fmt/alpha\nLanding-breaks: tools/beta' "$question")"
echo "landmark real_git: five trailer shapes matched git interpret-trailers --parse"
