#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/landorder/tests/landorder_kit.h"

#define ZEROS "00000000000000000000000000000000000000"
#define ROWS(list) (list), sizeof(list) / sizeof((list)[0])

typedef struct exchange {
    landorder_form form;
    const char *old;
    const char *fresh;
    landorder_fault fault;
    uint32_t line;
} exchange;

static landorder_kit_text text;
static landorder seen;
static char letters[LANDORDER_PLACE_BYTES + 1];

static void refused(ctest_t *test, landorder_form form, core_str_t input, landorder_refusal wanted) {
    static const landorder zeros;
    landorder_refusal found;
    memset(&seen, 1, sizeof seen);
    found = landorder_read(&seen, form, input);
    CHECK_EQ_U64(test, found.fault, wanted.fault);
    CHECK_EQ_U64(test, found.line, wanted.line);
    CHECK(test, (memcmp(&seen, &zeros, sizeof zeros) == 0) == (wanted.fault != LANDORDER_FINE));
}

static void all_refused(ctest_t *test, const exchange *rows, size_t count) {
    for (size_t place = 0; place < count; place++) {
        core_str_t changed = landorder_kit_change(&text, rows[place].form, rows[place].old, rows[place].fresh);
        CHECK(test, changed.len > 0u);
        refused(test, rows[place].form, changed, (landorder_refusal){rows[place].fault, rows[place].line});
    }
}

static void t_an_unknown_form(ctest_t *test) {
    static const exchange rows[] = {{LANDORDER_FORM_MOVED, "moved 1", "moved 2", LANDORDER_UNKNOWN_FORM, 1}};
    for (landorder_form form = LANDORDER_FORM_FIT; form <= LANDORDER_FORM_NOT_AGREED; form++) {
        for (landorder_form other = LANDORDER_FORM_FIT; other <= LANDORDER_FORM_NOT_AGREED; other++) {
            landorder_refusal wanted = {other == form ? LANDORDER_FINE : LANDORDER_UNKNOWN_FORM, other == form ? 0u : 1u};
            refused(test, other, core_str_from_cstr(landorder_kit_texts[form - LANDORDER_FORM_FIT]), wanted);
        }
    }
    all_refused(test, ROWS(rows));
    refused(test, LANDORDER_FORM_MOVED, core_str_from_cstr("hello"), (landorder_refusal){LANDORDER_UNKNOWN_FORM, 1});
    refused(test, LANDORDER_FORM_MOVED, (core_str_t){NULL, 0}, (landorder_refusal){LANDORDER_CUT_OFF, 1});
}

static void t_a_line_is_missing(ctest_t *test) {
    static const exchange rows[] = {
        {LANDORDER_FORM_FIT, "latest 01" ZEROS "\n", "", LANDORDER_LINE_MISSING, 3},
        {LANDORDER_FORM_FIT, "commit 04" ZEROS "\n", "", LANDORDER_LINE_MISSING, 21},
        {LANDORDER_FORM_FIT, "changes 2", "changes 3", LANDORDER_LINE_MISSING, 25},
        {LANDORDER_FORM_COPIED, "why \n", "", LANDORDER_LINE_MISSING, 5},
        {LANDORDER_FORM_MOVE, "folder lib/b\n", "", LANDORDER_LINE_MISSING, 49},
        {LANDORDER_FORM_AGREEMENT, "settled 0\n", "", LANDORDER_LINE_MISSING, 7},
        {LANDORDER_FORM_NOT_AGREED, "why owner\n", "", LANDORDER_LINE_MISSING, 5},
        {LANDORDER_FORM_FITTED, "layout yes\n", "", LANDORDER_LINE_MISSING, 22},
        {LANDORDER_FORM_FITTED, "folder lib/b\n", "", LANDORDER_LINE_MISSING, 26},
        {LANDORDER_FORM_FITTED, "steps 2", "steps 3", LANDORDER_LINE_MISSING, 27},
    };
    all_refused(test, ROWS(rows));
}

static void t_a_line_is_there_twice(ctest_t *test) {
    static const exchange rows[] = {
        {LANDORDER_FORM_FIT, "make commits\n", "make commits\nmake commits\n", LANDORDER_LINE_TWICE, 5},
        {LANDORDER_FORM_FIT, "changes 2", "changes 1", LANDORDER_LINE_TWICE, 20},
        {LANDORDER_FORM_MOVED, "end\n", "why x\nend\n", LANDORDER_LINE_TWICE, 7},
        {LANDORDER_FORM_MOVE, "folders 2", "folders 1", LANDORDER_LINE_TWICE, 49},
        {LANDORDER_FORM_FITTED, "folders 2", "folders 1", LANDORDER_LINE_TWICE, 26},
        {LANDORDER_FORM_FITTED, "steps 2", "steps 1", LANDORDER_LINE_TWICE, 18},
    };
    all_refused(test, ROWS(rows));
}

static void t_an_unknown_line(ctest_t *test) {
    static const exchange rows[] = {
        {LANDORDER_FORM_MOVED, "commit ", "Commit ", LANDORDER_LINE_UNKNOWN, 4},
        {LANDORDER_FORM_MOVED, "commit ", " commit ", LANDORDER_LINE_UNKNOWN, 4},
        {LANDORDER_FORM_MOVED, "why ", "\nwhy ", LANDORDER_LINE_UNKNOWN, 6},
        {LANDORDER_FORM_MOVED, "end\n", "end\r\n", LANDORDER_LINE_UNKNOWN, 7},
        {LANDORDER_FORM_FIT, "message 47", "message 46", LANDORDER_LINE_UNKNOWN, 19},
    };
    all_refused(test, ROWS(rows));
}

static void t_text_after_the_end(ctest_t *test) {
    static const exchange rows[] = {
        {LANDORDER_FORM_MOVED, "number\nend\n", "number\nend\n\n", LANDORDER_TEXT_AFTER_END, 8},
        {LANDORDER_FORM_MOVED, "number\nend\n", "number\nend\nx", LANDORDER_TEXT_AFTER_END, 8},
        {LANDORDER_FORM_MOVED, "number\nend\n", "number\nend\nend\n", LANDORDER_TEXT_AFTER_END, 8},
        {LANDORDER_FORM_MOVED, "number\nend\n", "number\nend\n ", LANDORDER_TEXT_AFTER_END, 8},
        {LANDORDER_FORM_FIT, "message 0\n\nend\n", "message 0\n\nend\nx", LANDORDER_TEXT_AFTER_END, 26},
    };
    all_refused(test, ROWS(rows));
}

static void t_a_value_that_is_none(ctest_t *test) {
    static const exchange rows[] = {
        {LANDORDER_FORM_MOVED, "result refused", "result Refused", LANDORDER_BAD_VALUE, 3},
        {LANDORDER_FORM_MOVED, "result refused", "result ", LANDORDER_BAD_VALUE, 3},
        {LANDORDER_FORM_MOVED, "result refused", "result", LANDORDER_BAD_VALUE, 3},
        {LANDORDER_FORM_MOVED, "commit 01", "commit 1", LANDORDER_BAD_VALUE, 4},
        {LANDORDER_FORM_MOVED, "commit 01", "commit A1", LANDORDER_BAD_VALUE, 4},
        {LANDORDER_FORM_MOVED, "landing 412", "landing ", LANDORDER_BAD_VALUE, 5},
        {LANDORDER_FORM_MOVED, "why an", "why \tan", LANDORDER_BAD_VALUE, 6},
        {LANDORDER_FORM_MOVED, "why an", "why \x7F" "an", LANDORDER_BAD_VALUE, 6},
        {LANDORDER_FORM_MOVED, "why an", "why \xC3\xA4", LANDORDER_FINE, 0},
        {LANDORDER_FORM_MOVED, "end\n", "end \n", LANDORDER_BAD_VALUE, 7},
        {LANDORDER_FORM_COPIED, "why \n", "why\n", LANDORDER_BAD_VALUE, 5},
        {LANDORDER_FORM_FIT, "/srv/homes/one two", "", LANDORDER_BAD_VALUE, 2},
        {LANDORDER_FORM_MOVE, "because unsteady", "because owed", LANDORDER_BAD_VALUE, 20},
        {LANDORDER_FORM_AGREEMENT, "kind taken-back-by-rule", "kind no", LANDORDER_BAD_VALUE, 5},
        {LANDORDER_FORM_AGREEMENT, "class none", "class repair", LANDORDER_BAD_VALUE, 6},
        {LANDORDER_FORM_NOT_AGREED, "why owner", "why no", LANDORDER_BAD_VALUE, 5},
        {LANDORDER_FORM_FITTED, "built-on same-folders", "built-on same", LANDORDER_BAD_VALUE, 20},
        {LANDORDER_FORM_FITTED, "layout yes", "layout 2", LANDORDER_BAD_VALUE, 22},
        {LANDORDER_FORM_FITTED, "protected owner", "protected ", LANDORDER_BAD_VALUE, 23},
    };
    all_refused(test, ROWS(rows));
}

static void t_a_number_that_is_none(ctest_t *test) {
    static const exchange rows[] = {
        {LANDORDER_FORM_FIT, "landing 413", "landing 0413", LANDORDER_BAD_VALUE, 5},
        {LANDORDER_FORM_FIT, "landing 413", "landing +413", LANDORDER_BAD_VALUE, 5},
        {LANDORDER_FORM_FIT, "landing 413", "landing 4294967296", LANDORDER_BAD_VALUE, 5},
        {LANDORDER_FORM_FIT, "landing 413", "landing 4294967295", LANDORDER_FINE, 0},
        {LANDORDER_FORM_FIT, "time 1767225600", "time 18446744073709551616", LANDORDER_BAD_VALUE, 6},
        {LANDORDER_FORM_FIT, "changes 2", "changes 02", LANDORDER_BAD_VALUE, 9},
        {LANDORDER_FORM_FIT, "change 57.2", "change 57", LANDORDER_BAD_VALUE, 10},
        {LANDORDER_FORM_FIT, "change 57.2", "change 57.2.1", LANDORDER_BAD_VALUE, 10},
        {LANDORDER_FORM_FIT, "change 57.2", "change 57.02", LANDORDER_BAD_VALUE, 10},
        {LANDORDER_FORM_FIT, "change 57.2", "change .2", LANDORDER_BAD_VALUE, 10},
        {LANDORDER_FORM_FIT, "message 47", "message 48", LANDORDER_BAD_VALUE, 13},
        {LANDORDER_FORM_FIT, "message 47", "message 047", LANDORDER_BAD_VALUE, 13},
        {LANDORDER_FORM_NOT_AGREED, "cluster 1", "cluster 4294967296", LANDORDER_BAD_VALUE, 7},
        {LANDORDER_FORM_NOT_AGREED, "run-epoch 0", "run-epoch -1", LANDORDER_BAD_VALUE, 11},
        {LANDORDER_FORM_FITTED, "built-on-landing 410", "built-on-landing 4294967296", LANDORDER_BAD_VALUE, 21},
    };
    all_refused(test, ROWS(rows));
}

static core_str_t copy_with(size_t name, size_t key) {
    static landorder copy;
    memcpy(&copy, &landorder_kit_samples[LANDORDER_FORM_COPY - 1], sizeof copy);
    memset(letters, 'x', sizeof letters);
    copy.content.copy.name = (core_str_t){letters, name};
    copy.content.copy.key = (core_str_t){letters, key};
    return landorder_kit_write(&text, &copy);
}

static core_str_t with_a_letter_more(core_str_t written, const char *mark) {
    size_t place = core_str_find(written, core_str_from_cstr(mark)) + strlen(mark);
    if (written.len == 0u || written.len >= sizeof text.bytes || place > written.len) {
        return (core_str_t){"", 0};
    }
    memmove(text.bytes + place + 1u, text.bytes + place, written.len - place);
    text.bytes[place] = 'x';
    return (core_str_t){text.bytes, written.len + 1u};
}

static void t_a_value_that_is_too_long(ctest_t *test) {
    static const exchange rows[] = {
        {LANDORDER_FORM_FIT, "message 47", "message 65537", LANDORDER_TOO_LONG, 13},
        {LANDORDER_FORM_FIT, "message 47", "message 65536", LANDORDER_CUT_OFF, 13},
        {LANDORDER_FORM_MOVE, "question 30", "question 1025", LANDORDER_TOO_LONG, 7},
    };
    core_str_t longest = copy_with(LANDORDER_NAME_BYTES, LANDORDER_PLACE_BYTES);
    refused(test, LANDORDER_FORM_COPY, longest, (landorder_refusal){LANDORDER_FINE, 0});
    refused(test, LANDORDER_FORM_COPY, with_a_letter_more(longest, "\nkey "), (landorder_refusal){LANDORDER_TOO_LONG, 7});
    longest = copy_with(LANDORDER_NAME_BYTES, LANDORDER_PLACE_BYTES);
    refused(test, LANDORDER_FORM_COPY, with_a_letter_more(longest, "\nname "), (landorder_refusal){LANDORDER_TOO_LONG, 4});
    all_refused(test, ROWS(rows));
}

static void t_too_many_rows(ctest_t *test) {
    static const exchange rows[] = {
        {LANDORDER_FORM_FIT, "changes 2", "changes 17", LANDORDER_TOO_MANY, 9},
        {LANDORDER_FORM_FIT, "changes 2", "changes 4294967295", LANDORDER_TOO_MANY, 9},
        {LANDORDER_FORM_FIT, "changes 2", "changes 4294967298", LANDORDER_TOO_MANY, 9},
        {LANDORDER_FORM_MOVE, "reds 1", "reds 17", LANDORDER_TOO_MANY, 17},
        {LANDORDER_FORM_MOVE, "agreements 2", "agreements 65", LANDORDER_TOO_MANY, 18},
        {LANDORDER_FORM_MOVE, "folders 2", "folders 33", LANDORDER_TOO_MANY, 47},
        {LANDORDER_FORM_FITTED, "steps 2", "steps 17", LANDORDER_TOO_MANY, 6},
        {LANDORDER_FORM_FITTED, "folders 2", "folders 33", LANDORDER_TOO_MANY, 24},
        {LANDORDER_FORM_FITTED, "paths 2", "paths 513", LANDORDER_TOO_MANY, 8},
        {LANDORDER_FORM_FITTED, "targets 1", "targets 257", LANDORDER_TOO_MANY, 9},
    };
    all_refused(test, ROWS(rows));
}

CTEST_SUITE("landorder_refuse", {"an_unknown_form", t_an_unknown_form}, {"a_line_is_missing", t_a_line_is_missing},
            {"a_line_is_there_twice", t_a_line_is_there_twice}, {"an_unknown_line", t_an_unknown_line},
            {"text_after_the_end", t_text_after_the_end}, {"a_value_that_is_none", t_a_value_that_is_none},
            {"a_number_that_is_none", t_a_number_that_is_none}, {"a_value_that_is_too_long", t_a_value_that_is_too_long},
            {"too_many_rows", t_too_many_rows})
