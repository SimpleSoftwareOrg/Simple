#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/screendiff/screendiff.h"

enum { TOLD_TEXT_BYTES = SCREENBOOK_TEXT_BYTES * 2, TOLD_ROOM_BYTES = 1048576, TOLD_LIST_BYTES = 8192, TOLD_WHY_BYTES = 4096 };

typedef struct told_change {
    const char *from;
    const char *into;
} told_change;

static char told_texts[2][TOLD_TEXT_BYTES];
static char told_list[TOLD_LIST_BYTES];
static char told_why[TOLD_WHY_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char told_room[TOLD_ROOM_BYTES];
static screendiff told_found;

static core_str_t told_changed(core_str_t text, const told_change *changes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        core_str_t head = {0};
        core_str_t tail = {0};
        core_buf_t out;
        if (!core_str_split_once(text, core_str_from_cstr(changes[index].from), &head, &tail)) return (core_str_t){0};
        CORE_BUF_START(&out, told_texts[index % 2]);
        core_buf_put_str(&out, head);
        core_buf_put_str(&out, core_str_from_cstr(changes[index].into));
        core_buf_put_str(&out, tail);
        if (core_buf_overflow(&out)) return (core_str_t){0};
        text = core_buf_str(&out);
    }
    return text;
}

static const char *told_of(const screenbook_name *name, const told_change *changes, size_t count) {
    core_str_t text = {0};
    core_buf_t why;
    core_buf_t out;
    core_arena_t arena;
    CORE_BUF_START(&why, told_why);
    CORE_BUF_START(&out, told_list);
    CORE_ARENA_START(&arena, told_room);
    if (!clubd_screens_standard(name->kind, name->name, &text)) return "no such document";
    const clubd_screens_change change = {.name = name->name, .text = told_changed(text, changes, count), .kind = name->kind};
    const screendiff_ask ask = {.before = text, .after = change.text, .page = name->kind == SCREENBOOK_PAGE};
    if (change.text.len == 0) return "not found in the document";
    if (!clubd_screens_check(&change, &why)) return core_buf_cstr(&why);
    if (!screendiff_read(&ask, &arena, &told_found)) return "not read";
    screendiff_tell(&told_found, &out);
    return core_buf_cstr(&out);
}

static const char *told_block(const char *name, const told_change *changes, size_t count) {
    return told_of(&(screenbook_name){.name = core_str_from_cstr(name), .kind = SCREENBOOK_BLOCK}, changes, count);
}

static const char *told_page(const char *name, const told_change *change) {
    return told_of(&(screenbook_name){.name = core_str_from_cstr(name), .kind = SCREENBOOK_PAGE}, change, 1);
}

static void t_two_buttons_change_places_of_their_words(ctest_t *test) {
    static const told_change children[] = {
        {"\"child\":\"staff_line\"", "\"child\":\"@\""},
        {"\"child\":\"keys_line\"", "\"child\":\"staff_line\""},
        {"\"child\":\"@\"", "\"child\":\"keys_line\""}};
    static const told_change words[] = {
        {"Staff app: door and seating", "@"}, {"Keys for posting", "Staff app: door and seating"}, {"\"@\"", "\"Keys for posting\""}};
    static const char told[] = "\n- The button \"Staff app: door and seating\" is called \"Keys for posting\" now. It still leads to the page "
                               "\"staff\" outside."
                               "\n- The button \"Keys for posting\" is called \"Staff app: door and seating\" now. It still leads to the page "
                               "\"keys\" outside.";
    CHECK_EQ_STR(test, told_block("links", words, 3), told);
    CHECK_EQ_U64(test, told_found.weighty, 2);
    CHECK(test, core_str_starts_with(core_str_from_cstr(told_block("links", children, 3)), core_str_from_cstr(told)));
    CHECK_EQ_U64(test, told_found.weighty, 2);
}

static void t_a_condition_goes_with_its_part(ctest_t *test) {
    static const told_change without[] = {
        {"\"children\":[\"staff\",\"no_terminal\",\"no_till\"]", "\"children\":[\"staff_t\",\"no_terminal\",\"no_till\"]"},
        {"{\"id\":\"staff\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"or\",\"args\":{\"values\":[{\"@call\":\"required\",\"args\":{\"value\":"
         "{\"@path\":\"till_tip_cents\"}}},{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"terminal_tip_cents\"}}}]}},"
         "\"children\":[\"staff_t\"]},", ""}};
    CHECK_EQ_STR(test, told_block("night_tips", without, 2),
                 "\n- The condition of \"Not in the income.\" is gone.\n- The way it is drawn changed: 1 part is gone, 1 part is changed.");
    CHECK_EQ_U64(test, told_found.weighty, 1);
}

static void t_a_condition_is_put_around_a_button(ctest_t *test) {
    static const told_change around[] = {
        {"\"children\":[\"posts_row\"]}",
         "\"children\":[\"posts_only\"]},{\"id\":\"posts_only\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiGreater\","
         "\"args\":{\"a\":{\"@path\":\"posts_count\"},\"b\":50}},\"children\":[\"posts_row\"]}"}};
    static const char told[] = "\n- A button in \"Waits for you\" is shown only when \"posts count\" is more than 50 now. (posts_only)";
    CHECK(test, core_str_find(core_str_from_cstr(told_block("waits", around, 1)), core_str_from_cstr(told)) != CORE_NPOS);
    CHECK_EQ_U64(test, told_found.weighty, 2);
}

static void t_what_a_phone_leaves_out_is_told(ctest_t *test) {
    static const told_change button[] = {
        {"\"document\":[", "\"narrow\":[{\"id\":\"list\",\"component\":\"Column\",\"children\":[\"articles_list\"]}],\"document\":["}};
    static const told_change condition[] = {
        {"\"document\":[", "\"narrow\":[{\"id\":\"list\",\"component\":\"Column\",\"children\":[\"posts_row\",\"articles_list\"]}],\"document\":["}};
    CHECK_EQ_STR(test, told_block("waits", button, 1),
                 "\n- On a phone: A button in \"Waits for you\" is gone (it leads to the posts). (posts_row)\n"
                 "- On a phone: The way it is drawn changed: 1 part is changed.");
    CHECK_EQ_U64(test, told_found.weighty, 1);
    CHECK_EQ_STR(test, told_block("waits", condition, 1),
                 "\n- On a phone: The condition of a button in \"Waits for you\" is gone: it was shown only when \"posts count\" is more than 0. (posts_list)\n"
                 "- On a phone: The way it is drawn changed: 1 part is changed.");
    CHECK_EQ_U64(test, told_found.weighty, 1);
}

static const char told_document[] = "\"document\":[";
static const char told_kept[] = "\"@document\":[";
static const char told_waits_and[] = "\"juiShown\":{\"@call\":\"juiGreater\",\"args\":{\"a\":{\"@path\":\"posts_count\"},\"b\":0}},";
static const char told_posts_and[] = "{\"id\":\"posts_list\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiGreater\","
                                     "\"args\":{\"a\":{\"@path\":\"posts_count\"},\"b\":0}},\"children\":[\"posts_row\"]},";
static const char told_go_and[] = "{\"id\":\"posts_row\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"posts_line\","
                                  "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_posts\"}}}}},";
static const char told_go_posts[] = "{\"id\":\"posts_row\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"posts_line\","
                                    "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_posts\"}}}}}";
static const char told_go_articles[] = "{\"id\":\"posts_row\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"posts_line\","
                                       "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_articles\"}}}}}";
static const char told_phone_all[] = "\"narrow\":[{\"id\":\"list\",\"component\":\"Column\",\"juiRows\":true,\"children\":[\"posts_list\","
                                     "\"articles_list\"]},{\"id\":\"posts_list\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiGreater\","
                                     "\"args\":{\"a\":{\"@path\":\"posts_count\"},\"b\":0}},\"children\":[\"posts_row\"]},"
                                     "{\"id\":\"posts_row\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"posts_line\","
                                     "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_posts\"}}}}}],\"document\":[";
static const char told_phone_posts[] = "\"narrow\":[{\"id\":\"posts_list\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiGreater\","
                                       "\"args\":{\"a\":{\"@path\":\"posts_count\"},\"b\":0}},\"children\":[\"posts_row\"]}],\"document\":[";
static const char told_phone_go[] = "\"narrow\":[{\"id\":\"posts_row\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"posts_line\","
                                    "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_posts\"}}}}}],\"document\":[";

static void t_what_a_phone_keeps_is_told(ctest_t *test) {
    static const told_change button[] = {
        {told_document, told_kept}, {told_posts_and, ""}, {told_go_and, ""},
        {"\"children\":[\"posts_list\",\"articles_list\"]", "\"children\":[\"posts_line\",\"articles_list\"]"},
        {told_kept, told_phone_all}};
    CHECK_EQ_STR(test, told_block("waits", button, 5),
                 "\n- The condition of a button in \"Waits for you\" is gone: it was shown only when \"posts count\" is more than 0. (posts_list)"
                 "\n- A button in \"Waits for you\" is no longer there (it leads to the posts). (posts_row)"
                 "\n- On a phone: The condition of a button in \"Waits for you\" stays as it was: it is shown only when \"posts count\" is more than "
                 "0. (posts_list)"
                 "\n- On a phone: A button in \"Waits for you\" stays as it was (it leads to the posts). (posts_row)"
                 "\n- The way it is drawn changed: 2 parts are gone, 1 part is changed.");
    CHECK_EQ_U64(test, told_found.weighty, 4);
}

static void t_a_condition_that_a_phone_keeps_is_told(ctest_t *test) {
    static const told_change condition[] = {{told_document, told_kept}, {told_waits_and, ""}, {told_kept, told_phone_posts}};
    CHECK_EQ_STR(test, told_block("waits", condition, 3),
                 "\n- The condition of a button in \"Waits for you\" is gone: it was shown only when \"posts count\" is more than 0. (posts_list)"
                 "\n- On a phone: The condition of a button in \"Waits for you\" stays as it was: it is shown only when \"posts count\" is more than "
                 "0. (posts_list)");
    CHECK_EQ_U64(test, told_found.weighty, 2);
}

static void t_where_a_button_leads_on_a_phone_is_told(ctest_t *test) {
    static const told_change deed[] = {{told_document, told_kept}, {told_go_posts, told_go_articles}, {told_kept, told_phone_go}};
    CHECK_EQ_STR(test, told_block("waits", deed, 3),
                 "\n- A button in \"Waits for you\" leads to the articles now, before: leads to the posts. (posts_row)"
                 "\n- On a phone: A button in \"Waits for you\" stays as it was (it leads to the posts). (posts_row)");
    CHECK_EQ_U64(test, told_found.weighty, 2);
}

static void t_words_from_the_data_leave_a_button(ctest_t *test) {
    static const told_change without[] = {
        {"\"document\":[", "\"narrow\":[{\"id\":\"article_words\",\"component\":\"Column\",\"weight\":1,\"children\":[\"article_title\"]}],\"document\":["}};
    CHECK_EQ_STR(test, told_block("articles", without, 1),
                 "\n- On a phone: Words made from the data no longer stand in a button in \"Articles\". (article)\n"
                 "- On a phone: The way it is drawn changed: 1 part is changed.");
    CHECK_EQ_U64(test, told_found.weighty, 1);
}

static void t_both_branches_of_a_choice_are_told(ctest_t *test) {
    static const told_change both[] = {{"\"then\":\"Costs and what is left\"", "\"then\":\"Costs and the rest\""},
                                       {"\"else\":\"Costs so far\"", "\"else\":\"Costs until now\""}};
    CHECK_EQ_STR(test, told_block("night_money", both, 2),
                 "\n- Words made from the data changed: \"what is left\" becomes \"the rest\".\n"
                 "- Words made from the data changed: \"so far\" becomes \"until now\".");
}

static void t_words_of_joined_lists_are_told(ctest_t *test) {
    static const told_change calm[] = {{"\"calm\":\"You have read everything you must read.\"", "\"calm\":\"x\\n- Nothing else differs.\\u202e\""}};
    CHECK_EQ_STR(test, told_block("waits", calm, 1),
                 "\n- When there is nothing, it says \"x - Nothing else differs.\", before \"You have read everything you must read.\".");
    CHECK_EQ_U64(test, told_found.weighty, 0);
}

static void t_words_of_a_page_stay_in_their_line(ctest_t *test) {
    static const told_change says = {"\"says\":\"Your coming nights and times\"", "\"says\":\"x\\n- Nothing else differs.\\nDone\""};
    static const told_change title = {"\"title\":\"My shifts\"", "\"title\":\"My\\n- Nothing else differs.\""};
    static const told_change entry = {"\"block\":\"my_shifts\",", "\"block\":\"my_shifts\",\"title\":\"My\\n- Nothing else differs.\","};
    CHECK_EQ_STR(test, told_page("shifts", &says), "\n- The list of pages says \"x - Nothing else differs. Done\", before \"Your coming nights and times\".");
    CHECK_EQ_STR(test, told_page("shifts", &title), "\n- The page is called \"My - Nothing else differs.\", before \"My shifts\".");
    CHECK(test, core_str_find(core_str_from_cstr(told_page("shifts", &entry)), core_str_from_cstr("\"My - Nothing else differs.\"")) != CORE_NPOS);
}

CTEST_SUITE("clubd_screens_told", {"two_buttons_change_places_of_their_words", t_two_buttons_change_places_of_their_words},
            {"a_condition_goes_with_its_part", t_a_condition_goes_with_its_part},
            {"a_condition_is_put_around_a_button", t_a_condition_is_put_around_a_button},
            {"what_a_phone_leaves_out_is_told", t_what_a_phone_leaves_out_is_told},
            {"what_a_phone_keeps_is_told", t_what_a_phone_keeps_is_told},
            {"a_condition_that_a_phone_keeps_is_told", t_a_condition_that_a_phone_keeps_is_told},
            {"where_a_button_leads_on_a_phone_is_told", t_where_a_button_leads_on_a_phone_is_told},
            {"words_from_the_data_leave_a_button", t_words_from_the_data_leave_a_button},
            {"both_branches_of_a_choice_are_told", t_both_branches_of_a_choice_are_told},
            {"words_of_joined_lists_are_told", t_words_of_joined_lists_are_told},
            {"words_of_a_page_stay_in_their_line", t_words_of_a_page_stay_in_their_line})
