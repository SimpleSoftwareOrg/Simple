#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/command/kind/tests/kind_kit.h"

static char longest[COMMAND_TEXT_BYTES + 1];

static const char *const private_commands[] = {
    "make marker --marker=marker -m marker 'marker'",
    "/marker/make; cd /marker; ~/marker/bin/ninja",
    "MARKER=marker A=/a/marker B=\"marker marker\" make",
    "seen[${x}]=/a/marker seen[\"/a/marker x\"]=/a/marker make; seen[/a/marker x]; seen['/marker",
    "${x}=/a/marker make",
    "exec {marker}>/a/marker {marker[1]}</a/marker; make",
    "env A-B=/a/marker \"C=/a/marker\" make",
    "echo \"marker; marker\" 'a; marker' $'marker\\'; marker' `marker`",
    "cat <<END\nmarker; marker $(marker)\nEND\nmake",
    "cat <<END\nmarker 'marker",
    "git -C /marker -c marker=marker log marker",
    "git --marker marker log",
    "gh pr create --title marker --body \"$(cat <<'END'\nmarker (it's marker)\nmarker \"$(marker)\"\nEND\n)\"",
    "docker --context marker run marker marker",
    "timeout --marker marker make",
    "watch 'cat /a/marker'; watch 'cat</a/marker'; watch 'A=/a/marker'",
    "bash -c 'make marker; ninja \"a; marker\"' marker",
    "bash -c \"x \\\"$(echo \"a; marker\")\\\"\"",
    "bash -c 'bash -c \"marker; marker\"'",
    "bash -s marker; bash --marker marker; bash -co marker 'cat /a/marker'",
    "python3 -c 'marker' marker; python3 -m marker; node --marker marker",
    "for marker in marker marker; do make; done",
    "case marker in marker|marker) make;; esac",
    "[[ marker == marker && marker =~ (marker|marker) ]] && make",
    "[[ a &&\nmarker ]]; list=(marker 'marker)' marker)",
    "make > marker 2> marker < marker <<< marker",
    "make # marker; marker",
    "eval marker; source marker; export marker; command -v marker",
    "A=${B:-marker; marker}; echo $((marker + (marker)))",
    "ssh host marker; ssh host 'marker; marker'",
    "echo \"marker; marker",
    "make; 'marker; marker",
    "lane.sh --marker=marker marker=marker make marker",
};

static void t_marker_words_appear_in_no_kind(ctest_t *test) {
    size_t index;
    for (index = 0; index < sizeof private_commands / sizeof private_commands[0]; index++) {
        const char *kind = kind_of(private_commands[index]);
        CHECK(test, kind[0] != '\0' && strstr(kind, "marker") == NULL && strstr(kind, "MARKER") == NULL);
        if (strstr(kind, "marker") != NULL) CHECK_EQ_STR(test, kind, private_commands[index]);
    }
}

static void t_the_longest_text_gets_its_kind(ctest_t *test) {
    memset(longest, ' ', sizeof longest);
    memcpy(longest + COMMAND_TEXT_BYTES - 9, "git build", 9);
    CHECK_EQ_STR(test, kind_of_bytes(longest, COMMAND_TEXT_BYTES), "git build");
    CHECK_EQ_STR(test, kind_of_bytes(longest, COMMAND_TEXT_BYTES + 1), "?");
}

static void t_the_longest_text_of_a_shell_fits(ctest_t *test) {
    memset(longest, ' ', sizeof longest);
    memcpy(longest, "sh -c '", 7);
    memcpy(longest + COMMAND_TEXT_BYTES - 5, "make'", 5);
    CHECK_EQ_STR(test, kind_of_bytes(longest, COMMAND_TEXT_BYTES), "make");
}

static void t_a_text_nested_too_deeply_is_unknown(ctest_t *test) {
    size_t index;
    for (index = 0; index < COMMAND_DEPTH; index++) memcpy(longest + 2 * index, "$(", 2);
    memcpy(longest + 2 * (COMMAND_DEPTH - 1), "make", 4);
    CHECK_EQ_STR(test, kind_of_bytes(longest, 2 * (COMMAND_DEPTH - 1) + 4), "make");
    for (index = 0; index < COMMAND_DEPTH; index++) memcpy(longest + 2 * index, "$(", 2);
    memcpy(longest + 2 * COMMAND_DEPTH, "make", 4);
    CHECK_EQ_STR(test, kind_of_bytes(longest, 2 * COMMAND_DEPTH + 4), "?");
}

static void t_too_many_here_documents_are_unknown(ctest_t *test) {
    CHECK_EQ_STR(test, kind_of("make <<A <<A <<A <<A <<A <<A <<A <<A\nA\nA\nA\nA\nA\nA\nA\nA\nninja"), "make+ninja");
    CHECK_EQ_STR(test, kind_of("make <<A <<A <<A <<A <<A <<A <<A <<A <<A\nA\nninja"), "?");
}

static bool accepts(const core_str_t *names, size_t count, size_t capacity) {
    static command_scan scan;
    const command_words pass = {names, count};
    char text[COMMAND_KIND_BYTES + 1];
    core_buf_t kind;
    return core_buf_init(&kind, text, capacity) && command_kind(&scan, &pass, core_str_from_cstr("make"), &kind);
}

static void t_names_to_pass_over_have_limits(ctest_t *test) {
    core_str_t names[COMMAND_PASS_WORDS + 1];
    size_t index;
    for (index = 0; index <= COMMAND_PASS_WORDS; index++) names[index] = core_str_from_cstr("lane");
    CHECK(test, accepts(names, COMMAND_PASS_WORDS, COMMAND_KIND_BYTES + 1));
    CHECK(test, !accepts(names, COMMAND_PASS_WORDS + 1, COMMAND_KIND_BYTES + 1));
    names[1] = core_str_from_cstr("a/b");
    CHECK(test, !accepts(names, 2, COMMAND_KIND_BYTES + 1));
    CHECK(test, accepts(names, 1, 5) && !accepts(names, 1, 4));
}

static void t_the_longest_kind_fits(ctest_t *test) {
    static const char expected[] = "sleep:git abcdefghijklmnopqrstuvwx+docker abcdefghijklmnopqrstuvwx";
    CHECK_EQ_STR(test, kind_of("while :; do git abcdefghijklmnopqrstuvwx; docker abcdefghijklmnopqrstuvwx; sleep 1; done"), expected);
}

CTEST_SUITE("command_private", {"marker_words_appear_in_no_kind", t_marker_words_appear_in_no_kind},
            {"the_longest_text_gets_its_kind", t_the_longest_text_gets_its_kind},
            {"the_longest_text_of_a_shell_fits", t_the_longest_text_of_a_shell_fits},
            {"a_text_nested_too_deeply_is_unknown", t_a_text_nested_too_deeply_is_unknown},
            {"too_many_here_documents_are_unknown", t_too_many_here_documents_are_unknown},
            {"names_to_pass_over_have_limits", t_names_to_pass_over_have_limits},
            {"the_longest_kind_fits", t_the_longest_kind_fits})
