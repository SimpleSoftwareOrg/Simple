#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/designform/tests/designform_kit.h"

static designform form;
static designform_refusal why;
static kit_text made;
static kit_text usual;
static kit_text written;

static bool is(core_str_t text, const char *wanted) {
    return core_str_eq(text, core_str_from_cstr(wanted));
}

static void reads(ctest_t *test, core_str_t text) {
    CHECK(test, designform_read(text, &form, &why));
    CHECK_EQ_U64(test, why.reason, DESIGNFORM_OK);
}

static void writes(ctest_t *test, core_str_t wanted) {
    (void)core_buf_init(&written.buf, written.room, sizeof written.room);
    CHECK(test, designform_write(&form, &written.buf));
    CHECK_EQ_MEM(test, written.buf.data, written.buf.len, wanted.ptr, wanted.len);
}

static void t_every_kind_of_form_reads_and_writes_back_the_same(ctest_t *test) {
    static const uint32_t counts[DESIGNFORM_KINDS] = {0, 17, 25, 10, 6, 4, 8};
    for (uint32_t kind = DESIGNFORM_ANALYSIS; kind < DESIGNFORM_KINDS; kind++) {
        reads(test, kit_example((designform_kind)kind));
        CHECK_EQ_U64(test, form.kind, kind);
        CHECK_EQ_U64(test, form.count, counts[kind]);
        writes(test, kit_example((designform_kind)kind));
    }
}

static void t_an_analysis_with_two_folders_reads_and_writes_back_the_same(ctest_t *test) {
    reads(test, designform_folders_example());
    CHECK_EQ_U64(test, form.kind, DESIGNFORM_ANALYSIS);
    const designform_line *folder = designform_next(&form, DESIGNFORM_FOLDER, NULL);
    CHECK(test, folder != NULL && is(folder->name, "systems/door/entry"));
    folder = designform_next(&form, DESIGNFORM_FOLDER, folder);
    CHECK(test, folder != NULL && is(folder->name, "systems/door/list"));
    CHECK(test, designform_next(&form, DESIGNFORM_FOLDER, folder) == NULL);
    writes(test, designform_folders_example());
}

static void t_another_order_is_written_in_the_usual_one(ctest_t *test) {
    designform_start(&made, DESIGNFORM_CARD);
    designform_repeat(&made, "needs c\nexample X1 for R2\nnever d\nthen e f=1\nwhen g h=1\nrule R2 i\n", 1);
    reads(test, core_buf_str(&made.buf));
    designform_start(&usual, DESIGNFORM_CARD);
    designform_repeat(&usual, "rule R2 i\nexample X1 for R2\nwhen g h=1\nthen e f=1\nnever d\nneeds c\n", 1);
    writes(test, core_buf_str(&usual.buf));
}

static void t_an_event_that_must_not_come_is_read(ctest_t *test) {
    const designform_line *never;
    reads(test, kit_example(DESIGNFORM_ANALYSIS));
    never = designform_next(&form, DESIGNFORM_NEVER, NULL);
    CHECK(test, never != NULL && is(never->name, "door.let_in") && never->text.len == 0);
    reads(test, kit_example(DESIGNFORM_DESIGN));
    never = designform_next(&form, DESIGNFORM_NEVER, NULL);
    CHECK(test, never != NULL && is(never->name, "door.let_in") && is(never->text, "ticket=7"));
    CHECK(test, !designform_read(kit_changed(&made, DESIGNFORM_DESIGN, "never door", "not door"), &form, &why));
    CHECK_EQ_U64(test, why.reason, DESIGNFORM_UNKNOWN_WORD);
    CHECK_EQ_U64(test, why.line, 27);
}

static const designform_line *stands(ctest_t *test, const designform_line *line, const char *name, const char *other) {
    CHECK(test, line != NULL);
    CHECK(test, line != NULL && is(line->name, name));
    CHECK(test, line != NULL && is(line->other, other));
    return line;
}

static void t_events_know_their_partner(ctest_t *test) {
    reads(test, kit_example(DESIGNFORM_DESIGN));
    const designform_line *line = stands(test, designform_next(&form, DESIGNFORM_IN, NULL), "door.scan", "door");
    CHECK_EQ_U64(test, line->number, 6);
    line = stands(test, designform_next(&form, DESIGNFORM_OUT, NULL), "door.let_in", "door.list");
    line = stands(test, designform_next(&form, DESIGNFORM_OUT, line), "door.refused", "");
    CHECK(test, designform_next(&form, DESIGNFORM_OUT, line) == NULL);
}

static void t_the_events_a_part_gives_are_listed(ctest_t *test) {
    core_str_t event = {0};
    reads(test, kit_example(DESIGNFORM_DESIGN));
    core_str_t rest = designform_next(&form, DESIGNFORM_ON, NULL)->text;
    CHECK(test, designform_listed(&rest, &event));
    CHECK(test, is(event, "door.let_in"));
    CHECK(test, designform_listed(&rest, &event));
    CHECK(test, is(event, "door.refused"));
    CHECK(test, !designform_listed(&rest, &event));
}

static void splits(ctest_t *test, core_str_t *rest, const char *wanted_name, const char *wanted_value) {
    core_str_t name = {0};
    core_str_t value = {0};
    CHECK(test, designform_field(rest, &name, &value));
    CHECK(test, is(name, wanted_name));
    CHECK(test, is(value, wanted_value));
}

static void t_fields_are_split_into_name_and_value(ctest_t *test) {
    core_str_t name = {0};
    core_str_t value = {0};
    reads(test, kit_changed(&made, DESIGNFORM_DESIGN, "why=already_in", "at=20:15"));
    core_str_t rest = designform_next(&form, DESIGNFORM_THEN, NULL)->text;
    splits(test, &rest, "ticket", "7");
    splits(test, &rest, "at", "20:15");
    CHECK(test, !designform_field(&rest, &name, &value));
    rest = designform_next(&form, DESIGNFORM_EVENT, NULL)->text;
    splits(test, &rest, "ticket", "u64");
}

static void marked(ctest_t *test, const designform_line *part, uint8_t risk, uint8_t answer) {
    CHECK_EQ_U64(test, part->risk, risk);
    CHECK_EQ_U64(test, part->outside, answer);
    CHECK_EQ_U64(test, part->screen, answer);
    CHECK_EQ_U64(test, part->skeleton, answer);
}

static void t_marks_of_a_part_are_read(ctest_t *test) {
    reads(test, kit_example(DESIGNFORM_TREE));
    const designform_line *part = stands(test, designform_next(&form, DESIGNFORM_PART, NULL), "door", "");
    marked(test, part, DESIGNFORM_RISK_LOW, DESIGNFORM_NO);
    part = stands(test, designform_next(&form, DESIGNFORM_PART, part), "door.entry", "door");
    marked(test, part, DESIGNFORM_RISK_HIGH, DESIGNFORM_YES);
    CHECK_EQ_U64(test, part->hash[0], 0x51);
    CHECK_EQ_U64(test, part->hash[DESIGNFORM_HASH_BYTES - 1], 0xd2);
    CHECK_EQ_U64(test, designform_next(&form, DESIGNFORM_ONE_PERSON, NULL)->answer, DESIGNFORM_NO);
}

static void t_each_mark_has_a_place_of_its_own(ctest_t *test) {
    reads(test, kit_changed(&made, DESIGNFORM_TREE, "outside yes screen yes skeleton yes", "outside yes screen no skeleton no"));
    const designform_line *part = designform_next(&form, DESIGNFORM_PART, designform_next(&form, DESIGNFORM_PART, NULL));
    CHECK_EQ_U64(test, part->outside, DESIGNFORM_YES);
    CHECK_EQ_U64(test, part->screen, DESIGNFORM_NO);
    reads(test, kit_changed(&made, DESIGNFORM_TREE, "outside yes screen yes skeleton yes", "outside no screen yes skeleton no"));
    part = designform_next(&form, DESIGNFORM_PART, designform_next(&form, DESIGNFORM_PART, NULL));
    CHECK_EQ_U64(test, part->screen, DESIGNFORM_YES);
    CHECK_EQ_U64(test, part->skeleton, DESIGNFORM_NO);
    writes(test, core_buf_str(&made.buf));
}

static void t_a_result_says_what_was_checked(ctest_t *test) {
    reads(test, kit_example(DESIGNFORM_RESULT));
    const designform_line *rule = designform_next(&form, DESIGNFORM_RULE_RESULT, NULL);
    CHECK(test, rule != NULL && rule->answer == DESIGNFORM_YES && is(rule->text, "r1_a_ticket_goes_in_once"));
    rule = designform_next(&form, DESIGNFORM_RULE_RESULT, rule);
    CHECK(test, rule != NULL && rule->answer == DESIGNFORM_NO && is(rule->text, "the list of known tickets comes later"));
    reads(test, kit_changed(&made, DESIGNFORM_RESULT, "app door", "app none"));
    CHECK_EQ_U64(test, designform_next(&form, DESIGNFORM_APP, NULL)->name.len, 0);
    writes(test, core_buf_str(&made.buf));
    reads(test, kit_example(DESIGNFORM_SET));
    CHECK_EQ_U64(test, designform_next(&form, DESIGNFORM_FILE, NULL)->bytes, 48211);
}

static void only_without_example(ctest_t *test, const char *name) {
    const designform_line *rule = designform_rule_without_example(&form, NULL);
    CHECK(test, rule != NULL && is(rule->name, name));
    CHECK(test, designform_rule_without_example(&form, rule) == NULL);
}

static void t_a_rule_without_an_example_is_named(ctest_t *test) {
    reads(test, kit_example(DESIGNFORM_DESIGN));
    only_without_example(test, "R2");
    reads(test, kit_changed(&made, DESIGNFORM_DESIGN, "for R1", "for R2"));
    only_without_example(test, "R1");
    reads(test, kit_example(DESIGNFORM_CARD));
    CHECK(test, designform_rule_without_example(&form, NULL) == NULL);
}

static void t_a_yes_for_one_person_may_have_a_reason(ctest_t *test) {
    reads(test, kit_changed(&made, DESIGNFORM_DESIGN, "person yes", "person yes it is a page"));
    CHECK(test, is(designform_next(&form, DESIGNFORM_ONE_PERSON, NULL)->text, "it is a page"));
    writes(test, core_buf_str(&made.buf));
}

static void t_the_hash_is_that_of_the_text(ctest_t *test) {
    static const uint8_t wanted[] = {0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
                                     0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad};
    uint8_t hash[DESIGNFORM_HASH_BYTES] = {0};
    CHECK(test, designform_hash(core_str_from_cstr("abc"), hash));
    CHECK_EQ_MEM(test, hash, sizeof hash, wanted, sizeof wanted);
    CHECK(test, !designform_hash((core_str_t){NULL, 1}, hash));
}

CTEST_SUITE("designform_kind",
            {"every_kind_of_form_reads_and_writes_back_the_same", t_every_kind_of_form_reads_and_writes_back_the_same},
            {"an_analysis_with_two_folders_reads_and_writes_back_the_same", t_an_analysis_with_two_folders_reads_and_writes_back_the_same},
            {"another_order_is_written_in_the_usual_one", t_another_order_is_written_in_the_usual_one},
            {"an_event_that_must_not_come_is_read", t_an_event_that_must_not_come_is_read},
            {"events_know_their_partner", t_events_know_their_partner},
            {"the_events_a_part_gives_are_listed", t_the_events_a_part_gives_are_listed},
            {"fields_are_split_into_name_and_value", t_fields_are_split_into_name_and_value},
            {"marks_of_a_part_are_read", t_marks_of_a_part_are_read},
            {"each_mark_has_a_place_of_its_own", t_each_mark_has_a_place_of_its_own},
            {"a_result_says_what_was_checked", t_a_result_says_what_was_checked},
            {"a_rule_without_an_example_is_named", t_a_rule_without_an_example_is_named},
            {"a_yes_for_one_person_may_have_a_reason", t_a_yes_for_one_person_may_have_a_reason},
            {"the_hash_is_that_of_the_text", t_the_hash_is_that_of_the_text})
