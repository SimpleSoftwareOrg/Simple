#!/usr/bin/env bash
# .github/ci/checks-only-away.sh: takes the files of checks-only.txt and the two tables of measured seconds out of the checkout of a test or fuzz
# leg, before it builds. A test may open any file of the checkout, also one that no target declares; what is not there cannot change its
# result, so select.sh may leave the legs out when only such a file changed. Run from Simple's root on a runner that is thrown away.
set -euo pipefail
mapfile -t listed < <(sed -E '/^(#|$)/d; s/^/:(glob)/' .github/ci/checks-only.txt)
[ "${#listed[@]}" -gt 0 ] || { echo "checks-only-away: checks-only.txt names no file" >&2; exit 1; }
mapfile -d '' -t files < <(git ls-files -z -- "${listed[@]}" .github/ci/fuzz-seconds.tsv .github/ci/timings.tsv)
[ "${#files[@]}" -gt 0 ] || { echo "checks-only-away: git knows none of the files" >&2; exit 1; }
rm -- "${files[@]}"
echo "checks-only-away: ${#files[@]} files that no leg reads are gone"
