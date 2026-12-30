#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/screendiff/screendiff.h"

enum { CHART_TEXT_BYTES = 4096, CHART_ROOM_BYTES = 262144, CHART_LIST_BYTES = 2048, CHART_WHY_BYTES = 4096 };

typedef struct chart_change {
    const char *from;
    const char *into;
    const char *told;
} chart_change;

static const char chart_before[] =
    "{\"name\":\"bar_share\",\"title\":\"Groups of the bar\",\"says\":\"What each group came to\",\"need\":[\"owner\"],"
    "\"sources\":[{\"name\":\"bar\",\"read\":\"money.night_bar\",\"arguments\":{\"night\":\"2027-01-16\"},\"rows\":1,"
    "\"words\":{\"name\":\"What was sold\",\"area\":\"the money\",\"calm\":\"Nothing is known.\"}}],"
    "\"document\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/bar/rows\",\"componentId\":\"night\"}},"
    "{\"id\":\"night\",\"component\":\"Column\",\"children\":[\"so_far\",\"sold\",\"share\",\"pie\"]},"
    "{\"id\":\"so_far\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"final\"},\"b\":false}},"
    "\"children\":[\"so_far_t\"]},"
    "{\"id\":\"so_far_t\",\"component\":\"Text\",\"text\":\"So far\"},"
    "{\"id\":\"sold\",\"component\":\"Column\",\"children\":[\"sold_t\"],"
    "\"juiShown\":{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"sold\"},\"b\":\"known\"}}},"
    "{\"id\":\"sold_t\",\"component\":\"Text\",\"text\":\"What is sold\"},"
    "{\"id\":\"share\",\"component\":\"BarChart\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\","
    "\"@accessibility\":{\"label\":\"Groups\"},\"rows\":{\"path\":\"groups\"},\"label\":{\"@path\":\"name\"},\"unknown\":\"not known\","
    "\"children\":[\"came\"]},"
    "{\"id\":\"came\",\"component\":\"Series\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\",\"label\":\"Amount\","
    "\"value\":{\"@path\":\"cents\"}},"
    "{\"id\":\"pie\",\"component\":\"PieChart\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\","
    "\"@accessibility\":{\"label\":\"Shares\"},\"rows\":{\"path\":\"products\"},\"label\":{\"@path\":\"name\"},\"unknown\":\"open\",\"unit\":\"pcs\","
    "\"value\":{\"@call\":\"juiDivide\",\"args\":{\"a\":{\"@path\":\"sold_milli\"},\"b\":1000}}}]}";

static char chart_after[CHART_TEXT_BYTES];
static char chart_list[CHART_LIST_BYTES];
static char chart_why[CHART_WHY_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char chart_room[CHART_ROOM_BYTES];
static screendiff chart_found;

static const char *chart_told(const chart_change *change) {
    core_str_t before = core_str_from_cstr(chart_before);
    clubd_screens_change made = {.name = core_str_from_cstr("bar_share"), .kind = SCREENBOOK_BLOCK};
    core_str_t head = {0};
    core_str_t tail = {0};
    core_buf_t out;
    core_buf_t why;
    core_arena_t arena;
    if (!core_str_split_once(before, core_str_from_cstr(change->from), &head, &tail)) return "not found in the document";
    CORE_BUF_START(&out, chart_after);
    CORE_BUF_START(&why, chart_why);
    CORE_ARENA_START(&arena, chart_room);
    core_buf_put_str(&out, head);
    core_buf_put_str(&out, core_str_from_cstr(change->into));
    core_buf_put_str(&out, tail);
    made.text = core_buf_str(&out);
    if (core_buf_overflow(&out)) return "no room";
    if (!clubd_screens_check(&made, &why)) return core_buf_cstr(&why);
    if (!screendiff_read(&(screendiff_ask){.before = before, .after = made.text}, &arena, &chart_found)) return "not read";
    CORE_BUF_START(&out, chart_list);
    screendiff_tell(&chart_found, &out);
    return core_buf_cstr(&out);
}

static void t_no_change_of_a_chart_is_silent(ctest_t *test) {
    static const chart_change changes[] = {
        {"\"label\":\"Groups\"", "\"label\":\"Kinds\"",
         "\n- The way it is drawn changed: 1 part is changed."},
        {"\"label\":\"Amount\"", "\"label\":\"Came to\"",
         "\n- The words \"Amount\" become \"Came to\"."},
        {"\"b\":1000", "\"b\":100",
         "\n- The way it is drawn changed: 1 part is changed."},
        {"\"rows\":{\"path\":\"groups\"},\"label\":{\"@path\":\"name\"},\"unknown\":\"not known\"",
         "\"rows\":{\"path\":\"groups\"},\"label\":{\"@path\":\"name\"},\"unknown\":\"none\"",
         "\n- The way it is drawn changed: 1 part is changed."},
        {"\"label\":\"Amount\"", "\"color\":\"blue\",\"label\":\"Amount\"",
         "\n- The way it is drawn changed: 1 part is changed."},
        {"\"share\",\"pie\"]", "\"pie\",\"share\"]",
         "\n- The way it is drawn changed: 1 part is changed."},
        {"\"share\",\"pie\"]},",
         "\"only\",\"pie\"]},{\"id\":\"only\",\"component\":\"Column\",\"children\":[\"share\"],\"juiShown\":{\"@call\":\"juiGreater\","
         "\"args\":{\"a\":{\"@path\":\"other_groups_cents\"},\"b\":0}}},",
         "\n- A part in \"Groups of the bar\" is shown only when \"other groups cents\" is more than 0 now. (only)"
         "\n- The way it is drawn changed: 1 part is new, 1 part is changed."},
        {"\"unit\":\"pcs\"", "\"unit\":\"units\"",
         "\n- The way it is drawn changed: 1 part is changed."},
        {"\"children\":[\"came\"]},",
         "\"children\":[\"came\",\"again\"]},{\"id\":\"again\",\"component\":\"Series\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\","
         "\"label\":\"Again\",\"value\":{\"@path\":\"cents\"}},",
         "\n- The way it is drawn changed: 1 part is new, 1 part is changed."},
    };
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) CHECK_EQ_STR(test, chart_told(&changes[index]), changes[index].told);
}

static void t_the_same_chart_is_no_change(ctest_t *test) {
    CHECK_EQ_STR(test, chart_told(&(chart_change){.from = "Groups of the bar", .into = "Groups of the bar"}), "\nNothing differs.");
}

CTEST_SUITE("clubd_screens_chart", {"no_change_of_a_chart_is_silent", t_no_change_of_a_chart_is_silent},
            {"the_same_chart_is_no_change", t_the_same_chart_is_no_change})
