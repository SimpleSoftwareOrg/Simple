#include "ctest/ctest.h"
#include "lib/fmt/talkform/tests/talkform_kit.h"

enum {
    INTERFACE = TALKFORM_INTERFACE,
    FINDING = TALKFORM_FINDING,
    QUESTION = TALKFORM_QUESTION,
    ANSWER = TALKFORM_ANSWER,
    ZERO_PLACE = 38
};

typedef struct row {
    talkform_kit_change change;
    talkform_refusal wanted;
} row;

static talkform form;
static talkform_refusal why;
static talkform_kit_text made;

static void refuses(ctest_t *test, core_str_t text, talkform_refusal wanted) {
    CHECK(test, !talkform_read(text, &form, &why));
    CHECK_EQ_U64(test, why.reason, wanted.reason);
    CHECK_EQ_U64(test, why.expected, wanted.expected);
    CHECK_EQ_U64(test, why.line, wanted.line);
    CHECK_EQ_U64(test, why.column, wanted.column);
    CHECK(test, talkform_kit_is_empty(&form));
}

static void refuses_rows(ctest_t *test, const row *rows, size_t count) {
    for (size_t place = 0; place < count; place++) {
        refuses(test, talkform_kit_changed(&made, rows[place].change), rows[place].wanted);
    }
}

static void reads(ctest_t *test, talkform_kit_change change) {
    CHECK(test, talkform_read(talkform_kit_changed(&made, change), &form, &why));
}

static void t_r5_a_receiver_is_refused(ctest_t *test) {
    static const row rows[] = {
        {{FINDING, "where:", "to: lead\nwhere:", NULL}, {TALKFORM_RECEIVER, TALKFORM_WHERE, 3, 1}},
        {{FINDING, "where:", "To: lead\nwhere:", NULL}, {TALKFORM_RECEIVER, TALKFORM_WHERE, 3, 1}},
        {{FINDING, "where:", "TO: lead\nwhere:", NULL}, {TALKFORM_RECEIVER, TALKFORM_WHERE, 3, 1}},
        {{FINDING, "where:", " to: lead\nwhere:", NULL}, {TALKFORM_RECEIVER, TALKFORM_WHERE, 3, 1}},
        {{FINDING, "where:", "to : lead\nwhere:", NULL}, {TALKFORM_RECEIVER, TALKFORM_WHERE, 3, 1}},
        {{FINDING, "where:", "cc: lead\nwhere:", NULL}, {TALKFORM_RECEIVER, TALKFORM_WHERE, 3, 1}},
        {{FINDING, "where:", "for: lead\nwhere:", NULL}, {TALKFORM_RECEIVER, TALKFORM_WHERE, 3, 1}},
        {{FINDING, "where:", "Recipient: lead\nwhere:", NULL}, {TALKFORM_RECEIVER, TALKFORM_WHERE, 3, 1}},
        {{FINDING, "where:", "send_to: lead\nwhere:", NULL}, {TALKFORM_RECEIVER, TALKFORM_WHERE, 3, 1}},
        {{FINDING, "where:", "send-to: lead\nwhere:", NULL}, {TALKFORM_RECEIVER, TALKFORM_WHERE, 3, 1}},
        {{FINDING, "kind:", "to: lead\nkind:", NULL}, {TALKFORM_RECEIVER, TALKFORM_KIND, 1, 1}},
        {{FINDING, NULL, NULL, "to: lead\n"}, {TALKFORM_RECEIVER, TALKFORM_NO_FIELD, 5, 1}},
        {{QUESTION, "\n\n", "\nto: lead\n\n", NULL}, {TALKFORM_RECEIVER, TALKFORM_NO_FIELD, 8, 1}},
        {{FINDING, "where:", "to:lead\nwhere:", NULL}, {TALKFORM_BAD_LINE, TALKFORM_WHERE, 3, 1}},
        {{FINDING, "where:", "sendtotototototototo: lead\nwhere:", NULL}, {TALKFORM_UNKNOWN_FIELD, TALKFORM_WHERE, 3, 1}},
    };
    refuses_rows(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_each_word_for_a_receiver_is_known(ctest_t *test) {
    static const char *const words[] = {"bcc",    "receiver", "receivers", "recipients", "sent to",
                                        "sendto", "agent",    "run",       "person",     "r-e-c-e-i-v-e-r-s"};
    for (size_t place = 0; place < sizeof words / sizeof words[0]; place++) {
        (void)core_buf_init(&made.buf, made.room, sizeof made.room);
        core_buf_put_str(&made.buf, core_str_from_cstr(words[place]));
        core_buf_put_str(&made.buf, core_str_from_cstr(": lead\n"));
        refuses(test, core_buf_str(&made.buf), (talkform_refusal){TALKFORM_RECEIVER, TALKFORM_KIND, 1, 1});
    }
}

static void t_r7_a_question_without_a_default_is_refused(ctest_t *test) {
    static const row rows[] = {
        {{QUESTION, "default: no\n", NULL, NULL}, {TALKFORM_MISSING, TALKFORM_DEFAULT, 5, 1}},
        {{QUESTION, "default: no", "default: later", NULL}, {TALKFORM_NO_SUCH_CHOICE, TALKFORM_DEFAULT, 5, 10}},
        {{QUESTION, "default: no", "default: No", NULL}, {TALKFORM_NO_SUCH_CHOICE, TALKFORM_DEFAULT, 5, 10}},
    };
    refuses_rows(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_r7_what_cannot_be_undone_defaults_to_no(ctest_t *test) {
    static const row rows[] = {
        {{QUESTION, "default: no", "default: yes", NULL}, {TALKFORM_DEFAULT_NOT_NO, TALKFORM_UNDO, 7, 7}},
        {{QUESTION, "choice: no\ndefault: no", "choice: later\ndefault: later", NULL}, {TALKFORM_DEFAULT_NOT_NO, TALKFORM_UNDO, 7, 7}},
    };
    refuses_rows(test, rows, sizeof rows / sizeof rows[0]);
    reads(test, (talkform_kit_change){QUESTION, "default: no\nminutes: 60\nundo: no", "default: yes\nminutes: 60\nundo: yes", NULL});
    CHECK_EQ_U64(test, form.default_choice, 1);
    CHECK_EQ_U64(test, form.undo, TALKFORM_UNDO_YES);
}

static void t_the_word_undo_must_be_said(ctest_t *test) {
    static const row rows[] = {
        {{QUESTION, "undo: no\n", NULL, NULL}, {TALKFORM_MISSING, TALKFORM_UNDO, 7, 1}},
        {{QUESTION, "undo: no", "undo: maybe", NULL}, {TALKFORM_BAD_VALUE, TALKFORM_UNDO, 7, 7}},
    };
    refuses_rows(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_lines_are_refused_with_what_was_expected(ctest_t *test) {
    static const row rows[] = {
        {{FINDING, "how:", "why:", NULL}, {TALKFORM_UNKNOWN_FIELD, TALKFORM_HOW, 4, 1}},
        {{FINDING, "where:", "tone: a\nwhere:", NULL}, {TALKFORM_UNKNOWN_FIELD, TALKFORM_WHERE, 3, 1}},
        {{FINDING, "what: The bell rings twice.\n", NULL, NULL}, {TALKFORM_MISSING, TALKFORM_WHAT, 2, 1}},
        {{FINDING, "where:", "what: x\nwhere:", NULL}, {TALKFORM_TOO_MANY, TALKFORM_WHERE, 3, 1}},
        {{FINDING, NULL, NULL, "choice: a\n"}, {TALKFORM_UNKNOWN_FIELD, TALKFORM_NO_FIELD, 5, 1}},
        {{ANSWER, NULL, NULL, "choice: yes\n"}, {TALKFORM_TOO_MANY, TALKFORM_NO_FIELD, 4, 1}},
        {{FINDING, "how: ", "how ", NULL}, {TALKFORM_BAD_LINE, TALKFORM_HOW, 4, 1}},
        {{FINDING, "how: ", "how:", NULL}, {TALKFORM_BAD_LINE, TALKFORM_HOW, 4, 1}},
        {{FINDING, "how: buck2 test //lib/ds/bell/...", "how: ", NULL}, {TALKFORM_EMPTY, TALKFORM_HOW, 4, 6}},
        {{FINDING, "how: ", "how:  ", NULL}, {TALKFORM_BAD_SPACE, TALKFORM_HOW, 4, 6}},
        {{FINDING, "bell/...", "bell/... ", NULL}, {TALKFORM_BAD_SPACE, TALKFORM_HOW, 4, 6}},
        {{FINDING, "finding", "chat", NULL}, {TALKFORM_BAD_KIND, TALKFORM_KIND, 1, 7}},
        {{FINDING, "kind: finding\n", NULL, NULL}, {TALKFORM_UNKNOWN_FIELD, TALKFORM_KIND, 1, 1}},
        {{FINDING, "kind: finding\n", "kind: finding\nkind: finding\n", NULL}, {TALKFORM_UNKNOWN_FIELD, TALKFORM_WHAT, 2, 1}},
        {{QUESTION, "choice: no", "choice: yes", NULL}, {TALKFORM_SAME_CHOICE, TALKFORM_CHOICE, 4, 9}},
    };
    refuses_rows(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_ends_are_refused_with_their_place(ctest_t *test) {
    static const row rows[] = {
        {{TALKFORM_NO_KIND, NULL, NULL, "\n"}, {TALKFORM_MISSING, TALKFORM_KIND, 1, 1}},
        {{TALKFORM_NO_KIND, NULL, NULL, "hello"}, {TALKFORM_CUT, TALKFORM_KIND, 1, 6}},
        {{TALKFORM_NO_KIND, NULL, NULL, "hello\n"}, {TALKFORM_BAD_LINE, TALKFORM_KIND, 1, 1}},
        {{TALKFORM_NO_KIND, NULL, NULL, "kind: finding\n"}, {TALKFORM_MISSING, TALKFORM_WHAT, 2, 1}},
        {{FINDING, "bell/...\n", "bell/...", NULL}, {TALKFORM_CUT, TALKFORM_HOW, 4, 34}},
        {{FINDING, NULL, NULL, "\n"}, {TALKFORM_NO_TEXT, TALKFORM_NO_FIELD, 6, 1}},
        {{FINDING, "how:", "\nhow:", NULL}, {TALKFORM_MISSING, TALKFORM_HOW, 4, 1}},
    };
    refuses_rows(test, rows, sizeof rows / sizeof rows[0]);
    refuses(test, core_str_from_cstr(""), (talkform_refusal){TALKFORM_BAD_SIZE, TALKFORM_NO_FIELD, 1, 1});
    refuses(test, (core_str_t){NULL, 3}, (talkform_refusal){TALKFORM_BAD_SIZE, TALKFORM_NO_FIELD, 1, 1});
}

static void t_hidden_and_control_characters_have_a_place(ctest_t *test) {
    static const row rows[] = {
        {{FINDING, "rings ", "rings\t", NULL}, {TALKFORM_BAD_BYTE, TALKFORM_NO_FIELD, 2, 21}},
        {{FINDING, "finding\n", "finding\r\n", NULL}, {TALKFORM_BAD_BYTE, TALKFORM_NO_FIELD, 1, 14}},
        {{FINDING, "twice", "twi\x7F" "ce", NULL}, {TALKFORM_BAD_BYTE, TALKFORM_NO_FIELD, 2, 25}},
        {{FINDING, "twice", "tw\xE2\x80\x8Bice", NULL}, {TALKFORM_BAD_BYTE, TALKFORM_NO_FIELD, 2, 24}},
        {{FINDING, NULL, NULL, "\nab\xE2\x80\xAE"}, {TALKFORM_BAD_BYTE, TALKFORM_NO_FIELD, 6, 3}},
        {{FINDING, NULL, NULL, "\nab\xFF"}, {TALKFORM_BAD_BYTE, TALKFORM_NO_FIELD, 6, 3}},
    };
    refuses_rows(test, rows, sizeof rows / sizeof rows[0]);
    core_str_t text = talkform_kit_changed(&made, (talkform_kit_change){FINDING, "twice", "twi#ce", NULL});
    CHECK_EQ_U64(test, made.room[ZERO_PLACE], '#');
    made.room[ZERO_PLACE] = '\0';
    refuses(test, text, (talkform_refusal){TALKFORM_BAD_BYTE, TALKFORM_NO_FIELD, 2, 25});
}

static void t_where_is_a_path_of_the_repository(ctest_t *test) {
    static const char *const refused[] = {"/lib", "lib/", "lib//ds", "../x", "lib/./x", "lib/ds x"};
    static const char *const valid[] = {"lib", "a.b/c-d_E9", "..."};
    for (size_t place = 0; place < sizeof refused / sizeof refused[0]; place++) {
        core_str_t text = talkform_kit_changed(&made, (talkform_kit_change){FINDING, "lib/ds/bell/src/bell.c", refused[place], NULL});
        refuses(test, text, (talkform_refusal){TALKFORM_BAD_PATH, TALKFORM_WHERE, 3, 8});
    }
    for (size_t place = 0; place < sizeof valid / sizeof valid[0]; place++) {
        reads(test, (talkform_kit_change){INTERFACE, "lib/ds/bell", valid[place], NULL});
        CHECK(test, core_str_eq(form.values[TALKFORM_WHERE], core_str_from_cstr(valid[place])));
    }
}

CTEST_SUITE("talkform_refusal",
            {"r5_a_receiver_is_refused", t_r5_a_receiver_is_refused},
            {"each_word_for_a_receiver_is_known", t_each_word_for_a_receiver_is_known},
            {"r7_a_question_without_a_default_is_refused", t_r7_a_question_without_a_default_is_refused},
            {"r7_what_cannot_be_undone_defaults_to_no", t_r7_what_cannot_be_undone_defaults_to_no},
            {"the_word_undo_must_be_said", t_the_word_undo_must_be_said},
            {"lines_are_refused_with_what_was_expected", t_lines_are_refused_with_what_was_expected},
            {"ends_are_refused_with_their_place", t_ends_are_refused_with_their_place},
            {"hidden_and_control_characters_have_a_place", t_hidden_and_control_characters_have_a_place},
            {"where_is_a_path_of_the_repository", t_where_is_a_path_of_the_repository})
