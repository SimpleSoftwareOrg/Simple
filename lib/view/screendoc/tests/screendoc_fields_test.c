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

static void t_a_table_of_an_action_is_sound(ctest_t *test) {
    screendoc_rules rules = fields_rules();
    screendoc_press press = fields_presses[0];
    rules.presses = &press;
    press.word = NULL;
    CHECK(test, !screendoc_rules_sound(&rules));
    press = fields_presses[0];
    press.names_screen = true;
    CHECK(test, !screendoc_rules_sound(&rules));
    press = fields_presses[0];
    press.days = press.money;
    CHECK(test, !screendoc_rules_sound(&rules));
    press = fields_presses[0];
    press.may_count = 0;
    press.take_count = 0;
    CHECK(test, screendoc_rules_sound(&rules));
}

CTEST_SUITE("screendoc_fields",
            {"a_form_of_an_action_passes", t_a_form_of_an_action_passes},
            {"a_form_that_cannot_work_is_told_why", t_a_form_that_cannot_work_is_told_why},
            {"what_is_written_and_what_may_be_left_out", t_what_is_written_and_what_may_be_left_out},
            {"a_source_is_not_called_form", t_a_source_is_not_called_form},
            {"a_table_of_an_action_is_sound", t_a_table_of_an_action_is_sound})
