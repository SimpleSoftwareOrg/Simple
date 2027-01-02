#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

static const char *const fields_takes[] = {"date", "bar", "note", "guests"};
static const screendoc_press fields_presses[] = {
    {.name = "till.count", .takes = fields_takes, .word = "Save the count", .take_count = 2, .may_count = 2, .money = 2, .days = 1, .fields = true},
};

static const char fields_parts[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"form\",\"save\"]},"
    "{\"id\":\"form\",\"component\":\"Form\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"children\":[\"day\",\"bar\",\"note\"]},"
    "{\"id\":\"day\",\"component\":\"FormItem\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"Night\",\"required\":true,"
    "\"error\":{\"@path\":\"/form/faults/date\"},\"child\":\"day_in\"},"
    "{\"id\":\"day_in\",\"component\":\"DateTimeInput\",\"label\":\"Night\",\"enableDate\":true,\"value\":{\"@path\":\"/form/date\"}},"
    "{\"id\":\"bar\",\"component\":\"FormItem\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
    "\"label\":\"Bar\",\"error\":{\"@path\":\"/form/faults/bar\"},\"child\":\"bar_in\"},"
    "{\"id\":\"bar_in\",\"component\":\"MoneyInput\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
    "\"currency\":\"EUR\",\"value\":{\"@path\":\"/form/bar\"}},"
    "{\"id\":\"note\",\"component\":\"FormItem\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
    "\"label\":\"Note\",\"error\":{\"@path\":\"/form/faults/note\"},\"child\":\"note_in\"},"
    "{\"id\":\"note_in\",\"component\":\"TextField\",\"label\":\"Note\",\"variant\":\"longText\",\"value\":{\"@path\":\"/form/note\"}},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"till.count\",\"context\":{"
    "\"date\":{\"@path\":\"/form/date\"},\"bar\":{\"@path\":\"/form/bar\"},\"note\":{\"@path\":\"/form/note\"}}}}},"
    "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save the count\"}";

typedef struct fields_case {
    const char *old;
    const char *fresh;
    const char *said;
} fields_case;

static screendoc_rules fields_rules(void) {
    screendoc_rules rules = screendoc_kit_rules;
    rules.presses = fields_presses;
    rules.press_count = 1;
    return rules;
}

static const char *fields_judge(const char *parts) {
    const screendoc_rules rules = fields_rules();
    return screendoc_kit_judged(&rules, screendoc_kit_small("", parts), "today");
}

static void t_a_form_of_an_action_passes(ctest_t *test) {
    const screendoc_rules rules = fields_rules();
    CHECK(test, screendoc_rules_sound(&rules));
    CHECK_EQ_STR(test, fields_judge(fields_parts), "");
}

static const fields_case fields_wrong[] = {
    {"\"name\":\"till.count\"", "\"name\":\"till.cout\"", "part save, action: \"till.cout\" is not an action a button can start. Close to it: till.count"},
    {"\"date\":{\"@path\":\"/form/date\"},\"bar\"", "\"bar\"", "part save, date: is needed by this action, but is missing in its context."},
    {"\"date\":{\"@path\":\"/form/date\"},\"bar\"", "\"confirm\":true,\"date\":{\"@path\":\"/form/date\"},\"bar\"",
     "part save, action: \"confirm\" is not known. Possible: date, bar, note, guests."},
    {"\"date\":{\"@path\":\"/form/date\"},\"bar\"", "\"date\":{\"@path\":\"/form/dat\"},\"bar\"",
     "part save, date: no input of this screen fills the field \"dat\"."},
    {"\"date\":{\"@path\":\"/form/date\"},\"bar\"", "\"date\":{\"@path\":\"/night/rows\"},\"bar\"",
     "part save, date: is written here, or the field of an input"},
    {"\"date\":{\"@path\":\"/form/date\"},\"bar\"", "\"date\":[1],\"bar\"", "part save, date: is one value: text, a number, true or false."},
    {"\"note\":{\"@path\":\"/form/note\"}}", "\"guests\":{\"@path\":\"/form/bar\"}}",
     "part save, guests: is no amount of money, so a MoneyInput cannot fill it. Take a TextField."},
    {"\"text\":\"Save the count\"", "\"text\":\"See more\"", "part save: needs a Text of its own that says only \"Save the count\""},
    {"\"value\":{\"@path\":\"/form/date\"}", "\"value\":\"2027-01-13\"", "part day_in, value: is the place of a field in the form"},
    {"\"value\":{\"@path\":\"/form/date\"}", "\"value\":{\"@path\":\"/form/faults\"}", "part day_in, value: is the place of a field in the form"},
    {"\"error\":{\"@path\":\"/form/faults/date\"}", "\"error\":{\"@path\":\"/form/faults/bar\"}",
     "part day, error: is for the field \"bar\", but the input inside fills another one."},
    {"\"error\":{\"@path\":\"/form/faults/date\"}", "\"error\":\"Wrong\"", "part day, error: is where the server says what is wrong with the field"},
    {"\"label\":\"Night\",\"required\":true,\"error\":{\"@path\":\"/form/faults/date\"},", "\"label\":\"Night\",", "part day: needs \"error\"."},
    {"\"currency\":\"EUR\"", "\"currency\":\"USD\"", "part bar_in, currency: is chosen by name in the screen"},
};

static void t_a_form_that_cannot_work_is_told_why(ctest_t *test) {
    for (size_t index = 0; index < sizeof fields_wrong / sizeof *fields_wrong; index++) {
        const fields_case *one = &fields_wrong[index];
        const char *said = fields_judge(screendoc_kit_edited(fields_parts, (screendoc_kit_edit){.old = one->old, .fresh = one->fresh}));
        CHECK(test, screendoc_kit_holds(said, one->said));
        if (!screendoc_kit_holds(said, one->said)) CHECK_EQ_STR(test, said, one->said);
    }
}

static void t_what_is_written_and_what_may_be_left_out(ctest_t *test) {
    CHECK_EQ_STR(test,
                 fields_judge(screendoc_kit_edited(fields_parts, (screendoc_kit_edit){.old = ",\"note\":{\"@path\":\"/form/note\"}}", .fresh = "}"})), "");
    CHECK_EQ_STR(test, fields_judge(screendoc_kit_edited(fields_parts, (screendoc_kit_edit){.old = "\"date\":{\"@path\":\"/form/date\"},\"bar\"",
                                                                                          .fresh = "\"date\":\"2027-01-13\",\"guests\":3,\"bar\""})), "");
}

static void t_a_source_is_not_called_form(ctest_t *test) {
    const screendoc_rules rules = fields_rules();
    const char *said = screendoc_kit_judged(&rules, screendoc_kit_small("\"form\":{\"read\":\"nights.list\"}", fields_parts), "today");
    CHECK(test, said[0] != '\0');
}

enum { FIELDS_MAX = 32, FIELDS_LAST = 31, FIELDS_BOUND = 4, FIELDS_OVER_DAYS = 5, FIELDS_OVER_MONEY = 7 };

static const char *const fields_full[FIELDS_MAX] = {
    "field_00", "field_01", "field_02", "field_03", "field_04", "field_05", "field_06", "field_07",
    "field_08", "field_09", "field_10", "field_11", "field_12", "field_13", "field_14", "field_15",
    "field_16", "field_17", "field_18", "field_19", "field_20", "field_21", "field_22", "field_23",
    "field_24", "field_25", "field_26", "field_27", "field_28", "field_29", "field_30", "field_31",
};

static bool fields_press_sound(screendoc_press press) {
    screendoc_rules rules = fields_rules();
    rules.presses = &press;
    return screendoc_rules_sound(&rules);
}

static void t_a_table_of_an_action_is_sound(ctest_t *test) {
    screendoc_press press = fields_presses[0];
    press.word = NULL;
    CHECK(test, !fields_press_sound(press));
    press = fields_presses[0];
    press.names_screen = true;
    CHECK(test, !fields_press_sound(press));
    press = fields_presses[0];
    press.days = press.money;
    CHECK(test, !fields_press_sound(press));
    press = fields_presses[0];
    press.may_count = 0;
    press.take_count = 0;
    CHECK(test, !fields_press_sound(press));
    press.money = 0;
    press.days = 0;
    CHECK(test, fields_press_sound(press));
}

static void t_out_of_range_bits_and_non_form_bits_are_refused(ctest_t *test) {
    screendoc_press press = fields_presses[0];
    press.days = UINT32_C(1) << FIELDS_BOUND;
    CHECK(test, !fields_press_sound(press));
    press.days = UINT32_C(1) << FIELDS_OVER_DAYS;
    CHECK(test, !fields_press_sound(press));
    press = fields_presses[0];
    press.money = UINT32_C(1) << FIELDS_BOUND;
    CHECK(test, !fields_press_sound(press));
    press.money = UINT32_C(1) << FIELDS_OVER_MONEY;
    CHECK(test, !fields_press_sound(press));
    press = (screendoc_press){.name = "till.open", .takes = fields_takes, .shown = "date", .take_count = 1, .days = 1};
    CHECK(test, !fields_press_sound(press));
    press.days = 0;
    press.ids = 1;
    CHECK(test, !fields_press_sound(press));
    press.ids = 0;
    press.money = 1;
    CHECK(test, !fields_press_sound(press));
    press.money = 0;
    CHECK(test, fields_press_sound(press));
}

static void t_ids_bits_and_overlaps_are_refused(ctest_t *test) {
    screendoc_press press = fields_presses[0];
    press.ids = UINT32_C(1) << FIELDS_BOUND;
    CHECK(test, !fields_press_sound(press));
    press.ids = UINT32_C(1) << 2;
    CHECK(test, fields_press_sound(press));
    press.ids = press.money;
    CHECK(test, !fields_press_sound(press));
    press.ids = press.days;
    CHECK(test, !fields_press_sound(press));
    press = (screendoc_press){.name = "till.count", .takes = fields_full, .word = "Save the count", .take_count = 1, .may_count = FIELDS_LAST,
                              .ids = UINT32_C(1) << FIELDS_LAST, .fields = true};
    CHECK(test, fields_press_sound(press));
}

static void t_duplicate_takes_and_last_field_bit_are_checked(ctest_t *test) {
    static const char *const duplicate[] = {"line", "date", "amount", "date"};
    static const char *const twice[] = {"date", "date"};
    screendoc_press press = fields_presses[0];
    press.takes = duplicate;
    CHECK(test, !fields_press_sound(press));
    press = (screendoc_press){.name = "till.open", .takes = twice, .shown = "date", .take_count = 2};
    CHECK(test, !fields_press_sound(press));
    press = (screendoc_press){.name = "till.count", .takes = fields_full, .word = "Save the count", .take_count = 1, .may_count = FIELDS_LAST,
                              .days = UINT32_C(1) << FIELDS_LAST, .fields = true};
    CHECK(test, fields_press_sound(press));
    press.money = UINT32_C(1) << FIELDS_LAST;
    CHECK(test, !fields_press_sound(press));
}

static const char answer_parts[] =
    "{\"id\":\"root\",\"component\":\"Button\",\"child\":\"said\",\"action\":{\"event\":{\"name\":\"till.day\",\"context\":{"
    "\"date\":\"2027-01-13\",\"closed\":true}}}},{\"id\":\"said\",\"component\":\"Text\",\"text\":\"It was closed\"}";
static const char *const answer_takes[] = {"date", "closed"};
static const screendoc_answer answer_words = {.flag = "closed", .when_true = "It was closed", .when_false = "It was open"};
static const screendoc_press answer_press = {
    .name = "till.day", .takes = answer_takes, .word = "Save the day", .answer = &answer_words, .take_count = 2, .days = 1, .fields = true};

static const char *answer_judged(const char *old, const char *fresh) {
    screendoc_rules rules = fields_rules();
    rules.presses = &answer_press;
    return screendoc_kit_judged(
        &rules, screendoc_kit_small("", screendoc_kit_edited(answer_parts, (screendoc_kit_edit){.old = old, .fresh = fresh})), "today");
}

static void t_a_button_says_the_answer_it_sends(ctest_t *test) {
    CHECK_EQ_STR(test, answer_judged("\"closed\":true", "\"closed\":true"), "");
    CHECK(test, screendoc_kit_holds(answer_judged("\"closed\":true", "\"closed\":false"), "says only \"It was open\""));
    CHECK(test, screendoc_kit_holds(answer_judged("\"It was closed\"", "\"It was open\""), "says only \"It was closed\""));
    CHECK(test, screendoc_kit_holds(answer_judged("\"It was closed\"", "\"Save the day\""), "says only \"It was closed\""));
    CHECK(test, screendoc_kit_holds(answer_judged("\"closed\":true", "\"closed\":\"true\""), "says only \"Save the day\""));
}

static void t_the_two_answers_of_an_action_are_sound(ctest_t *test) {
    static const screendoc_answer same = {.flag = "closed", .when_true = "It was open", .when_false = "It was open"};
    static const screendoc_answer unknown = {.flag = "shut", .when_true = "It was closed", .when_false = "It was open"};
    static const screendoc_answer silent = {.flag = "closed", .when_true = "It was closed"};
    const screendoc_answer *const wrong[] = {&same, &unknown, &silent};
    screendoc_press press = answer_press;
    CHECK(test, fields_press_sound(press));
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) {
        press.answer = wrong[index];
        CHECK(test, !fields_press_sound(press));
    }
    press = answer_press;
    press.word = NULL;
    CHECK(test, !fields_press_sound(press));
}

CTEST_SUITE("screendoc_fields",
            {"a_button_says_the_answer_it_sends", t_a_button_says_the_answer_it_sends},
            {"the_two_answers_of_an_action_are_sound", t_the_two_answers_of_an_action_are_sound},
            {"a_form_of_an_action_passes", t_a_form_of_an_action_passes},
            {"a_form_that_cannot_work_is_told_why", t_a_form_that_cannot_work_is_told_why},
            {"what_is_written_and_what_may_be_left_out", t_what_is_written_and_what_may_be_left_out},
            {"a_source_is_not_called_form", t_a_source_is_not_called_form},
            {"a_table_of_an_action_is_sound", t_a_table_of_an_action_is_sound},
            {"out_of_range_bits_and_non_form_bits_are_refused", t_out_of_range_bits_and_non_form_bits_are_refused},
            {"ids_bits_and_overlaps_are_refused", t_ids_bits_and_overlaps_are_refused},
            {"duplicate_takes_and_last_field_bit_are_checked", t_duplicate_takes_and_last_field_bit_are_checked})
