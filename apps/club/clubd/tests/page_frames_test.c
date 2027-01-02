#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/club_pages.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/month_kit.h"
#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/hash.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screendoc/kinds/screendoc_kinds.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { FRAMES_ARENA_BYTES = 4194304, FRAMES_ADDRESS_BYTES = 64, FRAMES_TARGET_BYTES = 256, FRAMES_LINES_BYTES = 1024 };
enum { FRAMES_PLANTS = 4, FRAMES_WIDTHS = 2, FRAMES_TOKENS = 2, FRAMES_ARTICLES = 2, FRAMES_STAMP = 16 };
enum { FRAMES_LIST_BYTES = 512, FRAMES_DEEP = 14 };

typedef enum frames_club { FRAMES_DAYS = 0, FRAMES_BAR, FRAMES_POSTS, FRAMES_CLUBS } frames_club;

typedef struct frames_kind {
    const char *pattern;
    const char *stays_out;
} frames_kind;

typedef struct frames_look {
    const char *pattern;
    const char *address;
    const char *planted[FRAMES_PLANTS];
    frames_club club;
    uint32_t number;
    bool cards_come_and_go;
    uint8_t reserved[7];
} frames_look;

static const frames_kind frames_kinds[] = {
    {"/", NULL}, {"/nights", NULL}, {"/night/{night}", NULL}, {"/money", NULL}, {"/money/{month}", NULL}, {"/bar", NULL}, {"/bar/{till}", NULL},
    {"/bar/group/{till}", NULL}, {"/menu", NULL}, {"/knowhow", NULL}, {"/knowhow/{line}", NULL}, {"/shifts", NULL}, {"/posts", NULL},
    {"/posts/{form}", NULL}, {"/system", NULL}, {"/money/{month}/gaps", "\"_back./money/2027-01\""},
    {"/night/{night}/money", "\"_back./night/2027-01-13\""}, {"/night/{night}/sold", "\"_back./night/2027-01-13\""}};

static const frames_look frames_looks[] = {
    {.pattern = "/", .address = "/", .planted = {"Masks and Mirrors"}},
    {.pattern = "/nights", .address = "/nights", .planted = {"Masks and Mirrors", "Winter Garden", "Red Thread"}},
    {.pattern = "/night/{night}", .address = "/night/2027-01-16", .planted = {"Velvet Saturday", "2027-01-15", "2027-01-17"}},
    {.pattern = "/night/{night}", .address = "/night/2027-01-17", .planted = {"2027-01-16"}},
    {.pattern = "/shifts", .address = "/shifts", .planted = {"Masks and Mirrors", "Cellar watch"}},
    {.pattern = "/night/{night}", .address = "/night/2027-01-15", .planted = {"Masks and Mirrors", "2027-01-16"}},
    {.pattern = "/night/{night}", .address = "/night/2027-01-13", .planted = {"770001", "280002", "2027-01-15"}},
    {.pattern = "/money", .address = "/money", .planted = {"Invented cloakroom", "1050003", "2027-01-13"}},
    {.pattern = "/money/{month}", .address = "/money/2027-01", .planted = {"Invented cloakroom", "1050003", "2027-01-13"}},
    {.pattern = "/money/{month}", .address = "/money/2026-12", .planted = {"Invented cloakroom", "660000"}},
    {.pattern = "/menu", .address = "/menu", .planted = {"Owner Example"}},
    {.pattern = "/system", .address = "/system", .planted = {NULL}},
    {.pattern = "/bar", .address = "/bar", .planted = {"Long drinks", "Amber Ale", "1234"}, .club = FRAMES_BAR, .cards_come_and_go = true},
    {.pattern = "/bar/group/{till}", .address = "/bar/group/10", .planted = {"Paper Moon"}, .club = FRAMES_BAR},
    {.pattern = "/bar/group/{till}", .address = "/bar/group/20", .planted = {"Amber Ale"}, .club = FRAMES_BAR},
    {.pattern = "/bar/{till}", .address = "/bar/101", .planted = {"House gin", "50000"}, .club = FRAMES_BAR},
    {.pattern = "/bar/{till}", .address = "/bar/501", .planted = {"Paper Moon"}, .club = FRAMES_BAR},
    {.pattern = "/knowhow", .address = "/knowhow", .planted = {"Closing the bar", "The safe", "invented-tag"}, .club = FRAMES_BAR},
    {.pattern = "/knowhow/{line}", .planted = {"Wipe the counter for Coat Example.", "one@example.org"}, .club = FRAMES_BAR, .number = 1},
    {.pattern = "/knowhow/{line}", .planted = {"Behind the mirror."}, .club = FRAMES_BAR, .number = 2},
    {.pattern = "/posts", .address = "/posts", .planted = {"Quiz night", "Vinyl evening", "Open stage"}, .club = FRAMES_POSTS, .cards_come_and_go = true},
    {.pattern = "/posts/{form}", .planted = {"bring two friends and one good guess."}, .club = FRAMES_POSTS, .number = POSTS_KIT_WAITING + 1},
    {.pattern = "/posts/{form}", .planted = {"the needle drops at nine.", "Owner Example"}, .club = FRAMES_POSTS, .number = POSTS_KIT_PLANNED + 1}};

enum { FRAMES_KINDS = sizeof frames_kinds / sizeof frames_kinds[0], FRAMES_LOOKS = sizeof frames_looks / sizeof frames_looks[0] };

static const char *const frames_never[] = {"202", "Example", "example.", "invented", "zz-"};
static const char *const frames_before_numbers[] = {"b", "b: ", "\"b\":", "5 of "};
static const char frames_setting[] = "PAGE_BLOCKS=on\nPAGE_OFF=system-on\n";
static const char *const frames_widths[FRAMES_WIDTHS] = {"412&line=38", "1200&line=80"};
static const char *const frames_tokens[FRAMES_TOKENS] = {"page01", "page02"};
static const char frames_fields[] = "const FIELD = /^(?:";
static const char frames_no_fields[] = "const NO_FIELD = /^(?:";
static uint32_t frames_articles[FRAMES_ARTICLES];
static char frames_parts[PAGE_KIT_REPLY_BYTES];
static char frames_before[PAGE_KIT_REPLY_BYTES];
static char frames_held[FRAMES_TARGET_BYTES];
static const char *frames_values;
static const char *frames_told;

static bool frames_days(void) {
    return page_kit_start(frames_setting) && page_kit_club() &&
           keys_kit_call("caller01", "shifts", "\"action\":\"set_position\",\"name\":\"Cellar watch\"") &&
           keys_kit_call("caller01", "shifts",
                         "\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000001\",\"position\":\"Cellar watch\",\"person\":1") &&
           month_kit_call("money", "\"action\":\"set_income\",\"date\":\"2027-01-13\",\"bar\":7700.01,\"door\":2800.02") &&
           month_kit_call("money", "\"action\":\"set_income\",\"date\":\"2026-12-18\",\"bar\":6600,\"door\":0") &&
           month_kit_line("Invented cloakroom", "cost", 77);
}

static bool frames_article(uint32_t place, const char *arguments) {
    if (!keys_kit_call("caller01", "knowhow", arguments)) return false;
    const knowhow_book *book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count != place + 1) return false;
    frames_articles[place] = book->articles[place].article;
    return true;
}

static bool frames_bar(void) {
    return till_kit_club(frames_setting) &&
           frames_article(0, "\"action\":\"create\",\"title\":\"Closing the bar\","
                             "\"body\":\"Wipe the counter for Coat Example. Ask one@example.org\",\"tags\":[\"invented-tag\"]") &&
           frames_article(1, "\"action\":\"create\",\"title\":\"The safe\",\"body\":\"Behind the mirror.\",\"access\":\"owners\"") &&
           keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":1234");
}

static bool frames_posts(void) {
    static char lines[FRAMES_LINES_BYTES];
    int written = snprintf(lines, sizeof lines, "%s%s", frames_setting, keys_kit_lines);
    return written > 0 && (size_t)written < sizeof lines && posts_kit_club(lines);
}

static bool frames_open(frames_club club) {
    if (club == FRAMES_DAYS) return frames_days();
    return club == FRAMES_BAR ? frames_bar() : frames_posts();
}

static const char *frames_address(const frames_look *look) {
    static char address[FRAMES_ADDRESS_BYTES];
    if (look->number == 0) return look->address;
    if (look->club == FRAMES_BAR) (void)snprintf(address, sizeof address, "/knowhow/%u", frames_articles[look->number - 1]);
    else (void)snprintf(address, sizeof address, "/posts/%s", posts_kit_numbers[look->number - 1]);
    return address;
}

static bool frames_get(const char *address, const char *more, const char *token) {
    static char target[FRAMES_TARGET_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=%s", address, more);
    clubd_kit_sim.client_count = 0;
    return written > 0 && (size_t)written < sizeof target && page_kit_get(target, token) == 200;
}

static bool frames_split(void) {
    static const char model[] = ",\"dataModel\":";
    const char *line = strchr(page_kit_reply, '\n');
    const char *place = line == NULL ? NULL : strstr(line, model);
    if (place == NULL || strstr(place + 1, model) != NULL) return false;
    (void)snprintf(frames_parts, sizeof frames_parts, "%.*s", (int)(place - line), line);
    frames_values = place;
    return true;
}

static bool frames_is_plain(core_str_t words) {
    if (core_str_eq(words, core_str_from_cstr("Bar")) || core_str_eq(words, core_str_from_cstr("No table is over 60 % full."))) return true;
    for (size_t index = 0; index < words.len; index++) {
        if (strchr("abcdefghijklmnopqrstuvwxyz_/", words.ptr[index]) == NULL) return false;
    }
    return true;
}

static void frames_leaf(const json_value_t *value) {
    static char bytes[PAGE_KIT_REPLY_BYTES];
    core_buf_t text;
    if (json_type(value) != JSON_STRING || !core_buf_init(&text, bytes, sizeof bytes) || !json_write(&text, value)) return;
    core_str_t words = core_buf_str(&text);
    if (frames_is_plain((core_str_t){.ptr = words.ptr + 1, .len = words.len - 2})) return;
    if (core_str_find(core_str_from_cstr(frames_parts), words) != CORE_NPOS) frames_told = core_buf_cstr(&text);
}

static void frames_walk(const json_value_t *value, uint32_t deep) {
    if (value == NULL || deep > FRAMES_DEEP || frames_told != NULL) return;
    if (json_type(value) != JSON_ARRAY && json_type(value) != JSON_OBJECT) {
        frames_leaf(value);
        return;
    }
    for (size_t index = 0; index < json_len(value); index++) frames_walk(json_at(value, index), deep + 1);
}

static const json_value_t *frames_made(void) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[FRAMES_ARENA_BYTES];
    const json_value_t *root = NULL;
    core_str_t head = {0};
    core_str_t line = {0};
    core_str_t rest = {0};
    core_arena_t arena;
    json_limits_t limits = json_limits_default();
    const core_str_t end = core_str_from_cstr("\n");
    if (!core_arena_init(&arena, bytes, sizeof bytes) || !core_str_split_once(core_str_from_cstr(page_kit_reply), end, &head, &rest)) return NULL;
    if (!core_str_split_once(rest, end, &line, &rest) || rest.len > 0) return NULL;
    return json_parse(&arena, line, &limits, (json_output_t){&root, NULL}) == JSON_OK ? json_obj_get(root, core_str_from_cstr("createSurface")) : NULL;
}

static void frames_is_only_this(ctest_t *test, const json_value_t *made) {
    const json_value_t *model = json_obj_get(made, core_str_from_cstr("dataModel"));
    CHECK_EQ_U64(test, json_len(made), 4);
    CHECK_EQ_U64(test, json_len(json_obj_get(model, core_str_from_cstr("nav"))), 1);
    CHECK(test, strstr(frames_values, "\"answers\":[]") != NULL);
}

static bool frames_digit(char letter) {
    return letter >= '0' && letter <= '9';
}

static bool frames_is_fixed(const char *number) {
    for (size_t index = 0; index < sizeof frames_before_numbers / sizeof frames_before_numbers[0]; index++) {
        size_t bytes = strlen(frames_before_numbers[index]);
        if ((size_t)(number - frames_parts) >= bytes && memcmp(number - bytes, frames_before_numbers[index], bytes) == 0) return true;
    }
    return false;
}

static const char *frames_number(void) {
    for (const char *letter = frames_parts; *letter != '\0'; letter++) {
        if (!frames_digit(*letter)) continue;
        size_t digits = strspn(letter, "0123456789");
        if (digits > 2 && !frames_is_fixed(letter)) return letter;
        letter += digits - 1;
    }
    return "";
}

static void frames_holds_no_plant(ctest_t *test, const frames_look *look, bool reads_all) {
    for (size_t index = 0; index < sizeof frames_never / sizeof frames_never[0]; index++) {
        CHECK_EQ_STR(test, strstr(frames_parts, frames_never[index]) == NULL ? "" : frames_never[index], "");
    }
    for (uint32_t index = 0; index < FRAMES_PLANTS && look->planted[index] != NULL; index++) {
        const char *planted = look->planted[index];
        CHECK_EQ_STR(test, strstr(frames_parts, planted) == NULL ? "" : planted, "");
        if (reads_all) CHECK_EQ_STR(test, strstr(frames_values, planted) != NULL ? "" : planted, "");
    }
}

static bool frames_lists(const char *list, core_str_t part) {
    core_str_t script = {.ptr = (const char *)clubd_club_pages, .len = clubd_club_pages_len};
    core_str_t parts = {0};
    core_str_t name = {0};
    core_str_t rest = {0};
    if (!core_str_split_once(script, core_str_from_cstr(list), &parts, &rest)) return false;
    if (!core_str_split_once(rest, core_str_from_cstr(")$/"), &parts, &rest)) return false;
    while (core_str_split_once(parts, core_str_from_cstr("|"), &name, &rest)) {
        if (core_str_eq(name, part)) return true;
        parts = rest;
    }
    return core_str_eq(parts, part);
}

static void frames_has_known_parts(ctest_t *test, const json_value_t *parts) {
    static char told[FRAMES_ADDRESS_BYTES];
    CHECK(test, json_len(parts) > 0);
    for (size_t index = 0; index < json_len(parts); index++) {
        core_str_t part = json_str_or(json_obj_get(json_at(parts, index), core_str_from_cstr("component")), core_str_from_cstr("no name"));
        bool known = frames_lists(frames_fields, part) || frames_lists(frames_no_fields, part);
        (void)snprintf(told, sizeof told, "%.*s", known ? 0 : (int)part.len, part.ptr);
        CHECK_EQ_STR(test, told, "");
    }
}

static void frames_hold_nothing(ctest_t *test, const frames_look *look, bool reads_all) {
    CHECK(test, frames_split());
    const json_value_t *made = frames_made();
    CHECK(test, made != NULL);
    frames_is_only_this(test, made);
    frames_has_known_parts(test, json_obj_get(made, core_str_from_cstr("components")));
    frames_told = NULL;
    frames_walk(json_obj_get(made, core_str_from_cstr("dataModel")), 0);
    CHECK_EQ_STR(test, frames_told == NULL ? "" : frames_told, "");
    CHECK_EQ_STR(test, frames_number(), "");
    frames_holds_no_plant(test, look, reads_all);
}

static void frames_hold(void) {
    static const char mark[] = "\"stamp\":\"";
    const char *stamp = strstr(page_kit_reply, mark);
    (void)snprintf(frames_held, sizeof frames_held, "%s", stamp == NULL ? "" : stamp + strlen(mark));
    frames_held[FRAMES_STAMP] = '\0';
    (void)snprintf(frames_before, sizeof frames_before, "%s", frames_parts);
}

static void frames_serve_the_next(ctest_t *test, const frames_look *look, const char *width) {
    static char more[FRAMES_TARGET_BYTES];
    const char *address = frames_address(look);
    CHECK_EQ_STR(test, strcmp(frames_parts, frames_before) == 0 ? "" : address, "");
    (void)snprintf(more, sizeof more, "%s&from=%s&holds=p1.%s.0.0.0.0", width, address, frames_held);
    CHECK(test, frames_get(address, more, frames_tokens[0]) && page_kit_says("\"how\":\"stay\""));
}

static void frames_club_holds_nothing(ctest_t *test, frames_club club) {
    CHECK(test, frames_open(club));
    for (size_t index = 0; index < FRAMES_LOOKS * FRAMES_WIDTHS * FRAMES_TOKENS; index++) {
        const frames_look *look = &frames_looks[index % FRAMES_LOOKS];
        const char *width = frames_widths[index / FRAMES_LOOKS % FRAMES_WIDTHS];
        const char *token = frames_tokens[index / FRAMES_LOOKS / FRAMES_WIDTHS];
        if (look->club != club) continue;
        CHECK(test, frames_get(frames_address(look), width, token));
        frames_hold_nothing(test, look, token == frames_tokens[0]);
        if (token != frames_tokens[0]) continue;
        CHECK(test, !page_kit_says("There is no such page for you."));
        bool again = index % FRAMES_LOOKS > 0 && strcmp(look[-1].pattern, look->pattern) == 0;
        if (again) frames_serve_the_next(test, look, width);
        else frames_hold();
        if (!again) frames_serve_the_next(test, look, width);
    }
}

static void t_the_days_and_the_money_leave_nothing_in_a_frame(ctest_t *test) {
    frames_club_holds_nothing(test, FRAMES_DAYS);
}

static void t_the_bar_and_the_know_how_leave_nothing_in_a_frame(ctest_t *test) {
    frames_club_holds_nothing(test, FRAMES_BAR);
}

static void t_the_posts_leave_nothing_in_a_frame(ctest_t *test) {
    frames_club_holds_nothing(test, FRAMES_POSTS);
}

static void t_what_stays_out_would_keep_a_value(ctest_t *test) {
    CHECK(test, frames_open(FRAMES_DAYS));
    CHECK(test, frames_get("/night/2027-01-13/money", frames_widths[0], frames_tokens[0]) && frames_split());
    CHECK(test, strstr(frames_parts, frames_kinds[FRAMES_KINDS - 2].stays_out) != NULL);
    CHECK(test, frames_get("/night/2027-01-13/sold", frames_widths[0], frames_tokens[0]) && frames_split());
    CHECK(test, strstr(frames_parts, frames_kinds[FRAMES_KINDS - 1].stays_out) != NULL);
}

static void frames_same_in(ctest_t *test, frames_club club) {
    static uint32_t first[FRAMES_LOOKS * FRAMES_WIDTHS];
    CHECK(test, frames_open(club));
    for (size_t index = 0; index < FRAMES_LOOKS * FRAMES_WIDTHS; index++) {
        const frames_look *look = &frames_looks[index % FRAMES_LOOKS];
        if (strchr(look->pattern, '{') != NULL || look->cards_come_and_go) continue;
        CHECK(test, frames_get(look->address, frames_widths[index / FRAMES_LOOKS], frames_tokens[0]) && frames_split());
        uint32_t hash = core_fnv1a32((const unsigned char *)frames_parts, strlen(frames_parts));
        if (club == FRAMES_DAYS) first[index] = hash;
        CHECK_EQ_STR(test, hash == first[index] ? "" : look->address, "");
    }
}

static void t_clubs_with_other_data_have_the_same_frames(ctest_t *test) {
    frames_same_in(test, FRAMES_DAYS);
    frames_same_in(test, FRAMES_BAR);
    frames_same_in(test, FRAMES_POSTS);
}

static uint32_t frames_looks_of(const char *pattern) {
    uint32_t count = 0;
    for (size_t index = 0; index < FRAMES_LOOKS; index++) count += strcmp(frames_looks[index].pattern, pattern) == 0 ? 1 : 0;
    return count;
}

static bool frames_known(const char *pattern) {
    for (size_t index = 0; index < FRAMES_KINDS; index++) {
        if (strcmp(frames_kinds[index].pattern, pattern) == 0) return true;
    }
    return false;
}

static void t_a_new_kind_of_page_has_to_be_written_here(ctest_t *test) {
    CHECK(test, frames_open(FRAMES_DAYS) && frames_get("/", frames_widths[0], frames_tokens[0]));
    CHECK_EQ_U64(test, clubd_plan_rules.address_count, FRAMES_KINDS);
    for (uint32_t index = 0; index < clubd_plan_rules.address_count; index++) {
        const char *pattern = clubd_plan_rules.addresses[index].pattern;
        CHECK_EQ_STR(test, frames_known(pattern) ? "" : pattern, "");
    }
    for (size_t index = 0; index < FRAMES_KINDS; index++) {
        const frames_kind *kind = &frames_kinds[index];
        uint32_t wanted = kind->stays_out != NULL ? 0 : strchr(kind->pattern, '{') == NULL ? 1 : 2;
        CHECK(test, wanted == 0 ? frames_looks_of(kind->pattern) == 0 : frames_looks_of(kind->pattern) >= wanted);
    }
}

static void frames_put_kind(core_buf_t *list, const char *pattern) {
    core_buf_put_str(list, core_str_from_cstr(core_buf_len(list) == 0 ? "const KINDS = [\"" : ", \""));
    for (const char *letter = pattern; *letter != '\0'; letter++) {
        core_buf_put_char(list, *letter == '{' ? '*' : *letter);
        if (*letter == '{') letter = strchr(letter, '}');
    }
    core_buf_put_char(list, '"');
}

static void t_the_phone_stores_exactly_these_kinds(ctest_t *test) {
    static char bytes[FRAMES_LIST_BYTES];
    core_buf_t list;
    CHECK(test, core_buf_init(&list, bytes, sizeof bytes));
    for (size_t index = 0; index < FRAMES_KINDS; index++) {
        if (frames_kinds[index].stays_out == NULL) frames_put_kind(&list, frames_kinds[index].pattern);
    }
    core_buf_put_str(&list, core_str_from_cstr("];"));
    core_str_t script = {.ptr = (const char *)clubd_club_pages, .len = clubd_club_pages_len};
    CHECK(test, !core_buf_overflow(&list) && core_str_find(script, core_buf_str(&list)) != CORE_NPOS);
}

static bool frames_takes_words(const screendoc_kind *kind) {
    for (uint32_t index = 0; index < kind->setting_count; index++) {
        if (kind->settings[index].kind == SCREENDOC_FIELD) return true;
    }
    return false;
}

static void t_the_phone_knows_every_part_that_takes_words(ctest_t *test) {
    for (uint32_t index = 0; index < screendoc_kind_count; index++) {
        const screendoc_kind *kind = &screendoc_kinds[index];
        bool takes = frames_takes_words(kind);
        core_str_t part = core_str_from_cstr(kind->name);
        CHECK_EQ_STR(test, frames_lists(frames_fields, part) == takes && frames_lists(frames_no_fields, part) == !takes ? "" : kind->name, "");
    }
}

CTEST_SUITE("page_frames", {"the_days_and_the_money_leave_nothing_in_a_frame", t_the_days_and_the_money_leave_nothing_in_a_frame},
            {"the_bar_and_the_know_how_leave_nothing_in_a_frame", t_the_bar_and_the_know_how_leave_nothing_in_a_frame},
            {"the_posts_leave_nothing_in_a_frame", t_the_posts_leave_nothing_in_a_frame},
            {"clubs_with_other_data_have_the_same_frames", t_clubs_with_other_data_have_the_same_frames},
            {"what_stays_out_would_keep_a_value", t_what_stays_out_would_keep_a_value},
            {"a_new_kind_of_page_has_to_be_written_here", t_a_new_kind_of_page_has_to_be_written_here},
            {"the_phone_stores_exactly_these_kinds", t_the_phone_stores_exactly_these_kinds},
            {"the_phone_knows_every_part_that_takes_words", t_the_phone_knows_every_part_that_takes_words})
