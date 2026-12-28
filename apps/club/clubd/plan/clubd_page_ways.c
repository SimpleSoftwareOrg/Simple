#include "apps/club/clubd/plan/clubd_page_ways.h"

#include <string.h>

#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/face/reach/face_costs.h"
#include "apps/club/face/addresses.h"
#include "lib/base/core/buf.h"
#include "lib/view/words/words.h"

enum { WAYS_BACK_BYTES = 32, WAYS_WEEKDAY_BYTES = 3 };

static char ways_back[WAYS_BACK_BYTES];

static core_str_t ways_title(const char *before, core_str_t day_words, core_str_t plain, core_buf_t *title) {
    core_str_t weekday = {0};
    core_str_t date = {0};
    if (!core_str_split_once(day_words, core_str_from_cstr(" "), &weekday, &date) || weekday.len < WAYS_WEEKDAY_BYTES) return plain;
    core_buf_put_str(title, core_str_from_cstr(before));
    core_buf_put_str(title, (core_str_t){weekday.ptr, WAYS_WEEKDAY_BYTES});
    core_buf_put_str(title, core_str_from_cstr(" "));
    core_buf_put_str(title, date);
    return core_buf_overflow(title) ? plain : core_buf_str(title);
}

core_str_t clubd_page_money_title(core_str_t day_words, core_str_t plain, core_buf_t *title) {
    return ways_title("Money, ", day_words, plain, title);
}

core_str_t clubd_page_day_title(const pageaddress_row *row, int32_t day, bool narrow, core_buf_t *title) {
    char place[WORDS_LONG_DAY_BYTES];
    core_str_t words = {place, narrow ? words_day_text(day, place, sizeof place) : words_long_day_text(day, place, sizeof place)};
    if (strcmp(row->thing, "money_night") == 0) return clubd_page_money_title(words, core_str_from_cstr(row->title), title);
    if (strcmp(row->thing, "sold_night") == 0) return ways_title("Sold, ", words, core_str_from_cstr(row->title), title);
    core_buf_put_str(title, words);
    return core_buf_str(title);
}

bool clubd_page_is_night(const pageaddress_row *row) {
    return strcmp(row->thing, "night") == 0 || strcmp(row->thing, "money_night") == 0 || strcmp(row->thing, "sold_night") == 0;
}

core_str_t clubd_page_back(const pageaddress_row *above, const pageaddress *address) {
    pageaddress parent = {.row = above, .path_count = 1};
    core_buf_t text;
    core_str_t written = core_str_from_cstr(above->pattern);
    if (strchr(above->pattern, '{') == NULL || address->path_count != 1) return written;
    parent.path[0] = address->path[0];
    if (!core_buf_init(&text, ways_back, sizeof ways_back)) return written;
    return pageaddress_write(club_addresses, CLUB_ADDRESSES, &parent, &text) ? core_buf_str(&text) : written;
}

bool clubd_page_leads_money(const may_asking *asking, core_str_t address) {
    if (!core_str_eq(clubd_plan_name(address), core_str_from_cstr("night"))) return false;
    for (uint32_t index = 0; index < CLUB_ADDRESSES; index++) {
        if (strcmp(club_addresses[index].name, "money_night") == 0) return clubd_plan_leads(asking, &club_addresses[index]);
    }
    return false;
}

bool clubd_page_closes(const char *name, const pageaddress_row *row) {
    if (strcmp(row->pattern, name) == 0) return true;
    return strcmp(row->name, "sold_night") == 0 && strcmp(name, "/night/{night}/money") == 0;
}

bool clubd_plan_shows_tonight(core_str_t address) {
    return core_str_eq(clubd_plan_name(address), core_str_from_cstr("tonight"));
}

bool clubd_plan_shows_posts(core_str_t address) {
    core_str_t name = clubd_plan_name(address);
    return core_str_eq(name, core_str_from_cstr("posts")) || core_str_eq(name, core_str_from_cstr("post"));
}

bool clubd_page_costs(const root_memory *memory) {
    return face_costs_shown(clubd_page_state(memory, "money.costs", sizeof(costs_state)), clubd_plan_costs_off());
}
