#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/pageaddress/pageaddress.h"
#include "lib/view/pageblocks/pageblocks.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/money/money/view_money/view_money_night_sheet.h"

enum { ALL_ARENA_BYTES = 4194304, ALL_LINES_BYTES = 1024, ALL_PATHS = 256, ALL_PATH_BYTES = 64, ALL_DEEP = 12, ALL_TARGET_BYTES = 128, ALL_LOOKS = 9 };

typedef struct all_page {
    const char *address;
    const char *columns;
} all_page;

static const char ALL_VIEWED[] = "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n"
                                 "PAGE_NOTE=Owner Example runs this\n"
                                 "PAGE_LINKS=keys=https://keys.example.org;staff:everyone=https://staff.example.org;"
                                 "shift_sheet=https://sheet.example.org;site=https://www.example.org\n";
static const char *const ALL_NEVER[] = {"Owner Example", "Bar Example", "Door Example", "Coat Example", "caller0", "page01", "@example.org",
                                        "\"confirm\":\"tell\"", "\"to_confirm\":true", "\"position_name\":\"", "\"my_position\":\"",
                                        "runs this", "//keys.", "//staff.", "//sheet."};
static char all_paths[ALL_PATHS][ALL_PATH_BYTES];
static uint32_t all_path_count;
static uint32_t all_numbers[2];
static char all_joined[ALL_PATHS * ALL_PATH_BYTES];

static void all_admit(void) {
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
}

static uint16_t all_get(const char *address, const char *token) {
    char target[ALL_TARGET_BYTES];
    (void)snprintf(target, sizeof target, "/look?at=%s&wide=412&line=38", address);
    clubd_kit_sim.client_count = 0;
    return page_kit_get(target, token);
}

static void all_note(const char *path) {
    for (uint32_t index = 0; index < all_path_count; index++) {
        if (strcmp(all_paths[index], path) == 0) return;
    }
    if (all_path_count < ALL_PATHS) (void)snprintf(all_paths[all_path_count++], ALL_PATH_BYTES, "%s", path);
}

static void all_step(const json_value_t *value, size_t index, const char *path, char next[ALL_PATH_BYTES]) {
    bool list = json_type(value) == JSON_ARRAY;
    core_str_t key = list ? core_str_from_cstr("") : json_key_at(value, index);
    (void)snprintf(next, ALL_PATH_BYTES, "%s%s%.*s", path, list || path[0] == '\0' ? "" : ".", (int)key.len, key.ptr);
}

static void all_walk(const json_value_t *value, const char *path, uint32_t deep) {
    if (value == NULL || deep > ALL_DEEP) return;
    if (json_type(value) != JSON_ARRAY && json_type(value) != JSON_OBJECT) {
        all_note(path);
        return;
    }
    for (size_t index = 0; index < json_len(value); index++) {
        char next[ALL_PATH_BYTES];
        all_step(value, index, path, next);
        all_walk(json_at(value, index), next, deep + 1);
    }
}

static const char *all_columns(void) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[ALL_ARENA_BYTES];
    core_str_t rest = core_str_from_cstr(page_kit_reply);
    core_str_t line = {0};
    core_arena_t arena;
    json_limits_t limits = json_limits_default();
    all_path_count = 0;
    all_joined[0] = '\0';
    if (!core_arena_init(&arena, bytes, sizeof bytes)) return "no room";
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        const json_value_t *root = NULL;
        if (json_parse(&arena, line, &limits, (json_output_t){&root, NULL}) != JSON_OK) return "no lines";
        all_walk(json_obj_get(json_obj_get(root, core_str_from_cstr("createSurface")), core_str_from_cstr("dataModel")), "", 0);
    }
    for (uint32_t index = 0; index < all_path_count; index++) {
        (void)strncat(strncat(all_joined, index == 0 ? "" : " ", 2), all_paths[index], ALL_PATH_BYTES);
    }
    return all_joined;
}

static bool all_only_looks(void) {
    static const char event[] = "\"event\":{\"name\":\"";
    uint32_t count = 0;
    for (const char *found = strstr(page_kit_reply, event); found != NULL; found = strstr(found + 1, event)) {
        if (found[sizeof event - 1u] != '_') return false;
        count++;
    }
    return count > 0;
}

static void all_same(ctest_t *test, const char *seen, const char *wanted) {
    size_t same = 0;
    while (seen[same] != '\0' && seen[same] == wanted[same]) same++;
    CHECK_EQ_STR(test, seen + same, wanted + same);
}

static void all_see(ctest_t *test, const all_page *page) {
    CHECK_EQ_U64(test, all_get(page->address, "service_reader"), 200);
    all_same(test, all_columns(), page->columns);
    CHECK(test, all_only_looks() && !page_kit_says("Not for this login"));
    CHECK(test, page_kit_says("Signed in as Viewer, look only") == (strcmp(page->address, "/menu") == 0));
    CHECK(test, !page_kit_says("There is no such page"));
    CHECK(test, posts_kit_only_looks() && !posts_kit_asks_openly("Give me") && !posts_kit_asks_openly("you need"));
    for (size_t index = 0; index < sizeof ALL_NEVER / sizeof ALL_NEVER[0]; index++) {
        CHECK_EQ_STR(test, page_kit_says(ALL_NEVER[index]) ? ALL_NEVER[index] : "", "");
    }
}

static const all_page all_day[] = {{"/",
     "_.title _.as_of _.again page.today page.now nav.route b1.night.rows.id b1.night.rows.night_day b1.night.rows.events_count "
     "b1.night.rows.left_out_count b1.night.rows.next_title b1.night.rows.next_day b1.night.rows.next_other_year b1.night.rows.next_in_days_count "
     "b1.night.rows.lead.id b1.night.rows.lead.what b1.night.rows.lead.title "
     "b1.night.rows.lead.start_at b1.night.rows.lead.end_at b1.night.rows.lead.night_day b1.night.rows.lead.other_year "
     "b1.night.rows.lead.to_night b1.night.rows.lead.from_before b1.night.rows.lead.begun b1.night.rows.lead.wait_hours_count "
     "b1.night.rows.lead.wait_minutes_count b1.night.rows.lead.my_state b1.night.rows.lead.more_count "
     "b1.night.rows.lead.over_count b1.night.rows.lead.wait_days_count b1.night.rows.lead.cancelled_title "
     "b1.night.rows.lead.my_position b1.night.rows.lead.my_position_number b1.night.rows.lead.my_start_at "
     "b1.night.rows.lead.my_end_at b1.night.rows.lead.my_event_title b1.night.rows.events.id b1.night.rows.events.title "
     "b1.night.rows.events.start_at b1.night.rows.events.end_at b1.night.rows.events.state b1.night.rows.events.what "
     "b1.night.rows.events.leads b1.night.rows.events.line_up b1.night.rows.events.line_up_more_count b1.night.rows.events.about "
     "b1.night.rows.events.dress b10.waits.none.text b9._title b9.shifts.none.text"}, {"/nights",
     "_.title _.as_of _.again page.today page.now nav.route b8.month.rows.id b8.month.rows.coming b8.month.rows.coming_cut "
     "b8.month.rows.today_day b8.month.rows.chosen_day b8.month.rows.past b8.month.rows.due b8.month.rows.entries.id "
     "b8.month.rows.entries.title b8.month.rows.entries.day b8.month.rows.entries.at b8.month.rows.entries.state "
     "b8.month.rows.entries.due b8.month.rows.entries.to b7._title b7.nights.none.text"}, {"/night/2027-01-16",
     "_.title _.earlier_to _.earlier _.earlier_said _.later_to _.later _.later_said _.as_of _.again page.today page.now nav.route b2.night.rows.id "
     "b2.night.rows.night_day b2.night.rows.events_count b2.night.rows.left_out_count b2.night.rows.next_title b2.night.rows.next_day "
     "b2.night.rows.next_other_year b2.night.rows.next_in_days_count b2.night.rows.events.id "
     "b2.night.rows.events.title b2.night.rows.events.start_at b2.night.rows.events.end_at b2.night.rows.events.state "
     "b2.night.rows.events.what b2.night.rows.events.first b2.night.rows.events.night_day b2.night.rows.events.other_year "
     "b2.night.rows.events.line_up b2.night.rows.events.line_up_more_count b2.night.rows.events.about b2.night.rows.events.dress "
     "b41._title b41.money.none.text"}, {"/shifts",
     "_.title _.as_of _.again page.today page.now nav.route b3.shifts.none.text"}, {"/menu",
     "_.title _.who _.as_of _.again page.today page.now nav.route b5._title"}};
static const all_page all_bar[] = {
    {"/bar",
     "_.title _.as_of _.again page.today page.now nav.route b24._title b24._lead.text b24._tone b24.groups.none.text b24.changes.rows.id "
     "b24.changes.rows.to_product b24.changes.rows.name b24.changes.rows.kind b24.changes.rows.state b24.changes.rows.in_till "
     "b24.changes.rows.group_asked b24.changes.rows.new_price_cents b24.changes.rows.old_name b24.changes.rows.old_group "
     "b24.changes.rows.old_group_number b24.changes.rows.old_groups_count b24.changes.rows.old_price_cents b24.changes.rows.till_words "
     "b24.changes.rows.till_words_cut b24.changes.rows.server_words "
     "b24.changes.rows.new_name b24.changes.rows.new_group b24.changes.rows.new_group_number b24.changes.rows.new_sale b21._title "
     "b21.groups.rows.id b21.groups.rows.to_group b21.groups.rows.name b21.groups.rows.on_sale_count b21.groups.rows.waits"},
    {"/bar/group/10",
     "_.title _.as_of _.again page.today page.now nav.route b22.group.rows.waits b22.drinks.rows.id b22.drinks.rows.to_product "
     "b22.drinks.rows.name b22.drinks.rows.price_cents b22.drinks.rows.sale b22.drinks.rows.waits"},
    {"/bar/101",
     "_.title _.as_of _.again page.today page.now nav.route b23.drink.rows.price_cents b23.drink.rows.sale b23.drink.rows.waits "
     "b23.recipe.rows.id b23.recipe.rows.stock b23.recipe.rows.recipe b23.recipe.rows.size_milli b23.recipe.rows.unit "
     "b23.recipe.rows.used_by_count b23.recipe.rows.more_users_count b23.recipe.rows.parts.id b23.recipe.rows.parts.to_product "
     "b23.recipe.rows.parts.role b23.recipe.rows.parts.name b23.recipe.rows.parts.amount_milli b23.recipe.rows.parts.unit"},
    {"/bar/501",
     "_.title _.as_of _.again page.today page.now nav.route b23.drink.rows.sale b23.drink.rows.waits b23.drink.rows.price_cents "
     "b23.recipe.rows.id b23.recipe.rows.stock b23.recipe.rows.recipe b23.recipe.rows.size_milli b23.recipe.rows.unit "
     "b23.recipe.rows.used_by_count b23.recipe.rows.more_users_count b23.recipe.rows.parts.id b23.recipe.rows.parts.to_product "
     "b23.recipe.rows.parts.role b23.recipe.rows.parts.name b23.recipe.rows.parts.amount_milli b23.recipe.rows.parts.unit"},
    {"/bar/999",
     "_.title _.as_of _.again page.today page.now nav.route b23.drink.none.text b23.recipe.none.text"},
    {"/knowhow",
     "_.title _.as_of _.again page.today page.now nav.route b26.unread.none.text b25._title b25.articles.rows.id b25.articles.rows.to_article "
     "b25.articles.rows.title b25.articles.rows.changed_day b25.articles.rows.owners_only b25.articles.rows.other_year b25.articles.rows.tags "
     "b25.articles.rows.more_tags"}};
static const char all_article_columns[] =
    "_.title _.as_of _.again page.today page.now nav.route b27.article.rows.id b27.article.rows.version_number b27.article.rows.owners_only "
    "b27.article.rows.article_number b27.article.rows.say_title b27.article.rows.archived b27.article.rows.for_everyone b27.article.rows.for_you "
    "b27.article.rows.for_bar b27.article.rows.for_door b27.article.rows.for_positions b27.article.rows.changed_since b27.article.rows.confirm "
    "b27.article.rows.tags b27.article.rows.more_tags b27.article.rows.to_confirm b27.article.rows.tap b27.article.rows.thing b27.article.rows.seen "
    "b27.article.rows.to_next b27.article.rows.to_start b27.article.rows.text.words";
static const all_page all_posts[] = {{"/posts",
     "_.title _.as_of _.again page.today page.now nav.route b81._title b81._lead.text b81._tone b81.posts.rows.id "
     "b81.posts.rows.to_post b81.posts.rows.name_short b81.posts.rows.event b81.posts.rows.night_day b81.posts.rows.other_year "
     "b81.posts.rows.channel b81.posts.rows.many_channels b81.posts.rows.state b81.posts.rows.unsaid b81.posts.rows.way_out "
     "b81.posts.rows.said b81.posts.rows.pause_ends_at b81.posts.more.id b81.posts.more.words b81.posts.more.next.id "
     "b81.posts.more.next.list b81.posts.more.next.after b81.posts.more.next.words b84._title b84._count b84.posts.rows.id "
     "b84.posts.rows.to_post b84.posts.rows.name_short b84.posts.rows.event b84.posts.rows.night_day b84.posts.rows.other_year "
     "b84.posts.rows.channel b84.posts.rows.many_channels b84.posts.rows.said b84.posts.rows.unsaid b82._title b82.posts.rows.id "
     "b82.posts.rows.to_post b82.posts.rows.name_short b82.posts.rows.event b82.posts.rows.night_day b82.posts.rows.other_year "
     "b82.posts.rows.channel b82.posts.rows.many_channels b82.posts.rows.leaves_at b82.posts.rows.leaves_other_year "
     "b82.posts.rows.way_out b82.posts.rows.state b82.posts.rows.pause_ends_at"}, {"",
     "_.title _.as_of _.again page.today page.now nav.route b83.post.rows.id b83.post.rows.event b83.post.rows.channel "
     "b83.post.rows.state b83.post.rows.test b83.post.rows.unsaid b83.post.rows.way_out b83.post.rows.service "
     "b83.post.rows.service_in_name b83.post.rows.step b83.post.rows.lacks b83.post.rows.call_by b83.post.rows.call_name "
     "b83.post.rows.call_channel b83.post.rows.event_at b83.post.rows.starts_other_year b83.post.rows.text b83.post.rows.leaves_at "
     "b83.post.rows.leaves_other_year b83.post.rows.said b83.post.rows.pause_ends_at b83.post.rows.says b83.post.rows.says_unsaid "
     "b83.post.rows.left_there b83.post.rows.leaves b83.post.rows.leaves_said b83.post.rows.step_said b83.post.rows.call_day "
     "b83.post.rows.starts_at b83.post.rows.ends_at b83.post.rows.ends_other_year b83.post.rows.button b83.post.rows.notes.id "
     "b83.post.rows.notes.text b83.post.rows.notes.unsaid b85.yes.rows.id b85.yes.rows.yes b85.yes.rows.person b85.yes.rows.person_gone "
     "b85.yes.rows.yes_at b85.yes.rows.other_year b85.yes.rows.why"}, {"",
     "_.title _.as_of _.again page.today page.now nav.route b83.post.rows.id b83.post.rows.event b83.post.rows.channel "
     "b83.post.rows.state b83.post.rows.leaves_at b83.post.rows.leaves_other_year b83.post.rows.test b83.post.rows.way_out "
     "b83.post.rows.service b83.post.rows.service_in_name b83.post.rows.leaves b83.post.rows.call_by b83.post.rows.call_name "
     "b83.post.rows.call_channel b83.post.rows.event_at b83.post.rows.starts_other_year b83.post.rows.text b83.post.rows.said "
     "b83.post.rows.unsaid b83.post.rows.pause_ends_at b83.post.rows.says b83.post.rows.says_unsaid b83.post.rows.left_there "
     "b83.post.rows.leaves_said b83.post.rows.step b83.post.rows.step_said b83.post.rows.lacks b83.post.rows.call_day "
     "b83.post.rows.starts_at b83.post.rows.ends_at b83.post.rows.ends_other_year b83.post.rows.button b83.post.rows.notes.id "
     "b83.post.rows.notes.text b83.post.rows.notes.unsaid b85.yes.rows.id b85.yes.rows.yes b85.yes.rows.yes_at b85.yes.rows.other_year "
     "b85.yes.rows.person b85.yes.rows.person_gone b85.yes.rows.why"}};

static void t_the_days_with_exactly_these_columns(ctest_t *test) {
    CHECK(test, page_kit_start(ALL_VIEWED) && page_kit_club());
    all_admit();
    for (size_t index = 0; index < sizeof all_day / sizeof all_day[0]; index++) all_see(test, &all_day[index]);
    CHECK_EQ_U64(test, all_get("/menu", "service_reader"), 200);
    CHECK(test, page_kit_says("https://www.example.org"));
}

static const all_page all_earned = {"/night/2027-01-13",
     "_.title _.later_to _.later _.later_said _.as_of _.again page.today page.now nav.route "
     "b2.night.rows.id b2.night.rows.night_day b2.night.rows.events_count b2.night.rows.next_title "
     "b2.night.rows.next_day b2.night.rows.next_in_days_count b2.night.rows.next_other_year b2.night.rows.left_out_count b41._title "
     "b41.money.rows.source b41.money.rows.final b41.money.rows.begun b41.money.rows.over b41.money.rows.end_day "
     "b41.money.rows.bar_cents b41.money.rows.door_cents b41.money.rows.other_cents b41.money.rows.terminal_final b41.money.rows.open_count "
     "b41.money.rows.open_paid_cents b41.money.rows.refused_count b41.money.rows.costs_here b41.money.rows.cash_cents b41.money.rows.card_cents "
     "b41.money.rows.other_paid_cents b41.money.rows.till_tip_cents b41.money.rows.terminal_tip_cents"};

static bool all_says_no_pay(void) {
    static const char *const pay[] = {"123.45", "12345", "234.56", "23456"};
    for (size_t place = 0; place < sizeof pay / sizeof pay[0]; place++) {
        if (page_kit_says(pay[place])) return false;
    }
    return true;
}

static void all_look_for_pay(ctest_t *test, const char *address) {
    CHECK_EQ_U64(test, all_get(address, "service_reader"), 200);
    CHECK(test, all_says_no_pay());
}

static void all_earn(ctest_t *test) {
    CHECK(test, keys_kit_call("caller01", "shifts", "\"action\":\"set_position\",\"name\":\"Bar\",\"pay_cents\":12345"));
    CHECK(test, keys_kit_call("caller01", "shifts", "\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000001\","
                                                    "\"position\":\"Door\",\"person\":3,\"pay_cents\":23456"));
    CHECK(test, keys_kit_call("caller01", "money", "\"action\":\"set_income\",\"date\":\"2027-01-13\",\"bar\":700,\"door\":280"));
}

static void t_the_income_is_told_and_the_pay_is_nowhere_in_the_answers(ctest_t *test) {
    CHECK(test, page_kit_start(ALL_VIEWED) && page_kit_club());
    all_earn(test);
    all_admit();
    all_see(test, &all_earned);
    CHECK(test, page_kit_says("\"bar_cents\":70000,\"door_cents\":28000,\"other_cents\":0,"));
    all_look_for_pay(test, all_earned.address);
    all_look_for_pay(test, "/night/2027-01-15");
    for (size_t index = 0; index < sizeof all_day / sizeof all_day[0]; index++) all_look_for_pay(test, all_day[index].address);
}

static bool all_article(uint32_t place, const char *arguments, const char *after) {
    char words[ALL_TARGET_BYTES];
    if (!keys_kit_call("caller01", "knowhow", arguments)) return false;
    const knowhow_book *book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count != place + 1) return false;
    all_numbers[place] = book->articles[place].article;
    (void)snprintf(words, sizeof words, "\"action\":\"require\",\"everyone\":true,\"article\":%u", all_numbers[place]);
    return after == NULL || keys_kit_call("caller01", "knowhow", words);
}

static bool all_shelf(void) {
    return all_article(0, "\"action\":\"create\",\"title\":\"Closing the bar\",\"body\":\"Wipe the counter.\"", "asked") &&
           all_article(1, "\"action\":\"create\",\"title\":\"The safe\",\"body\":\"Behind the mirror.\",\"access\":\"owners\"", NULL) &&
           keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":1234");
}

static void all_see_article(ctest_t *test, uint32_t place, const char *words) {
    static char address[ALL_TARGET_BYTES];
    (void)snprintf(address, sizeof address, "/knowhow/%u", all_numbers[place]);
    all_see(test, &(all_page){.address = address, .columns = all_article_columns});
    CHECK(test, page_kit_says(words));
}

static void t_the_bar_and_the_know_how_with_exactly_these_columns(ctest_t *test) {
    CHECK(test, till_kit_club(ALL_VIEWED) && all_shelf());
    all_admit();
    for (size_t index = 0; index < sizeof all_bar / sizeof all_bar[0]; index++) all_see(test, &all_bar[index]);
    all_see_article(test, 0, "Wipe the counter.");
    all_see_article(test, 1, "Behind the mirror.");
}

static void t_the_posts_with_exactly_these_columns(ctest_t *test) {
    static char lines[ALL_LINES_BYTES];
    static char link[ALL_TARGET_BYTES];
    (void)snprintf(lines, sizeof lines, "%s%s", ALL_VIEWED, keys_kit_lines);
    CHECK(test, posts_kit_club(lines));
    all_admit();
    all_see(test, &all_posts[0]);
    (void)snprintf(link, sizeof link, "/posts/%s", posts_kit_numbers[POSTS_KIT_WAITING]);
    all_see(test, &(all_page){.address = link, .columns = all_posts[1].columns});
    (void)snprintf(link, sizeof link, "/posts/%s", posts_kit_numbers[POSTS_KIT_PLANNED]);
    all_see(test, &(all_page){.address = link, .columns = all_posts[2].columns});
}

static bool all_run(uint32_t looks, page_kit_record *record) {
    if (!page_kit_start(ALL_VIEWED) || !page_kit_club()) return false;
    all_admit();
    for (uint32_t look = 0; look < ALL_LOOKS; look++) {
        char target[ALL_TARGET_BYTES];
        (void)snprintf(target, sizeof target, "/look?at=%s&wide=412&line=38", all_day[look % (sizeof all_day / sizeof all_day[0])].address);
        clubd_kit_sim.client_count = 0;
        if (look < looks && page_kit_ask(target, "service_reader") == 0) return false;
        if (!page_kit_wait() || (look < looks && page_kit_status(1) != 200)) return false;
    }
    return page_kit_stop(record);
}

static void t_its_looks_leave_no_event_and_no_state(ctest_t *test) {
    static page_kit_record without;
    static page_kit_record with;
    CHECK(test, all_run(0, &without) && all_run(ALL_LOOKS, &with));
    CHECK(test, without.next_seq[0] > 1 && without.log_bytes > 0 && without.state_count > 20);
    CHECK_EQ_MEM(test, with.next_seq, sizeof with.next_seq, without.next_seq, sizeof without.next_seq);
    CHECK_EQ_MEM(test, with.log, sizeof with.log, without.log, sizeof without.log);
    CHECK_EQ_MEM(test, with.states, sizeof with.states, without.states, sizeof without.states);
}

static const char *all_columns_of(const rows_table *table) {
    core_buf_t text;
    if (!core_buf_init(&text, all_joined, sizeof all_joined)) return "no room";
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        core_buf_put_str(&text, core_str_from_cstr(index > 0 ? " " : ""));
        core_buf_put_str(&text, core_str_from_cstr(column->name));
        core_buf_put_str(&text, core_str_from_cstr(column->class == ROWS_CLASS_PAY ? ":pay" : column->class == ROWS_CLASS_MONEY ? ":money" : ":open"));
    }
    return core_buf_cstr(&text);
}

static void t_the_money_of_a_night_names_what_the_login_may_not_read(ctest_t *test) {
    CHECK_EQ_STR(test, all_columns_of(&view_money_sheet_night_table),
                 "id:money night_day:money source:money final:money begun:money over:money end_day:money bar_cents:money door_cents:money "
                 "other_cents:money cash_cents:money card_cents:money other_paid_cents:money till_tip_cents:money terminal_tip_cents:money "
                 "terminal_final:money open_count:money open_paid_cents:money refused_count:money costs_here:money to_costs:money to_sold:money");
}

static void t_what_no_page_shows_yet_stays_closed(ctest_t *test) {
    static const char *const closed[] = {"/guests", "/cases", "/cases/12", "/inbox", "/money", "/night/2027-13-45"};
    CHECK(test, page_kit_start(ALL_VIEWED) && page_kit_club());
    all_admit();
    for (size_t index = 0; index < sizeof closed / sizeof closed[0]; index++) {
        CHECK_EQ_U64(test, all_get(closed[index], "service_reader"), 200);
        CHECK(test, page_kit_says("There is no such page for you.") && !page_kit_says("Masks and Mirrors"));
    }
}

static bool all_open(const char *name) {
    static const char *const open[] = {"tonight", "nights", "night", "shifts", "bar", "group", "product", "knowhow", "article", "posts", "post", "menu"};
    for (size_t index = 0; index < sizeof open / sizeof open[0]; index++) {
        if (strcmp(open[index], name) == 0) return true;
    }
    return false;
}

static const all_page all_drawn[] = {
    {"/",
     "tonight: id night_day events_count left_out_count next_title next_day next_other_year next_in_days_count id why title id "
     "what title night_day other_year start_at end_at to_night from_before begun wait_hours_count wait_minutes_count "
     "wait_days_count more_count over_count cancelled_title my_state my_position my_position_number my_start_at my_end_at "
     "my_event_title id title id title what start_at end_at state leads line_up line_up_more_count about dress id name "
     "number_count price_cents for_two id position_name position_number start_at end_at state leads overlap overlap_title "
     "overlap_start_at overlap_end_at; waits: id posts_count articles_count articles_more to_posts to_articles; next_shift: state "
     "overlap event_title position_name position_number night_day start_at end_at near from_before overlap_title overlap_start_at "
     "overlap_end_at to_night; "},
    {"/nights",
     "month: id coming coming_cut due today_day chosen_day past id title day at state due to "
     "id title day at state due to; earlier_nights: id title_short night_day other_year start_at to_night; "},
    {"/night/2027-01-16",
     "night_plan: id night_day events_count left_out_count next_title next_day next_other_year next_in_days_count id why title id id id "
     "title what night_day other_year start_at end_at state first line_up line_up_more_count about dress id name number_count "
     "price_cents for_two id position_name position_number start_at end_at state overlap overlap_title overlap_start_at "
     "overlap_end_at; "
     "night_money: source final begun over end_day bar_cents door_cents other_cents cash_cents card_cents other_paid_cents "
     "till_tip_cents terminal_tip_cents terminal_final open_count open_paid_cents refused_count costs_here to_costs to_sold; "},
    {"/shifts",
     "my_shifts: id state overlap event_title position_name position_number night_day start_at end_at near from_before overlap_title "
     "overlap_start_at overlap_end_at leads to_night; "},
    {"/bar",
     "till_changes: id to_group name kind state till_words till_words_cut server_words new_name old_name in_till: id to_product name kind state "
     "till_words till_words_cut server_words in_till new_name "
     "old_name group_asked new_group new_group_number old_group old_group_number old_groups_count new_price_cents old_price_cents new_sale; "
     "categories: id to_group name on_sale_count waits; "},
    {"/bar/group/10",
     "products: waits: id to_product name price_cents sale waits; "},
    {"/bar/101",
     "product: price_cents sale waits: id stock recipe size_milli unit used_by_count more_users_count id to_product role name amount_milli unit "
     "id role name article_code product_number amount_milli unit; "},
    {"/knowhow",
     "must_read: id to_article title tags more_tags changed_day owners_only other_year to_read_count; articles: id to_article title tags more_tags "
     "changed_day "
     "owners_only other_year; "},
    {"/knowhow/1",
     "article: id tags more_tags version_number owners_only article_number say_title archived for_everyone for_you for_bar for_door for_positions "
     "changed_since confirm to_confirm tap thing seen to_next to_start words id to_article title; "},
    {"/posts",
     "posts_waiting: id to_post name_short event night_day other_year channel many_channels state said unsaid way_out "
     "pause_ends_at id what; posts_not_sent: id to_post name_short event night_day other_year channel many_channels said "
     "unsaid id what; posts_planned: id to_post name_short event night_day other_year channel many_channels state leaves_at "
     "leaves_other_year way_out pause_ends_at id what; "},
    {"/posts/10000000000000000000000000000001",
     "post: id event channel state leaves_at leaves_other_year test said unsaid way_out pause_ends_at id what service "
     "service_in_name says says_unsaid left_there leaves leaves_said step step_said lacks call_by call_name call_day "
     "call_channel starts_at starts_other_year ends_at ends_other_year event_at button text id name place_number price_cents for_two id "
     "name id channel state since_at other_year says unsaid id what id text unsaid id text more_count id what; "
     "post_approval: id yes person person_gone yes_at other_year why; "},
    {"/menu",
     ""}};

static void all_put_drawn(core_buf_t *out, const pageblocks_bound *bound, const pageblocks_bound *narrow) {
    core_buf_put_str(out, core_str_from_cstr(bound->part->drawn->name));
    for (uint32_t place = 0; place < pageblocks_shown(bound->part); place++) {
        const rows_table *table = pageblocks_table(bound, place);
        core_buf_put_char(out, ':');
        for (uint32_t index = 0; index < table->column_count; index++) {
            uint64_t shown = bound->sources[place].columns[index / 64U] | narrow->sources[place].columns[index / 64U];
            if ((shown >> (index % 64U) & 1U) == 0U) continue;
            core_buf_put_char(out, ' ');
            core_buf_put_str(out, core_str_from_cstr(table->columns[index].name));
        }
    }
    core_buf_put_str(out, core_str_from_cstr("; "));
}

typedef struct all_planned {
    pageblocks_plan plan;
    core_arena_t room;
    core_arena_t scratch;
    _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char room_bytes[PAGEBLOCKS_ROOM_BYTES];
} all_planned;

static bool all_plan(all_planned *planned, const char *address, uint32_t wide) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char scratch[PAGEBLOCKS_ARENA_BYTES];
    static pageaddress read;
    const may_asking asking = {.now_s = 1800000000, .caller = MAY_CALLER_VIEWER, .door = MAY_DOOR_PAGE};
    const clubd_plan_facts facts = {.ports = &clubd_kit_sim.memory.pages.ports, .viewer = true};
    const pageblocks_ask ask = {.asking = &asking, .address = core_str_from_cstr(address), .now_utc = 1800000000, .wide = wide};
    memset(&planned->plan, 0, sizeof planned->plan);
    CORE_ARENA_START(&planned->room, planned->room_bytes);
    CORE_ARENA_START(&planned->scratch, scratch);
    planned->plan.room = &planned->room;
    planned->plan.scratch = &planned->scratch;
    if (!pageaddress_read(clubd_plan_rules.addresses, clubd_plan_rules.address_count, ask.address, &read)) return false;
    return clubd_plan_page(&facts, &read, &ask, &planned->plan) == PAGEBLOCKS_PAGE;
}

static bool all_plan_drawn(core_buf_t *out, const char *address) {
    static all_planned wide;
    static all_planned narrow;
    if (!all_plan(&wide, address, 1280) || !all_plan(&narrow, address, 390)) return false;
    if (wide.plan.block_count != narrow.plan.block_count) return false;
    for (uint32_t index = 0; index < wide.plan.block_count; index++) {
        const pageblocks_bound *bound = wide.plan.blocks[index].bound;
        if (bound == NULL || strcmp(bound->part->drawn->name, narrow.plan.blocks[index].bound->part->drawn->name) != 0) return false;
        all_put_drawn(out, bound, narrow.plan.blocks[index].bound);
    }
    return true;
}

static void t_the_blocks_can_draw_exactly_these_columns(ctest_t *test) {
    CHECK(test, page_kit_start(ALL_VIEWED) && page_kit_club());
    for (size_t index = 0; index < sizeof all_drawn / sizeof all_drawn[0]; index++) {
        static char drawn[ALL_LINES_BYTES];
        core_buf_t out;
        CHECK(test, core_buf_init(&out, drawn, sizeof drawn) && all_plan_drawn(&out, all_drawn[index].address));
        core_buf_put_char(&out, '\0');
        CHECK(test, !core_buf_overflow(&out));
        all_same(test, drawn, all_drawn[index].columns);
    }
}

static void t_a_new_page_or_class_is_closed_until_it_is_written_here(ctest_t *test) {
    const may_asking asking = {.now_s = 1800000000, .caller = MAY_CALLER_VIEWER, .door = MAY_DOOR_PAGE};
    CHECK_EQ_U64(test, clubd_plan_rules.viewer_classes, 1U << ROWS_CLASS_OPEN | 1U << ROWS_CLASS_MONEY);
    for (uint32_t index = 0; index < clubd_plan_rules.address_count; index++) {
        const pageaddress_row *page = &clubd_plan_rules.addresses[index];
        CHECK_EQ_STR(test, clubd_plan_leads(&asking, page) != all_open(page->name) ? page->name : "", "");
    }
}

CTEST_SUITE("clubd_page_viewer_all", {"the_blocks_can_draw_exactly_these_columns", t_the_blocks_can_draw_exactly_these_columns},
            {"a_new_page_or_class_is_closed_until_it_is_written_here", t_a_new_page_or_class_is_closed_until_it_is_written_here},
             {"its_looks_leave_no_event_and_no_state", t_its_looks_leave_no_event_and_no_state},
            {"the_money_of_a_night_names_what_the_login_may_not_read", t_the_money_of_a_night_names_what_the_login_may_not_read},
            {"the_income_is_told_and_the_pay_is_nowhere_in_the_answers", t_the_income_is_told_and_the_pay_is_nowhere_in_the_answers},
            {"what_no_page_shows_yet_stays_closed", t_what_no_page_shows_yet_stays_closed},
            {"the_days_with_exactly_these_columns", t_the_days_with_exactly_these_columns},
            {"the_bar_and_the_know_how_with_exactly_these_columns", t_the_bar_and_the_know_how_with_exactly_these_columns},
            {"the_posts_with_exactly_these_columns", t_the_posts_with_exactly_these_columns})
