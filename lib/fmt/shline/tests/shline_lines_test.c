#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/shline/tests/shline_dump.h"

enum { TABLE_BYTES = 1024 };

typedef struct table_row {
    const char *source;
    const char *steps;
} table_row;

static shline line;
static char steps[TABLE_BYTES];

static void expect_rows(ctest_t *test, const table_row *rows, size_t count) {
    for (size_t row = 0; row < count; row++) {
        core_buf_t into;
        memset(&line, 0x5A, sizeof line);
        CHECK_EQ_U64(test, shline_read(&line, core_str_from_cstr(rows[row].source)), SHLINE_READ);
        CHECK(test, shline_dump_whole(&line));
        CHECK(test, core_buf_init(&into, steps, sizeof steps));
        shline_dump(&into, &line);
        CHECK_EQ_STR(test, core_buf_cstr(&into), rows[row].steps);
    }
}

static const table_row words_rows[] = {
    {"", "()"},
    {"# only a remark", "()"},
    {"a b  c\td", "(pipe(run('a' 'b' 'c' 'd')))"},
    {"'a b' \"c d\" e\\ f", "(pipe(run('a b' 'c d' 'e f')))"},
    {"a'b'\"c\"\\d", "(pipe(run('abcd')))"},
    {"a '' \"\"", "(pipe(run('a' '' '')))"},
    {"\"a\\\"b\\\\c\\d\\$e\"", "(pipe(run('a\"b\\c\\d$e')))"},
    {"a\\\nb \"c\\\nd\" 'e\\\nf'", "(pipe(run('ab' 'cd' 'e\\\nf')))"},
    {"'say \"hi\"' \"it's\"", "(pipe(run('say \"hi\"' 'it's')))"},
    {"a#b # c", "(pipe(run('a#b')))"},
    {"a=b --c=d {} x{y}z {a,b", "(pipe(run(a='b' '--c=d' '{}' 'x{y}z' '{a,b')))"},
    {"[ -f a ]", "(pipe(run('[' '-f' 'a' ']')))"},
    {"[] [!] a[ ", "(pipe(run('[]' '[!]' 'a[')))"},
    {"\"$\" \"a$b\" \"$'x'\"", "(pipe(run('$' 'a'\"$b '$'x'')))"},
    {"time1 iff \"if\" \\if", "(pipe(run('time1' 'iff' 'if' 'if')))"},
    {"a if then fi do done", "(pipe(run('a' 'if' 'then' 'fi' 'do' 'done')))"},
    {"HEAD~1 a~", "(pipe(run('HEAD~1' 'a~')))"},
};

static const table_row joins_rows[] = {
    {"a; b", "(pipe(run('a')) pipe(run('b')))"},
    {"a;", "(pipe(run('a')))"},
    {"a\nb\n\nc", "(pipe(run('a')) pipe(run('b')) pipe(run('c')))"},
    {"a && b || c; d", "(pipe(run('a')) and pipe(run('b')) or pipe(run('c')) pipe(run('d')))"},
    {"a &&\n# why\n\nb", "(pipe(run('a')) and pipe(run('b')))"},
    {"a | b | c", "(pipe(run('a') run('b') run('c')))"},
    {"a |\nb", "(pipe(run('a') run('b')))"},
    {"a || b | c && d", "(pipe(run('a')) or pipe(run('b') run('c')) and pipe(run('d')))"},
    {"! a", "(not pipe(run('a')))"},
    {"! a | b && ! c", "(not pipe(run('a') run('b')) and not pipe(run('c')))"},
    {"a !", "(pipe(run('a' '!')))"},
    {"a &\\\n& b", "(pipe(run('a')) and pipe(run('b')))"},
};

static const table_row redirects_rows[] = {
    {"a > b", "(pipe(run('a' 1>'b')))"},
    {"a >b >>c <d", "(pipe(run('a' 1>'b' 1>>'c' 0<'d')))"},
    {">b", "(pipe(run(1>'b')))"},
    {"> b a c", "(pipe(run(1>'b' 'a' 'c')))"},
    {"a 2>&1", "(pipe(run('a' 2>&1)))"},
    {"a 2>/dev/null", "(pipe(run('a' 2>'/dev/null')))"},
    {"a >b 2>&1 | c", "(pipe(run('a' 1>'b' 2>&1) run('c')))"},
    {"a 1>b 2>>c >&2", "(pipe(run('a' 1>'b' 2>>'c' 1>&2)))"},
    {"a2>b 2 >c", "(pipe(run('a2' 1>'b' '2' 1>'c')))"},
    {"a >&1>b", "(pipe(run('a' 1>&1 1>'b')))"},
    {"a > \"b c\"$X", "(pipe(run('a' 1>'b c'$X)))"},
};

static const table_row here_rows[] = {
    {"a <<E\nb\\\\\nE", "(pipe(run('a' 0<<@6))) body('b\\\n')"},
    {"a <<'E'\n\\\nE", "(pipe(run('a' 0<<@6))) body('\\\n')"},
    {"a <<\"E\"\nb\\\nE", "(pipe(run('a' 0<<@6))) body('b\\\n')"},
    {"a <<E\nb $X ${Y} $? \\$Z \\a \"c\" 'd'\nE", "(pipe(run('a' 0<<@6))) body('b '\"$X' '\"$Y' '\"$?' $Z \\a \"c\" 'd'\n')"},
    {"a <<'E'\nb $X `c` \\$Z\nE", "(pipe(run('a' 0<<@6))) body('b $X `c` \\$Z\n')"},
    {"a <<\"E\" | b\nc\nE\nd", "(pipe(run('a' 0<<@13) run('b')) pipe(run('d'))) body('c\n')"},
    {"a <<E && b <<\\F\n$X\nE\n$X\nF", "(pipe(run('a' 0<<@11)) and pipe(run('b' 0<<@14))) body(\"$X'\n') body('$X\n')"},
    {"a <<E\nE", "(pipe(run('a' 0<<@6))) body()"},
    {"a <<E\nb\\\nE\nE\\\n\nc", "(pipe(run('a' 0<<@10)) pipe(run('c'))) body('bE\n')"},
    {"(a <<E\n E\nE\n)", "(pipe(group((pipe(run('a' 0<<@9)))))) body(' E\n')"},
    {"a <<E\nb\nE", "(pipe(run('a' 0<<@6))) body('b\n')"},
};

static const table_row names_rows[] = {
    {"X=a", "(pipe(run(X='a')))"},
    {"X=a Y='b c' d Z=e", "(pipe(run(X='a' Y='b c' 'd' 'Z=e')))"},
    {"X= a", "(pipe(run(X= 'a')))"},
    {"X=*.c{a,b}", "(pipe(run(X='*.c{a,b}')))"},
    {"X=$Y$? \"$X\" ${X}y \"${X}y\" $X.c", "(pipe(run(X=$Y$? \"$X $X'y' \"$X'y' $X'.c')))"},
    {"a $? \"$?\"", "(pipe(run('a' $? \"$?)))"},
    {"_X1=a a$X\"b\"", "(pipe(run(_X1='a' 'a'$X'b')))"},
    {"+X=b", "(pipe(run('+X=b')))"},
};

static const table_row patterns_rows[] = {
    {"a {b{c,d}}", "(pipe(run('a' '{b'{<'c'><'d'>}'}')))"},
    {"a *.c ?b", "(pipe(run('a' *'.c' ?'b')))"},
    {"a [ab]c [!a-c]* [^x] []a]", "(pipe(run('a' [ab]'c' [!a-c]* [^x] []a])))"},
    {"a {b,c}d", "(pipe(run('a' {<'b'><'c'>}'d')))"},
    {"a {b,{c,d}e}f", "(pipe(run('a' {<'b'><{<'c'><'d'>}'e'>}'f')))"},
    {"a {,b} b{c,}", "(pipe(run('a' {<><'b'>} 'b'{<'c'><>})))"},
    {"a {b,\"c,d\"\\,} {'e f',*.g}", "(pipe(run('a' {<'b'><'c,d,'>} {<'e f'><*'.g'>})))"},
    {"a {b,{c},d}", "(pipe(run('a' {<'b'><'{c}'><'d'>})))"},
    {"a '*' \"?\" \\* '[ab]' \"{a,b}\" \\{a,b} {a\\,b} \"*\"*", "(pipe(run('a' '*' '?' '*' '[ab]' '{a,b}' '{a,b}' '{a,b}' '*'*)))"},
    {"a {${X},b}c {\"$X\",b}", "(pipe(run('a' {<$X><'b'>}'c' {<\"$X><'b'>})))"},
    {"a {b,c}{d,e}", "(pipe(run('a' {<'b'><'c'>}{<'d'><'e'>})))"},
    {"a {},b} {\\\n},b} x{},b x{b}}", "(pipe(run('a' '{},b}' '{},b}' 'x{},b' 'x{b}}')))"},
    {"a x{b},{c,d} {b},{c,d}", "(pipe(run('a' 'x{b},'{<'c'><'d'>} '{b},'{<'c'><'d'>})))"},
    {"a {b{},c} {x{},b},c}", "(pipe(run('a' {<'b{}'><'c'>} {<'x{}'><'b'>}',c}')))"},
    {"a x{}\",\"b} x{},b\"}\" x{}\\,b}", "(pipe(run('a' 'x{},b}' 'x{},b}' 'x{},b}')))"},
};

static const table_row forms_rows[] = {
    {"for x in a *.b \"$C\"; do d \"$x\"; done", "(pipe(for(x 'a' *'.b' \"$C (pipe(run('d' \"$x))))))"},
    {"for x in a\ndo\nb\nc\ndone", "(pipe(for(x 'a' (pipe(run('b')) pipe(run('c'))))))"},
    {"for x\nin ; do a; done", "(pipe(for(x (pipe(run('a'))))))"},
    {"if a; then b; fi", "(pipe(if((pipe(run('a'))) (pipe(run('b'))))))"},
    {"if a\nthen b; else c\nd\nfi", "(pipe(if((pipe(run('a'))) (pipe(run('b'))) (pipe(run('c')) pipe(run('d'))))))"},
    {"if a && b | c; then d; fi > e 2>&1", "(pipe(if((pipe(run('a')) and pipe(run('b') run('c'))) (pipe(run('d'))) 1>'e' 2>&1)))"},
    {"(a; b)", "(pipe(group((pipe(run('a')) pipe(run('b'))))))"},
    {"(a) > b && (c | d)", "(pipe(group((pipe(run('a'))) 1>'b')) and pipe(group((pipe(run('c') run('d'))))))"},
    {"for x in a; do if b; then (c); fi; done | d", "(pipe(for(x 'a' (pipe(if((pipe(run('b'))) (pipe(group((pipe(run('c')))))))))) run('d')))"},
    {"if (a) then b; fi", "(pipe(if((pipe(group((pipe(run('a')))))) (pipe(run('b'))))))"},
    {"! (a)", "(not pipe(group((pipe(run('a'))))))"},
    {"for x in a; do b; done; c", "(pipe(for(x 'a' (pipe(run('b'))))) pipe(run('c')))"},
};

static void t_words_and_quotes(ctest_t *test) {
    expect_rows(test, words_rows, sizeof words_rows / sizeof words_rows[0]);
}

static void t_signs_between_commands(ctest_t *test) {
    expect_rows(test, joins_rows, sizeof joins_rows / sizeof joins_rows[0]);
}

static void t_files_and_channels(ctest_t *test) {
    expect_rows(test, redirects_rows, sizeof redirects_rows / sizeof redirects_rows[0]);
}

static void t_here_documents(ctest_t *test) {
    expect_rows(test, here_rows, sizeof here_rows / sizeof here_rows[0]);
}

static void t_names_and_values(ctest_t *test) {
    expect_rows(test, names_rows, sizeof names_rows / sizeof names_rows[0]);
}

static void t_file_patterns_and_choices(ctest_t *test) {
    expect_rows(test, patterns_rows, sizeof patterns_rows / sizeof patterns_rows[0]);
}

static void t_loops_conditions_and_groups(ctest_t *test) {
    expect_rows(test, forms_rows, sizeof forms_rows / sizeof forms_rows[0]);
}

static void t_each_step_knows_its_place(ctest_t *test) {
    static const uint32_t places[] = {0, 0, 0, 0, 0, 5, 7, 7, 7, 9, 12, 13, 15};
    size_t count = sizeof places / sizeof places[0];
    CHECK_EQ_U64(test, shline_read(&line, core_str_from_cstr("a && ! b >  c$X'd'")), SHLINE_READ);
    CHECK_EQ_U64(test, line.count, count);
    for (size_t node = 0; node < count; node++) {
        CHECK_EQ_U64(test, line.nodes[node].place, places[node]);
    }
    CHECK_EQ_U64(test, shline_text(&line, line.count).len, 0);
}

CTEST_SUITE("shline_lines", {"words_and_quotes", t_words_and_quotes},
            {"signs_between_commands", t_signs_between_commands},
            {"files_and_channels", t_files_and_channels},
            {"here_documents", t_here_documents},
            {"names_and_values", t_names_and_values},
            {"file_patterns_and_choices", t_file_patterns_and_choices},
            {"loops_conditions_and_groups", t_loops_conditions_and_groups},
            {"each_step_knows_its_place", t_each_step_knows_its_place})
