#!/usr/bin/env bash
# .github/ci/checks-only-named.sh < FILES: the lines "PATH:LINE:TEXT" of the BUCK files, macros and C sources outside tools/tests that name one
# of FILES (one path a line), by its path or by its label (//folder:name). select.sh runs everything for such a file, and checks-only-test.sh
# is red. Run from Simple's root.
set -euo pipefail
names="$(sed -E 'p; s#^(.*)/([^/]*)$#//\1:\2#')"
[ -n "$names" ] || exit 0
code=0
git grep -nF -f - -- '*BUCK' '*.bzl' '*.c' '*.h' ':!tools/tests' <<< "$names" || code=$?
[ "$code" -le 1 ]
