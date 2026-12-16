#include "tools/parity/new/tests/sitefake.h"

#include <string.h>

#include "tools/parity/new/tests/newkit.h"

enum { ROWS = 2, GUEST = 0, BOOKED = 1, ID_BYTES = 36, TEXT_BYTES = 48, STORY_BYTES = 4096, DASH = 8, CHANGE_BACK = 4 };

typedef struct site_row {
    bool there;
    bool cancelled;
    uint32_t changed;
    char number[TEXT_BYTES];
    char table[TEXT_BYTES];
    char party[TEXT_BYTES];
    char arrival[TEXT_BYTES];
    char name[TEXT_BYTES];
    char notes[TEXT_BYTES];
} site_row;

typedef struct site_change {
    const char *call;
    const char *operation;
    const char *shown;
} site_change;

static const site_change changes[] = {
    {"reservations.book {\"event_id\":\"a1a2a3a4-b1b2-4c1c-8d1d-e1e2e3e4e5e1\",\"table\":\"B3\",\"party_size\":2,"
     "\"arrival\":\"22:30\",\"guest_name\":\"Guest Alpha\",\"notes\":\"Birthday\"}",
     "query.insert", " | 22:30 | table B3 | party 2 | Guest Alpha | active | in sync\\n"},
    {"reservations.update {\"reservation_id\":\"c0c1c2c3-d0d1-4e0e-9f0f-a0a1a2a3a401\",\"table\":\"K9\"}", "query.update",
     " | 22:15 | table K9 | party 3 | Todor Example | active | in sync\\n"},
    {"reservations.cancel {\"reservation_id\":\"c0c1c2c3-d0d1-4e0e-9f0f-a0a1a2a3a401\",\"reason\":\"guest called\"}", "query.update",
     " | 22:15 | table K7 | party 3 | Todor Example | cancelled | in sync\\n"},
};

static const char venue[] = "D1_BRAND_1=3e7a9c41-5b2d-4f60-9a8e-1c3b5d7f9e20 https://club.example/events/ Example Club\n";

static const char reads[] =
    "ticks 240\n"
    "call token:caller01 reservations.get {\"reservation_id\":\"c0c1c2c3-d0d1-4e0e-9f0f-a0a1a2a3a401\"}\n"
    "call token:caller01 reservations.list {\"event_id\":\"a1a2a3a4-b1b2-4c1c-8d1d-e1e2e3e4e5e1\",\"include_cancelled\":true}\n"
    "call token:caller01 sync.status {}\n";

static const char event_rows[] =
    "{\"id\":\"a1a2a3a4-b1b2-4c1c-8d1d-e1e2e3e4e5e1\",\"starts\":\"2026-01-02T20:00:00+00:00\",\"ends\":\"2026-01-03T02:00:00+00:00\","
    "\"brand\":\"3e7a9c41-5b2d-4f60-9a8e-1c3b5d7f9e20\",\"status\":\"published\",\"name\":\"North Evening\",\"series\":null,"
    "\"extra\":null,\"sold_out\":0,\"kind\":\"party\"}";

static sitefake_story told;
static site_row row[ROWS];
static uint32_t writes;
static uint32_t landed;
static char story_room[STORY_BYTES];

static void put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static void keep(char *into, core_str_t text) {
    memset(into, 0, TEXT_BYTES);
    if (text.len < TEXT_BYTES) memcpy(into, text.ptr, text.len);
}

static void keep_text(char *into, const char *text) {
    keep(into, core_str_from_cstr(text));
}

static void open_site(void) {
    memset(row, 0, sizeof row);
    writes = 0;
    landed = 0;
    row[GUEST].there = true;
    keep_text(row[GUEST].number, "c0c1c2c3-d0d1-4e0e-9f0f-a0a1a2a3a401");
    keep_text(row[GUEST].table, "K7");
    keep_text(row[GUEST].party, "3");
    keep_text(row[GUEST].arrival, "22:15");
    keep_text(row[GUEST].name, "Todor Example");
    keep_text(row[GUEST].notes, "By the window");
}

static core_str_t params_of(core_str_t form) {
    core_str_t mark = core_str_from_cstr("\"params\":[");
    size_t found = core_str_find(form, mark);
    if (found == CORE_NPOS || form.len < found + mark.len + 2u) return (core_str_t){form.ptr, 0};
    return (core_str_t){form.ptr + found + mark.len, form.len - found - mark.len - 2u};
}

static core_str_t param(core_str_t form, uint32_t number) {
    core_str_t rest = params_of(form);
    core_str_t value = {rest.ptr, 0};
    for (uint32_t index = 0; index <= number; index++) {
        core_str_t tail;
        if (!core_str_split_once(rest, core_str_from_cstr(","), &value, &tail)) {
            value = index == number ? rest : (core_str_t){rest.ptr, 0};
            break;
        }
        rest = tail;
    }
    if (value.len >= 2u && value.ptr[0] == '"') return (core_str_t){value.ptr + 1, value.len - 2u};
    return value;
}

static bool is_row(const site_row *one, core_str_t number) {
    return one->there && core_str_eq(core_str_from_cstr(one->number), number);
}

static site_row *row_of(core_str_t number) {
    for (uint32_t index = 0; index < ROWS; index++) {
        if (is_row(&row[index], number)) return &row[index];
    }
    return NULL;
}

static void put_changed(core_buf_t *out, const site_row *one) {
    put(out, one->changed == 0 ? "2025-12-31T09:07:0" : "2026-01-01T00:02:0");
    core_buf_put_u64(out, one->changed);
    put(out, ".000");
}

static void put_field(core_buf_t *out, const char *name, const char *value) {
    put(out, ",\"");
    put(out, name);
    put(out, "\":\"");
    put(out, value);
    put(out, "\"");
}

static void put_guest(core_buf_t *out, const site_row *one) {
    bool booked = one == &row[BOOKED];
    put_field(out, "lang", "en");
    put_field(out, "name", one->name);
    put_field(out, "phone", booked ? "manual" : "+000 111 222 333");
    put(out, ",\"email\":\"");
    if (booked) put(out, "manual+");
    if (booked) put(out, one->number);
    put(out, booked ? "@booking.invalid\"" : "todor@guest.example\"");
    put_field(out, "notes", one->notes);
    put(out, one->cancelled ? ",\"reason\":\"guest called\"}" : ",\"reason\":null}");
}

static void put_row(core_buf_t *out, const site_row *one, bool with_mark) {
    put(out, "{");
    if (with_mark) put(out, "\"k\":\"");
    if (with_mark) put_changed(out, one);
    put(out, with_mark ? "\",\"id\":\"" : "\"id\":\"");
    put(out, one->number);
    put(out, "\"");
    put_field(out, "event", "a1a2a3a4-b1b2-4c1c-8d1d-e1e2e3e4e5e1");
    put_field(out, "tbl", one->table);
    put(out, ",\"party\":");
    put(out, one->party);
    put_field(out, "arrival", one->arrival);
    put_field(out, "status", one->cancelled ? "cancelled" : "active");
    put(out, one->cancelled ? ",\"cancelled\":\"2026-01-01T00:02:00Z\"" : ",\"cancelled\":null");
    put_field(out, "created", one == &row[BOOKED] ? "2026-01-01T00:02:00Z" : "2025-12-31T09:00:00Z");
    put(out, ",\"updated\":\"");
    put_changed(out, one);
    put(out, "Z\"");
    put_guest(out, one);
}

static bool later(core_str_t text, core_str_t mark) {
    size_t shared = text.len < mark.len ? text.len : mark.len;
    int order = shared == 0 ? 0 : memcmp(text.ptr, mark.ptr, shared);
    return order != 0 ? order > 0 : text.len > mark.len;
}

static bool after(const site_row *one, core_str_t mark, bool with_mark) {
    char text[TEXT_BYTES];
    core_buf_t key;
    if (!one->there || !core_buf_init(&key, text, sizeof text)) return false;
    if (with_mark) put_changed(&key, one);
    else put(&key, one->number);
    return later(core_buf_str(&key), mark);
}

static void put_rows(core_str_t mark, bool with_mark, core_buf_t *out) {
    bool booked_first = !with_mark && strcmp(row[BOOKED].number, row[GUEST].number) < 0;
    bool any = false;
    for (uint32_t place = 0; place < ROWS; place++) {
        const site_row *one = &row[booked_first ? ROWS - 1u - place : place];
        if (!after(one, mark, with_mark)) continue;
        if (any) put(out, ",");
        put_row(out, one, with_mark);
        any = true;
    }
}

static void put_missing(core_str_t asked, core_buf_t *out) {
    bool any = false;
    for (size_t start = 0; start + ID_BYTES <= asked.len; start++) {
        core_str_t number = {asked.ptr + start, ID_BYTES};
        if (number.ptr[DASH] != '-' || number.ptr[DASH + 5] != '-' || number.ptr[0] == '"') continue;
        if (row_of(number) == NULL) {
            put(out, any ? ",{\"id\":\"" : "{\"id\":\"");
            core_buf_put_str(out, number);
            put(out, "\"}");
            any = true;
        }
        start += ID_BYTES;
    }
}

static bool insert(core_str_t form) {
    site_row *one = &row[BOOKED];
    if (one->there) return false;
    one->there = true;
    one->changed = ++landed;
    keep(one->number, param(form, 0));
    keep(one->table, param(form, 2));
    keep(one->party, param(form, 3));
    keep(one->arrival, param(form, 4));
    keep(one->name, param(form, 5));
    keep(one->notes, param(form, 11));
    return true;
}

static bool cancel(core_str_t form) {
    site_row *one = row_of(param(form, 2));
    if (one == NULL || one->cancelled) return false;
    one->cancelled = true;
    one->changed = ++landed;
    return true;
}

static bool change_table(core_str_t form) {
    site_row *one = row_of(param(form, 8));
    if (one == NULL || one->cancelled) return false;
    keep(one->table, param(form, 1));
    one->changed = ++landed;
    return true;
}

static bool apply(const parity_new_asked *asked) {
    if (core_str_eq(asked->operation, core_str_from_cstr("query.insert"))) return insert(asked->form);
    if (core_str_find(asked->form, core_str_from_cstr("SET status = 'cancelled'")) != CORE_NPOS) return cancel(asked->form);
    return change_table(asked->form);
}

static bool write_row(const parity_new_asked *asked, bool *changed) {
    bool first = writes++ == 0;
    *changed = false;
    if (first && told.first == SITEFAKE_LOST_UNANSWERED) return false;
    *changed = apply(asked);
    return !first || told.first == SITEFAKE_ANSWERED;
}

static bool asks(const parity_new_asked *asked, const char *operation) {
    return core_str_eq(asked->operation, core_str_from_cstr(operation));
}

static void put_answer(const parity_new_asked *asked, core_buf_t *into) {
    const site_row *one = asks(asked, "query.select.check") ? row_of(param(asked->form, 0)) : NULL;
    if (one != NULL) put_row(into, one, false);
    if (asks(asked, "query.select.changed")) put_rows(param(asked->form, 0), true, into);
    if (asks(asked, "query.select.all")) put_rows(param(asked->form, 0), false, into);
    if (asks(asked, "query.select.missing")) put_missing(params_of(asked->form), into);
    if (asks(asked, "query.select.events") && param(asked->form, 0).len == 0) put(into, event_rows);
}

static bool serve(const parity_new_asked *asked, core_buf_t *into) {
    bool write = asks(asked, "query.insert") || asks(asked, "query.update");
    bool changed = false;
    if (write && !write_row(asked, &changed)) return false;
    put(into, "{\"result\":[{\"results\":[");
    put_answer(asked, into);
    put(into, changed ? "],\"success\":true,\"meta\":{\"changes\":1}}]" : "],\"success\":true,\"meta\":{\"changes\":0}}]");
    put(into, ",\"errors\":[],\"messages\":[],\"success\":true}");
    return true;
}

static bool read_nothing(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    (void)path;
    (void)into;
    return false;
}

static newkit_icash website(core_buf_t *text) {
    return (newkit_icash){.text = core_buf_cstr(text), .venue = venue, .read = read_nothing, .serve = serve, .services = PARITY_OUTSIDE_D1};
}

static bool open_story(core_buf_t *text, const char *start) {
    if (!core_buf_init(text, story_room, sizeof story_room)) return false;
    put(text, "case website\nat ");
    put(text, start);
    put(text, "\nticks 90\n");
    return true;
}

parity_new_rc sitefake_run(const sitefake_story *story, uint64_t crash_at) {
    core_buf_t text;
    newkit_icash play;
    told = *story;
    open_site();
    if (!open_story(&text, "1767225620")) return PARITY_NEW_E_ARG;
    put(&text, "call token:caller01 ");
    put(&text, changes[told.change].call);
    put(&text, "\n");
    put(&text, reads);
    if (core_buf_overflow(&text)) return PARITY_NEW_E_ARG;
    play = website(&text);
    play.crash_service = "d1";
    play.crash_operation = story->watched != NULL ? story->watched : changes[told.change].operation;
    play.crash_at = crash_at;
    return newkit_play_icash(&play);
}

parity_new_rc sitefake_read(const char *calls) {
    core_buf_t text;
    newkit_icash play;
    told = (sitefake_story){SITEFAKE_UPDATE, SITEFAKE_ANSWERED, NULL};
    open_site();
    if (!open_story(&text, "1767225620")) return PARITY_NEW_E_ARG;
    put(&text, calls);
    if (core_buf_overflow(&text)) return PARITY_NEW_E_ARG;
    play = website(&text);
    return newkit_play_icash(&play);
}

parity_new_rc sitefake_start_again(void) {
    core_buf_t text;
    newkit_icash play;
    if (!open_story(&text, "1767229220")) return PARITY_NEW_E_ARG;
    put(&text, reads);
    if (core_buf_overflow(&text)) return PARITY_NEW_E_ARG;
    play = website(&text);
    return newkit_play_icash_again(&play);
}

static core_str_t line_from_end(uint32_t back) {
    core_str_t all = core_str_from_cstr(newkit_transcript());
    size_t end = all.len > 0 ? all.len - 1u : 0;
    size_t start;
    for (;;) {
        start = end;
        while (start > 0 && all.ptr[start - 1u] != '\n') start--;
        if (back == 0 || start == 0) break;
        back--;
        end = start - 1u;
    }
    return back == 0 ? (core_str_t){all.ptr + start, end - start} : (core_str_t){all.ptr, 0};
}

static bool answered(core_str_t line) {
    core_str_t step;
    core_str_t rest;
    return core_str_split_once(line, core_str_from_cstr(" "), &step, &rest) && core_str_starts_with(rest, core_str_from_cstr("0 "));
}

static bool holds(core_str_t line, const char *text) {
    return core_str_find(line, core_str_from_cstr(text)) != CORE_NPOS;
}

uint32_t sitefake_sent(void) {
    return writes;
}

uint32_t sitefake_landed(void) {
    return landed;
}

bool sitefake_holds_change(void) {
    if (told.change == SITEFAKE_BOOK) return row[BOOKED].there && strcmp(row[BOOKED].name, "Guest Alpha") == 0;
    if (told.change == SITEFAKE_CANCEL) return row[GUEST].cancelled;
    return strcmp(row[GUEST].table, "K9") == 0;
}

bool sitefake_unchanged(void) {
    return landed == 0 && !row[BOOKED].there && !row[GUEST].cancelled && strcmp(row[GUEST].table, "K7") == 0;
}

bool sitefake_change_answered(void) {
    return answered(line_from_end(CHANGE_BACK));
}

bool sitefake_reads_answered(void) {
    return answered(line_from_end(0)) && answered(line_from_end(1)) && answered(line_from_end(2));
}

bool sitefake_shown(void) {
    core_str_t line = line_from_end(1);
    core_str_t shown = core_str_from_cstr(changes[told.change].shown);
    size_t first = core_str_find(line, shown);
    if (first == CORE_NPOS) return false;
    line = (core_str_t){line.ptr + first + shown.len, line.len - first - shown.len};
    return core_str_find(line, shown) == CORE_NPOS;
}

bool sitefake_nothing_waits(void) {
    core_str_t before;
    core_str_t rest;
    core_str_t website;
    if (!core_str_split_once(line_from_end(0), core_str_from_cstr("\\nwebsite: "), &before, &rest)) return false;
    if (!core_str_split_once(rest, core_str_from_cstr("\\nviva"), &website, &before)) return false;
    return holds(website, "waiting changes 0; failed changes 0; ") && !holds(line_from_end(1), "change waiting");
}
