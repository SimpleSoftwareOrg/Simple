# .github/ci/memory.jq, for facts.sh memory: of `buck2 uquery --json` with buck.type, buck.deps and target_compatible_with of the libraries and tests, and the
# packages $packages ("simple//a: simple//b: ..."), the <test>_results to run under MemorySanitizer, one a line. Left out are the tests that reach a shared
# object, or a library that says it is not for that mode (one that links a system library): Buck2 skips only what says so itself, and stops at a target
# that one of its dependencies excludes. A line "# left out: N" ends the list.
. as $all
| def base: sub(" \\(.*"; "") | sub("\\[.*"; "");
  def not_for_msan: ."buck.type" == "shared_object" or (."buck.type" == "cxx_library" and (.target_compatible_with // [] | tojson | contains("toolchains//:msan")));
  ($packages | split(" ") | map({(.): true}) | add) as $here
| (reduce (to_entries[] | .key as $user | .value."buck.deps"[]? | base | select(in($all)) | {on: ., $user}) as $edge ({}; .[$edge.on] += [$edge.user])) as $users
| {seen: {}, next: [to_entries[] | select(.value | not_for_msan) | .key]}
| until(.next == []; .seen as $seen | (.next | unique | map(select(in($seen) | not))) as $new
    | .seen += ($new | map({(.): true}) | add // {}) | .next = [$new[] | $users[.] // empty | .[]])
| .seen as $unfit
| [$all | to_entries[] | select(.value."buck.type" == "ctest_results" and $here[.key | sub(":.*"; ":")]) | .key]
| map(select($unfit[.] | not)) as $fit
| ($fit[], "# left out: \(length - ($fit | length))")
