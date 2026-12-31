#!/usr/bin/env bash
# Tests of tools/mutate.sh with a stand-in for Buck2: a "build" gives the results that the text of the source asks for.   bash tools/tests/test_mutate.sh
set -uo pipefail
script=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/../mutate.sh
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
cd "$work" || exit 1
mkdir -p gate/tools lib/thing/src lib/thing/tests/seeds/thing_fuzz out
printf 'int one(void) {\n    return 1;\n}\nint two(void) { return 2; }\n' > lib/thing/src/thing.c
touch lib/thing/tests/seeds/thing_fuzz/{a,b}
cat > gate/tools/buck2 <<'E2'
#!/usr/bin/env bash
source=lib/thing/src/thing.c
for word in "$@"; do
  case $word in
    *_results)
      [[ $word != *more* ]] || ! grep -q broken "$source" || continue
      status=pass; if grep -q "seen by tests" "$source"; then status=fail; fi
      printf '{"name":"x","status":"pass"}\n\n{"name":"y","status":"%s"}\n{"other":1}\n' "$status" > "out/${word#*:}"
      echo "root$word out/${word#*:}" ;;
    *__bin)
      ! grep -q "no program" "$source" || continue
      printf '#!/bin/bash\necho "$*" > out/words\n%s\n' "$(grep -q "seen by fuzz" "$source" || echo 'echo Done 200000 runs')" > out/fuzz
      chmod 755 out/fuzz; echo "root$word out/fuzz" ;;
  esac
done
E2
chmod 755 gate/tools/buck2
passed=0 failed=0
is() { if [ "$2" = "$3" ]; then passed=$((passed + 1)); else echo "FAIL: $1: wanted '$3', got '$2'" >&2; failed=1; fi; }
before=$(cat lib/thing/src/thing.c)
run() { code=0; said=$(bash "$script" lib/thing/src/ "//lib/thing:thing_test //lib/thing:more_test" "$1" 2>&1) || code=$?; is "the source is as it was" "$(cat lib/thing/src/thing.c)" "$before"; }

run //lib/thing:thing_fuzz <<'LIST'
both see it@thing.c@return 1;@return 3; // seen by tests, seen by fuzz
no test@thing.c@return 1;@return 3; // seen by fuzz
no fuzz@thing.c@{\n    return 1;\n}@{ return 3; } // seen by tests
nobody@thing.c@int two(void) { return 2; }\n@
no build@thing.c@return 1;@broken, seen by fuzz
no program@thing.c@return 1;@no program, seen by tests
not there@thing.c@return 4;@return 5;
twice@thing.c@return @return -
nothing to look for@thing.c@@x
no such file@other.c@a@b
LIST
is "the answers" "$(grep -v 'No such file' <<< "$said")" "both see it | tests 2 failed | fuzz killed
no test | tests SURVIVED | fuzz killed
no fuzz | tests 2 failed | fuzz SURVIVED
nobody | tests SURVIVED | fuzz SURVIVED
no build | tests BUILD FAILED | fuzz killed
no program | tests 2 failed | fuzz BUILD FAILED
MISSING not there
MISSING twice
MISSING nothing to look for
MISSING no such file
SURVIVORS 9"
is "the exit" "$code" 1
is "the words of the fuzz run" "$(cat out/words)" "-seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 -artifact_prefix=buck-out/mutate- -seed_inputs=lib/thing/tests/seeds/thing_fuzz/a,lib/thing/tests/seeds/thing_fuzz/b"
run - <<< 'a sign & and a \ stay@thing.c@return 1;@return 1 & 3; // seen by tests \0'
is "without a fuzz" "$code $said" $'0 a sign & and a \\ stay | tests 2 failed | fuzz killed\nSURVIVORS 0'
for words in "" "lib/none/ a b" "lib/thing/src/ a"; do code=0; bash "$script" $words > /dev/null 2>&1 < /dev/null || code=$?; is "the call '$words'" "$code" 2; done
[ "$failed" = 0 ] || exit 1
echo "test_mutate: $passed passed, 0 failed"
