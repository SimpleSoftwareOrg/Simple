#include "apps/club/clubd/plan/clubd_page_ways.h"

#include <string.h>

#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/face/reach/face_costs.h"
#include "apps/club/face/addresses.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_month/view_month_sheet.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { WAYS_BACK_BYTES = 32, WAYS_WEEKDAY_BYTES = 3, CLUBD_PAGE_DECIMAL = 10 };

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
    if (strcmp(row->name, "money") == 0) return strcmp(name, "/money/{month}") == 0;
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

const char *clubd_page_screen(const char *page) {
    return strcmp(page, "money") == 0 ? "money_month" : page;
}

bool clubd_page_is_month(const pageaddress_row *row) {
    return strcmp(clubd_page_screen(row->name), "money_month") == 0;
}

bool clubd_page_is_money_of_night(const pageaddress_row *row) {
    return strcmp(row->name, "money_night") == 0 || strcmp(row->name, "sold_night") == 0;
}

bool clubd_page_month(const pageaddress *address, int32_t today, char *month) {
    int32_t first = 0;
    bool given = strcmp(address->row->name, "money_month") == 0 && address->path_count == 1;
    if (!given) return words_month_text(today, month, WORDS_MONTH_BYTES) == WORDS_MONTH_BYTES;
    if (!eutime_month_from_text(address->path[0], &first)) return false;
    if (first < VIEW_MONTH_SHEET_NIGHT_MIN || first > VIEW_MONTH_SHEET_NIGHT_MAX) return false;
    return words_month_text(first, month, WORDS_MONTH_BYTES) == WORDS_MONTH_BYTES;
}

core_str_t clubd_page_month_title(const char *month, char *place, size_t capacity) {
    int32_t first = 0;
    if (!eutime_month_from_text(core_str_from_cstr(month), &first)) return core_str_from_cstr("Money");
    size_t length = view_month_sheet_words(first, place, capacity);
    return length > 0 ? (core_str_t){place, length} : core_str_from_cstr("Money");
}

const club_area *clubd_page_area(uint32_t step, bool money) {
    static const uint8_t behind_money[CLUB_AREAS] = {
        CLUB_AREA_TONIGHT, CLUB_AREA_NIGHTS, CLUB_AREA_MONEY, CLUB_AREA_BAR, CLUB_AREA_SHIFTS, CLUB_AREA_KNOWHOW, CLUB_AREA_POSTS};
    return &club_areas[money ? behind_money[step] : step];
}

typedef struct clubd_page_way_bufs {
    char *addr;
    char *says;
    char *spoken;
    const char *prefix;
} clubd_page_way_bufs;

static void clubd_page_night_put_way(int32_t day, const clubd_page_way_bufs *bufs, blockpage_way *way) {
    char date[WORDS_DATE_BYTES];
    char short_day[WORDS_DAY_BYTES];
    char long_day[WORDS_LONG_DAY_BYTES];
    core_buf_t addr;
    core_buf_t says;
    core_buf_t spoken;
    if (!core_buf_init(&addr, bufs->addr, CLUBD_PAGE_WAY_ADDR_BYTES)) return;
    if (!core_buf_init(&says, bufs->says, CLUBD_PAGE_WAY_SAYS_BYTES)) return;
    if (!core_buf_init(&spoken, bufs->spoken, CLUBD_PAGE_WAY_SPOKEN_BYTES)) return;
    core_buf_put_str(&addr, core_str_from_cstr("/night/"));
    core_buf_put_str(&addr, (core_str_t){date, words_date_text(day, date, sizeof date)});
    core_buf_put_str(&says, (core_str_t){short_day, words_day_text(day, short_day, sizeof short_day)});
    core_buf_put_str(&spoken, core_str_from_cstr(bufs->prefix));
    core_buf_put_str(&spoken, (core_str_t){long_day, words_long_day_text(day, long_day, sizeof long_day)});
    *way = (blockpage_way){.address = core_buf_str(&addr), .says = core_buf_str(&says), .spoken = core_buf_str(&spoken)};
}

static void clubd_page_night_ways(const calendar_view_night_page *info, pageblocks_plan *plan,
                                  clubd_page_night_fill *room) {
    if (info->earlier_found) {
        clubd_page_way_bufs bufs = {room->earlier_addr, room->earlier_says, room->earlier_spoken, "The night before, "};
        clubd_page_night_put_way(info->earlier, &bufs, &plan->page.earlier);
    }
    if (info->later_found) {
        clubd_page_way_bufs bufs = {room->later_addr, room->later_says, room->later_spoken, "The night after, "};
        clubd_page_night_put_way(info->later, &bufs, &plan->page.later);
    }
}

void clubd_page_night_around(const clubd_page_night_ask *asked, pageblocks_plan *plan, clubd_page_night_fill *room) {
    int32_t night = 0;
    calendar_view_night_page info;
    core_buf_t title;
    if (asked->calendar == NULL || !eutime_day_from_text(asked->night_text, &night)) return;
    if (night < WORDS_FIRST_DAY || night > WORDS_LAST_DAY) return;
    calendar_view_night_read read = {.calendar = asked->calendar, .scratch = asked->scratch, .now_utc = asked->now_utc, .night = night};
    if (!calendar_view_night_around_page(&read, &info)) return;
    core_str_t raw = {info.title.bytes, info.title.len};
    if (info.count > 0 && blockpage_says(raw) && core_buf_init(&title, room->title, sizeof room->title)) {
        blockpage_clean(&title, raw, BLOCKPAGE_TITLE_BYTES);
        if (blockpage_says(core_buf_str(&title))) plan->page.title = core_buf_str(&title);
    }
    clubd_page_night_ways(&info, plan, room);
}

bool clubd_page_block_is(const pageblocks_block *block, const char *name, const char *value) {
    for (uint32_t index = 0; index < block->value_count; index++) {
        const pageblocks_value *held = &block->values[index];
        if (core_str_eq(held->name, core_str_from_cstr(name))) return core_str_eq(held->value, core_str_from_cstr(value));
    }
    return false;
}

uint32_t clubd_page_block_days(const pageblocks_block *block) {
    uint32_t days = 0;
    for (uint32_t index = 0; index < block->value_count; index++) {
        const pageblocks_value *held = &block->values[index];
        if (!core_str_eq(held->name, core_str_from_cstr("days"))) continue;
        for (size_t place = 0; place < held->value.len; place++) days = days * CLUBD_PAGE_DECIMAL + ((unsigned char)held->value.ptr[place] - '0');
    }
    return days;
}
