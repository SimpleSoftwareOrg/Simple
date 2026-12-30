#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/gitrun/tests/gitrun_kit.h"
#include "tools/landaudit/tests/landaudit_kit.h"

enum { SHORT_MS = 300 };

static const char NOT_BEFORE[] = "from commit is not an ancestor of branch";
static const char NOT_COMPARED[] = "cannot compare the from commit with the branch";
static gitrun_kit kit;
static gitrun handle;
static landaudit_git audit;
static landaudit_state state;

static const char *refused_because(const char *script) {
    if (!gitrun_kit_setup(&kit, &handle, SHORT_MS, GITRUN_ID_BYTES + 1u) || !gitrun_kit_script(&kit, script)) return "no kit";
    if (!landaudit_git_open(&audit, kit.program, kit.home)) return "not open";
    audit.handle.setup.time_ms = SHORT_MS;
    landaudit_reset(&state);
    if (landaudit_git_load(&audit, &state, core_str_from_cstr("latest"), core_str_from_cstr(kit.first.hex))) return "loaded";
    return audit.why;
}

static void t_a_commit_that_is_no_ancestor_is_said_so(ctest_t *test) {
    const char *why = refused_because("case \"$*\" in *show-ref*) printf '%040d\\n' 7;; *) exit 1;; esac");
    CHECK_EQ_MEM(test, why, strlen(why), NOT_BEFORE, sizeof NOT_BEFORE - 1u);
}

static void t_a_git_that_fails_or_hangs_is_not_called_no_ancestor(ctest_t *test) {
    const char *why = refused_because("case \"$*\" in *show-ref*) printf '%040d\\n' 7;; *) exit 128;; esac");
    CHECK_EQ_MEM(test, why, strlen(why), NOT_COMPARED, sizeof NOT_COMPARED - 1u);
    why = refused_because("case \"$*\" in *show-ref*) printf '%040d\\n' 7;; *) sleep 300;; esac");
    CHECK_EQ_MEM(test, why, strlen(why), NOT_COMPARED, sizeof NOT_COMPARED - 1u);
}

static bool drop_with_script(const char *script) {
    if (!gitrun_kit_setup(&kit, &handle, SHORT_MS, GITRUN_ID_BYTES + 1u) || !gitrun_kit_script(&kit, script)) return false;
    if (!landaudit_git_open(&audit, kit.program, kit.home)) return false;
    audit.handle.setup.time_ms = SHORT_MS;
    landaudit_reset(&state);
    state.record_count = 1u;
    memcpy(state.records[0].commit, kit.first.hex, GITRUN_ID_BYTES + 1u);
    return landaudit_git_drop_contained(&audit, &state, core_str_from_cstr(kit.second.hex));
}

static void t_drop_contained_refuses_git_errors_and_signals(ctest_t *test) {
    CHECK(test, !drop_with_script("exit 128"));
    CHECK(test, !drop_with_script("kill -9 $$"));
    CHECK(test, !drop_with_script("echo 'error' >&2; exit 1"));
    CHECK(test, drop_with_script("prev=''; last=''; for a; do prev=$last; last=$a; done; echo \"fatal: Not a valid commit name $prev\" >&2; exit 128"));
    CHECK_EQ_I64(test, state.record_count, 1);
    CHECK(test, !state.records[0].contained);
}

CTEST_SUITE("landaudit_git", {"a_commit_that_is_no_ancestor_is_said_so", t_a_commit_that_is_no_ancestor_is_said_so},
            {"a_git_that_fails_or_hangs_is_not_called_no_ancestor", t_a_git_that_fails_or_hangs_is_not_called_no_ancestor},
            {"drop_contained_refuses_git_errors_and_signals", t_drop_contained_refuses_git_errors_and_signals})
