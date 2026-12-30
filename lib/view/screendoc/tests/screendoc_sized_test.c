#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_compute_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { SIZED_LOOSE = 24, SIZED_DATA = 4096 };

typedef struct sized_case {
    const char *given;
    const char *row;
    const char *drawn;
} sized_case;

static size_t sized_counted(ctest_t *test, const char *given, const char *row) {
    static char data[SIZED_DATA];
    CHECK_EQ_STR(test, screendoc_kit_compute_inline(given), "");
    int length = snprintf(data, sizeof data, "{\"bill\":{\"rows\":[{%s}],\"none\":[],\"may\":[]}}", row);
    CHECK(test, length > 0 && (size_t)length < sizeof data);
    static screendoc_feed feed;
    feed = screendoc_kit_feed(data);
    return screendoc_stored(screendoc_kit_read(), &feed) / 2;
}

static void t_a_count_is_never_below_the_drawn_words_and_close_to_them(ctest_t *test) {
    static const sized_case cases[] = {
        {"${formatNumber(value: guest_count)}", "\"guest_count\":1234567", "1,234,567"},
        {"${formatNumber(value: guest_count, decimals: 6)}", "\"guest_count\":-3", "-3.000000"},
        {"${juiNumber(value: guest_count)}", "\"guest_count\":-1234567890123", "\u22121,234,567,890,123"},
        {"${juiMoney(value: till_cents, currency: 'EUR')}", "\"till_cents\":5", "0.05\u00a0\u20ac"},
        {"${juiMoney(value: till_cents, currency: 'EUR')}", "\"till_cents\":-43105000", "\u2212431,050.00\u00a0\u20ac"},
        {"${juiMoney(value: juiAdd(a: till_cents, b: door_cents), currency: 'EUR')}", "\"till_cents\":99999,\"door_cents\":99999", "1,999.98\u00a0\u20ac"},
        {"${juiMoney(value: juiMultiply(a: till_cents, b: guest_count), currency: 'EUR')}", "\"till_cents\":999,\"guest_count\":999", "9,980.01\u00a0\u20ac"},
        {"${formatNumber(value: juiShare(part: till_cents, whole: door_cents, decimals: 6), decimals: 6)}", "\"till_cents\":99999,\"door_cents\":1",
         "9,999,900.000000"},
        {"${formatDate(value: night_day, format: 'EEEE d MMMM yyyy')}", "\"night_day\":\"2026-09-30\"", "Wednesday 30 September 2026"},
        {"${formatDate(value: opens_at, format: 'EEE d MMM, HH:mm')}", "\"opens_at\":\"2026-12-30T23:30\"", "Wed 30 Dec, 23:30"},
        {"${pluralize(value: guest_count, one: 'one guest', other: 'many of the guests')}", "\"guest_count\":2", "many of the guests"},
        {"${juiKnown(value: title, otherwise: 'no name')}", "\"title\":\"Lantern Night of the year\"", "Lantern Night of the year"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        size_t counted = sized_counted(test, cases[index].given, cases[index].row);
        CHECK(test, counted >= strlen(cases[index].drawn));
        CHECK(test, counted <= strlen(cases[index].drawn) + SIZED_LOOSE);
    }
}

static void t_a_value_that_is_not_known_takes_no_room(ctest_t *test) {
    CHECK_EQ_U64(test, sized_counted(test, "${formatNumber(value: guest_count)}", ""), 0);
    CHECK_EQ_U64(test, sized_counted(test, "${title}", "\"title\":null"), 0);
    CHECK_EQ_U64(test, sized_counted(test, "a${title}b", "\"title\":\"Lantern\""), 9);
}

static void t_of_a_choice_only_the_longest_counts(ctest_t *test) {
    static const char choice[] = "{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"late\"},"
                                 "\"then\":{\"@call\":\"formatString\",\"args\":{\"value\":\"It is late: ${title}, so hurry to the door.\"}},"
                                 "\"else\":\"In time.\",\"unknown\":\"Nobody knows when.\"}}";
    CHECK_EQ_STR(test, screendoc_kit_compute_text(choice), "");
    static screendoc_feed feed;
    feed = screendoc_kit_feed("{\"bill\":{\"rows\":[{\"title\":\"Lantern\",\"late\":false}],\"none\":[],\"may\":[]}}");
    CHECK_EQ_U64(test, screendoc_stored(screendoc_kit_read(), &feed) / 2, strlen("It is late: Lantern, so hurry to the door."));
    CHECK_EQ_U64(test, sized_counted(test, "${juiChoose(if: late, then: 'It is late today', else: 'In time')}", ""), strlen("It is late today"));
}

typedef struct sized_shown {
    const char *when;
    const char *row;
    uint32_t drawn;
    uint8_t reserved[4];
} sized_shown;

static const char *sized_quoted(const char *words) {
    return screendoc_kit_shaped(&(const screendoc_kit_shape){.pattern = words}, 1);
}

static size_t sized_drawn(ctest_t *test, const sized_shown *shown) {
    const char *part = screendoc_kit_joined("'Column','children':['word'],'juiShown':", shown->when, "},");
    const char *parts = sized_quoted(screendoc_kit_joined(part, "{'id':'word','component':'Text','juiVerbatim':true,'text':", ""));
    CHECK_EQ_STR(test, screendoc_kit_compute_part(parts, "{\"@call\":\"formatString\",\"args\":{\"value\":\"<${title}>\"}}", ""), "");
    const char *row = screendoc_kit_joined("{'bill':{'rows':[{'title':'Lantern'", shown->row, "}],'none':[],'may':[]}}");
    static screendoc_feed feed;
    feed = screendoc_kit_feed(sized_quoted(row));
    size_t drawn = screendoc_drawn(screendoc_kit_read(), &feed);
    CHECK_EQ_U64(test, screendoc_computed(screendoc_kit_read(), &feed), drawn == 3 ? strlen("<Lantern>") : 0);
    CHECK_EQ_U64(test, screendoc_stored(screendoc_kit_read(), &feed), drawn == 3 ? 2 * strlen("<Lantern>") : 0);
    return drawn;
}

static void t_a_part_that_is_not_shown_counts_itself_and_nothing_below(ctest_t *test) {
    static const sized_shown cases[] = {
        {"{'@path':'late'}", ",'late':true", 3, {0}},
        {"{'@path':'late'}", ",'late':false", 2, {0}},
        {"{'@path':'late'}", "", 2, {0}},
        {"{'@path':'late'}", ",'late':null", 2, {0}},
        {"{'@call':'juiEqual','args':{'a':{'@path':'state'},'b':'paid'}}", ",'state':'paid'", 3, {0}},
        {"{'@call':'juiEqual','args':{'a':{'@path':'state'},'b':'paid'}}", ",'state':'open'", 2, {0}},
        {"{'@call':'juiEqual','args':{'a':{'@path':'state'},'b':'paid'}}", "", 2, {0}},
        {"{'@call':'juiEqual','args':{'a':{'@path':'guest_count'},'b':12}}", ",'guest_count':12", 3, {0}},
        {"{'@call':'juiEqual','args':{'a':{'@path':'guest_count'},'b':12}}", ",'guest_count':13", 2, {0}},
        {"{'@call':'juiEqual','args':{'a':{'@path':'guest_count'},'b':12.0}}", ",'guest_count':13", 3, {0}},
        {"{'@call':'juiEqual','args':{'a':{'@path':'late'},'b':false}}", ",'late':false", 3, {0}},
        {"{'@call':'required','args':{'value':{'@path':'title'}}}", "", 3, {0}},
        {"{'@call':'required','args':{'value':{'@path':'guest_count'}}}", "", 2, {0}},
        {"{'@call':'not','args':{'value':{'@call':'required','args':{'value':{'@path':'guest_count'}}}}}", "", 3, {0}},
        {"{'@call':'not','args':{'value':{'@call':'required','args':{'value':{'@path':'title'}}}}}", "", 2, {0}},
        {"{'@call':'and','args':{'values':[{'@path':'late'},{'@call':'required','args':{'value':{'@path':'title'}}}]}}", "", 2, {0}},
        {"{'@call':'or','args':{'values':[{'@path':'late'},{'@call':'required','args':{'value':{'@path':'title'}}}]}}", "", 3, {0}},
        {"{'@call':'or','args':{'values':[{'@path':'late'},{'@call':'required','args':{'value':{'@path':'guest_count'}}}]}}", "", 2, {0}},
        {"{'@call':'juiGreater','args':{'a':{'@path':'guest_count'},'b':5}}", ",'guest_count':1", 3, {0}},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) CHECK_EQ_U64(test, sized_drawn(test, &cases[index]), cases[index].drawn);
}

CTEST_SUITE("screendoc_sized",
            {"a_count_is_never_below_the_drawn_words_and_close_to_them", t_a_count_is_never_below_the_drawn_words_and_close_to_them},
            {"a_value_that_is_not_known_takes_no_room", t_a_value_that_is_not_known_takes_no_room},
            {"of_a_choice_only_the_longest_counts", t_of_a_choice_only_the_longest_counts},
            {"a_part_that_is_not_shown_counts_itself_and_nothing_below", t_a_part_that_is_not_shown_counts_itself_and_nothing_below})
