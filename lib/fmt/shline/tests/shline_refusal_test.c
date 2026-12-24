#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/shline/tests/shline_dump.h"

typedef struct refusal_row {
    const char *source;
    uint32_t place;
    shline_reason reason;
} refusal_row;

static shline line;

static const refusal_row foreign_rows[] = {
    {"a $(b)", 2, SHLINE_OTHER_FORM},
    {"a \"x $(b)\"", 5, SHLINE_OTHER_FORM},
    {"a `b`", 2, SHLINE_OTHER_FORM},
    {"a \"`b`\"", 3, SHLINE_OTHER_FORM},
    {"a $((1+2))", 2, SHLINE_OTHER_FORM},
    {"a \"$[1]\"", 3, SHLINE_OTHER_FORM},
    {"((a))", 0, SHLINE_OTHER_FORM},
    {"a() { b; }", 1, SHLINE_OTHER_FORM},
    {"a ( ) { b; }", 2, SHLINE_OTHER_FORM},
    {"case a in b) c;; esac", 0, SHLINE_OTHER_FORM},
    {"while a; do b; done", 0, SHLINE_OTHER_FORM},
    {"until a; do b; done", 0, SHLINE_OTHER_FORM},
    {"select x in a; do b; done", 0, SHLINE_OTHER_FORM},
    {"function a { b; }", 0, SHLINE_OTHER_FORM},
    {"coproc a", 0, SHLINE_OTHER_FORM},
    {"time a", 0, SHLINE_OTHER_FORM},
    {"[[ a ]]", 0, SHLINE_OTHER_FORM},
    {"{ a; }", 0, SHLINE_OTHER_FORM},
    {"if a; then b; elif c; then d; fi", 14, SHLINE_OTHER_FORM},
    {"a &", 2, SHLINE_OTHER_FORM},
    {"a & b", 2, SHLINE_OTHER_FORM},
    {"a &> b", 2, SHLINE_OTHER_FORM},
    {"a |& b", 2, SHLINE_OTHER_FORM},
    {"! ! a", 2, SHLINE_OTHER_FORM},
    {"!", 0, SHLINE_OTHER_FORM},
    {"! &", 2, SHLINE_OTHER_FORM},
    {"!(a)", 0, SHLINE_OTHER_FORM},
    {"a=(b c)", 2, SHLINE_OTHER_FORM},
    {"a[1]=b", 0, SHLINE_OTHER_FORM},
    {"a+=b", 0, SHLINE_OTHER_FORM},
    {"a ${b:-c}", 2, SHLINE_OTHER_FORM},
    {"a ${#b}", 2, SHLINE_OTHER_FORM},
    {"a ${}", 2, SHLINE_OTHER_FORM},
    {"a \"${b%c}\"", 3, SHLINE_OTHER_FORM},
    {"a $1", 2, SHLINE_OTHER_FORM},
    {"a $@", 2, SHLINE_OTHER_FORM},
    {"a $$", 2, SHLINE_OTHER_FORM},
    {"a $_", 2, SHLINE_OTHER_FORM},
    {"a ${_}", 2, SHLINE_OTHER_FORM},
    {"a $'b'", 2, SHLINE_OTHER_FORM},
    {"a $\"b\"", 2, SHLINE_OTHER_FORM},
    {"a b$", 3, SHLINE_OTHER_FORM},
    {"a ~", 2, SHLINE_OTHER_FORM},
    {"a ~/b", 2, SHLINE_OTHER_FORM},
    {"X=~/b", 2, SHLINE_OTHER_FORM},
    {"X=a:~", 4, SHLINE_OTHER_FORM},
    {"a {~,b}", 3, SHLINE_OTHER_FORM},
    {"a {b,~}", 5, SHLINE_OTHER_FORM},
    {"a {,b}~", 6, SHLINE_OTHER_FORM},
    {"a {1..3}", 2, SHLINE_OTHER_FORM},
    {"a x{},b}", 3, SHLINE_OTHER_FORM},
    {"a x{b},c}", 3, SHLINE_OTHER_FORM},
    {"a {b},c}", 2, SHLINE_OTHER_FORM},
    {"a x{},y,z}", 3, SHLINE_OTHER_FORM},
    {"a x{b}{c},d}", 3, SHLINE_OTHER_FORM},
    {"a {{,}},b}", 2, SHLINE_OTHER_FORM},
    {"a --b=c:{},d:{}}", 8, SHLINE_OTHER_FORM},
    {"a x{}}},b}", 3, SHLINE_OTHER_FORM},
    {"a x{}..{1,2}}", 3, SHLINE_OTHER_FORM},
    {"a {},{},b}", 5, SHLINE_OTHER_FORM},
    {"a $X{b,c}", 4, SHLINE_OTHER_FORM},
    {"a {$X,b}", 5, SHLINE_OTHER_FORM},
    {"a {b,$X}", 7, SHLINE_OTHER_FORM},
    {"a [$X]", 2, SHLINE_OTHER_FORM},
    {"a [$X", 2, SHLINE_OTHER_FORM},
    {"a [\"b\"]", 2, SHLINE_OTHER_FORM},
    {"a [b/c]", 2, SHLINE_OTHER_FORM},
    {"a [[:alpha:]]", 2, SHLINE_OTHER_FORM},
    {"a {[bc],d}", 3, SHLINE_OTHER_FORM},
    {"a {[,b}", 3, SHLINE_OTHER_FORM},
    {"a [{b,c}]", 2, SHLINE_OTHER_FORM},
    {"a <(b)", 2, SHLINE_OTHER_FORM},
    {"a > >(b)", 4, SHLINE_OTHER_FORM},
    {"for x in <(a); do b; done", 9, SHLINE_OTHER_FORM},
    {"a >| b", 2, SHLINE_OTHER_FORM},
    {"a <> b", 2, SHLINE_OTHER_FORM},
    {"a <<< b", 2, SHLINE_OTHER_FORM},
    {"a <&2", 2, SHLINE_OTHER_FORM},
    {"a >& b", 2, SHLINE_OTHER_FORM},
    {"a >&3", 2, SHLINE_OTHER_FORM},
    {"a 3> b", 2, SHLINE_OTHER_FORM},
    {"a 12> b", 2, SHLINE_OTHER_FORM},
    {"a 0< b", 2, SHLINE_OTHER_FORM},
    {"a {b}> c", 2, SHLINE_OTHER_FORM},
    {"a > *", 4, SHLINE_OTHER_FORM},
    {"a > b?", 5, SHLINE_OTHER_FORM},
    {"a > {b,c}", 4, SHLINE_OTHER_FORM},
    {"a > [bc]", 4, SHLINE_OTHER_FORM},
    {"a <<-E\nE", 2, SHLINE_OTHER_FORM},
    {"a <<E\nb", 2, SHLINE_OTHER_FORM},
    {"a <<E", 2, SHLINE_OTHER_FORM},
    {"(a <<E\nb", 3, SHLINE_OTHER_FORM},
    {"a <<E$X\nE", 4, SHLINE_OTHER_FORM},
    {"a <<'E\nF'", 4, SHLINE_OTHER_FORM},
    {"a <<E\n$(b)\nE", 6, SHLINE_OTHER_FORM},
    {"a <<E\n${b\nE", 6, SHLINE_OTHER_FORM},
    {"a <<E\n`b\nE", 6, SHLINE_OTHER_FORM},
    {"for x; do a; done", 5, SHLINE_OTHER_FORM},
    {"for x do a; done", 6, SHLINE_OTHER_FORM},
    {"for x in a; { b; }", 12, SHLINE_OTHER_FORM},
    {"for ((;;)); do a; done", 4, SHLINE_OTHER_FORM},
    {"for 1x in a; do b; done", 4, SHLINE_OTHER_FORM},
    {"for \"x\" in a; do b; done", 4, SHLINE_OTHER_FORM},
    {"a b\\", 3, SHLINE_OTHER_FORM},
    {"a @(b)", 3, SHLINE_OTHER_FORM},
};

static const refusal_row broken_rows[] = {
    {"a \"b", 2, SHLINE_QUOTE_OPEN},
    {"a 'b", 2, SHLINE_QUOTE_OPEN},
    {"a \"b $X", 2, SHLINE_QUOTE_OPEN},
    {"a ${b", 2, SHLINE_NAME_OPEN},
    {"a ;; b", 2, SHLINE_OUT_OF_PLACE},
    {"; a", 0, SHLINE_COMMAND_MISSING},
    {"a; ; b", 3, SHLINE_OUT_OF_PLACE},
    {"& a", 0, SHLINE_COMMAND_MISSING},
    {"| a", 0, SHLINE_COMMAND_MISSING},
    {"a | | b", 4, SHLINE_COMMAND_MISSING},
    {"a && && b", 5, SHLINE_COMMAND_MISSING},
    {"a &&", 4, SHLINE_COMMAND_MISSING},
    {"a ||", 4, SHLINE_COMMAND_MISSING},
    {"a |", 3, SHLINE_COMMAND_MISSING},
    {"a && ; b", 5, SHLINE_COMMAND_MISSING},
    {"! | a", 2, SHLINE_COMMAND_MISSING},
    {"a | ! b", 4, SHLINE_OUT_OF_PLACE},
    {"a >", 3, SHLINE_WORD_MISSING},
    {"a > ; b", 4, SHLINE_WORD_MISSING},
    {"a > # b", 4, SHLINE_WORD_MISSING},
    {"a <<", 4, SHLINE_WORD_MISSING},
    {"a >&", 4, SHLINE_WORD_MISSING},
    {"a > 2>b", 4, SHLINE_WORD_MISSING},
    {"(a", 0, SHLINE_END_MISSING},
    {"(a &&", 5, SHLINE_COMMAND_MISSING},
    {"()", 1, SHLINE_COMMAND_MISSING},
    {"a )", 2, SHLINE_OUT_OF_PLACE},
    {"(a) b", 4, SHLINE_OUT_OF_PLACE},
    {"(a) (b)", 4, SHLINE_OUT_OF_PLACE},
    {"(a; then", 4, SHLINE_OUT_OF_PLACE},
    {"a b (c)", 4, SHLINE_OUT_OF_PLACE},
    {"a > b (c)", 6, SHLINE_OUT_OF_PLACE},
    {"a (b)", 2, SHLINE_OUT_OF_PLACE},
    {"then a", 0, SHLINE_OUT_OF_PLACE},
    {"}", 0, SHLINE_OUT_OF_PLACE},
    {"in a", 0, SHLINE_OUT_OF_PLACE},
    {"esac", 0, SHLINE_OUT_OF_PLACE},
    {"]] a", 0, SHLINE_OUT_OF_PLACE},
    {"done", 0, SHLINE_OUT_OF_PLACE},
    {"if a; then b", 0, SHLINE_END_MISSING},
    {"if a; then b; else c", 0, SHLINE_END_MISSING},
    {"if a; b; fi", 9, SHLINE_OUT_OF_PLACE},
    {"if a; then fi", 11, SHLINE_COMMAND_MISSING},
    {"if a; then b; else fi", 19, SHLINE_COMMAND_MISSING},
    {"if ; then a; fi", 3, SHLINE_COMMAND_MISSING},
    {"if a then b; fi", 13, SHLINE_OUT_OF_PLACE},
    {"if a; then b; else c; else d; fi", 22, SHLINE_OUT_OF_PLACE},
    {"if a; then b; done", 14, SHLINE_OUT_OF_PLACE},
    {"if a && then b; fi", 8, SHLINE_COMMAND_MISSING},
    {"if (a) > b then c; fi", 11, SHLINE_OUT_OF_PLACE},
    {"for x in a; do b", 0, SHLINE_END_MISSING},
    {"for x in a; do done", 15, SHLINE_COMMAND_MISSING},
    {"for x in a; b; done", 12, SHLINE_OUT_OF_PLACE},
    {"for x in a", 10, SHLINE_END_MISSING},
    {"for x in a & do b; done", 11, SHLINE_OUT_OF_PLACE},
    {"for x in a > b; do c; done", 11, SHLINE_OUT_OF_PLACE},
    {"for x a; do b; done", 6, SHLINE_OUT_OF_PLACE},
    {"for ; do a; done", 4, SHLINE_OUT_OF_PLACE},
    {"for", 3, SHLINE_END_MISSING},
    {"for x in a;; do b; done", 11, SHLINE_OUT_OF_PLACE},
    {"for x in a; do b; fi", 18, SHLINE_OUT_OF_PLACE},
    {"do a", 0, SHLINE_OUT_OF_PLACE},
};

static shline_answer reads(const char *source, size_t len) {
    memset(&line, 0x5A, sizeof line);
    return shline_read(&line, (core_str_t){source, len});
}

static void expect_refused(ctest_t *test, const refusal_row *row, shline_answer answer) {
    CHECK_EQ_STR(test, reads(row->source, strlen(row->source)) == answer ? row->source : "another answer", row->source);
    CHECK_EQ_U64(test, line.answer, answer);
    CHECK_EQ_U64(test, line.place, row->place);
    CHECK_EQ_U64(test, line.reason, row->reason);
}

static void t_another_form_is_not_ours(ctest_t *test) {
    for (size_t row = 0; row < sizeof foreign_rows / sizeof foreign_rows[0]; row++) {
        expect_refused(test, &foreign_rows[row], SHLINE_NOT_OURS);
    }
}

static void t_a_line_we_do_not_know_is_never_half_read(ctest_t *test) {
    for (size_t row = 0; row < sizeof foreign_rows / sizeof foreign_rows[0]; row++) {
        CHECK_EQ_U64(test, reads(foreign_rows[row].source, strlen(foreign_rows[row].source)), SHLINE_NOT_OURS);
        CHECK(test, shline_dump_empty(&line));
    }
    CHECK_EQ_U64(test, reads("a; b", 4), SHLINE_READ);
    CHECK(test, !shline_dump_empty(&line));
}

static void t_a_broken_line_has_a_place_and_a_reason(ctest_t *test) {
    for (size_t row = 0; row < sizeof broken_rows / sizeof broken_rows[0]; row++) {
        expect_refused(test, &broken_rows[row], SHLINE_BROKEN);
        CHECK(test, shline_dump_empty(&line));
    }
}

static void t_a_line_cut_at_any_byte_is_whole_or_empty(ctest_t *test) {
    static const char source[] = "for x in a{b,\"c\"}*; do if ! (d | e 2>&1); then X=$? f <<E; fi; done > g\nh ${x}\nE\n";
    for (size_t len = 0; len < sizeof source; len++) {
        bool read = reads(source, len) == SHLINE_READ;
        CHECK(test, read ? shline_dump_whole(&line) : shline_dump_empty(&line));
    }
    CHECK_EQ_U64(test, reads(source, sizeof source - 1u), SHLINE_READ);
}

static bool has_pattern(void) {
    bool found = false;
    for (uint16_t node = 0; node < line.count; node++) {
        found = found || (line.nodes[node].kind >= SHLINE_STAR && line.nodes[node].kind <= SHLINE_CHOICE);
    }
    return found;
}

static void t_quoted_text_is_never_a_file_pattern(ctest_t *test) {
    static const char *const open[] = {"a *", "a ?", "a [bc]", "a {b,c}", "for x in *; do a; done"};
    static const char *const quoted[] = {"a '*'",   "a \"*\"",   "a \\*",       "a '?'",       "a \"?\"",     "a \\?",
                                         "a '[bc]'", "a \"[bc]\"", "a \\[bc]",     "a '{b,c}'",   "a \"{b,c}\"", "a \\{b,c}",
                                         "a {b\\,c}", "a {b','c}", "a {b\",\"c}", "a <<E\n*{b,c}\nE", "X=*?[bc]{b,c}", "for x in '*'; do a; done"};
    for (size_t row = 0; row < sizeof open / sizeof open[0]; row++) {
        CHECK_EQ_U64(test, reads(open[row], strlen(open[row])), SHLINE_READ);
        CHECK(test, has_pattern());
    }
    for (size_t row = 0; row < sizeof quoted / sizeof quoted[0]; row++) {
        CHECK_EQ_U64(test, reads(quoted[row], strlen(quoted[row])), SHLINE_READ);
        CHECK(test, !has_pattern());
    }
}

CTEST_SUITE("shline_refusal", {"another_form_is_not_ours", t_another_form_is_not_ours},
            {"a_line_we_do_not_know_is_never_half_read", t_a_line_we_do_not_know_is_never_half_read},
            {"a_broken_line_has_a_place_and_a_reason", t_a_broken_line_has_a_place_and_a_reason},
            {"a_line_cut_at_any_byte_is_whole_or_empty", t_a_line_cut_at_any_byte_is_whole_or_empty},
            {"quoted_text_is_never_a_file_pattern", t_quoted_text_is_never_a_file_pattern})
