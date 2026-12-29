#include "apps/club/face/face_collect_posts.h"

#include <string.h>

#include "lib/base/core/parse.h"

#include "apps/club/face/looks.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/yes_sheet/yes_sheet.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"

static const void *posts_state_of(const face_day_from *from, const char *name, size_t bytes) {
    return from->state(from->context, name, bytes);
}

static posting_view_facts posts_facts(const face_day_from *from, int64_t now_utc) {
    return (posting_view_facts){.posts = posts_state_of(from, "editorial.posts", sizeof(posts_state)),
                                .pubs = posts_state_of(from, "editorial.publications", sizeof(publications_book)),
                                .drafting = posts_state_of(from, "editorial.drafting", sizeof(drafting_state)),
                                .alerts = posts_state_of(from, "editorial.posting_alerts", sizeof(posting_alerts_state)),
                                .marks = posts_state_of(from, "editorial.pub_marks", sizeof(pub_marks_state)),
                                .content = posts_state_of(from, "posting.content", sizeof(posting_content_state)),
                                .follow = posts_state_of(from, "editorial.pub_follow", sizeof(pub_follow_state)),
                                .rules = posts_state_of(from, "editorial.rules", sizeof(rules_state)),
                                .week_batch = posts_state_of(from, "editorial.week_batch", sizeof(week_batch_state)),
                                .schedule = posts_state_of(from, "editorial.schedule", sizeof(schedule_state)),
                                .messages = posts_state_of(from, "editorial.posting_view_messages", sizeof(posting_facts_state)),
                                .owners = posts_state_of(from, "editorial.setup_owners", sizeof(posting_setup_state)),
                                .now_utc = now_utc};
}

static bool posts_first_there(const posting_view_facts *facts) {
    return facts->posts != NULL && facts->pubs != NULL && facts->drafting != NULL && facts->alerts != NULL && facts->marks != NULL && facts->content != NULL;
}

static bool posts_last_there(const posting_view_facts *facts) {
    return facts->follow != NULL && facts->rules != NULL && facts->week_batch != NULL && facts->schedule != NULL && facts->messages != NULL &&
           facts->owners != NULL;
}

bool face_posts_facts(const face_day_from *from, int64_t now_utc, posting_view_facts *facts) {
    *facts = posts_facts(from, now_utc);
    return posts_first_there(facts) && posts_last_there(facts);
}

static bool posts_one(const face_day_ask *ask, core_str_t *item) {
    return json_get_str(json_obj_get(ask->arguments, core_str_from_cstr("post")), item);
}

static bool posts_limit(const face_day_ask *ask, uint32_t *rows) {
    const json_value_t *given = json_obj_get(ask->arguments, core_str_from_cstr("limit"));
    int64_t limit = ROWS_PAGE_ROWS;
    if (given != NULL && (!json_get_i64(given, &limit) || limit < 1 || limit > ROWS_PAGE_ROWS)) return false;
    *rows = ask->rows < (uint64_t)limit ? ask->rows : limit & UINT8_MAX;
    return true;
}

static bool posts_asks(const face_day_ask *ask, posting_view_sheet_ask *sheet) {
    if (ask->look == &club_look_posting_one_post || ask->look == &club_look_posting_one_yes) return posts_one(ask, &sheet->item);
    return posts_limit(ask, &sheet->rows);
}

static uint8_t posts_list_of(const face_look *look) {
    if (look == &club_look_posting_planned_posts) return POSTING_VIEW_LIST_PLANNED;
    return look == &club_look_posting_not_sent_posts ? POSTING_VIEW_LIST_NOT_SENT : POSTING_VIEW_LIST_WAITING;
}

bool face_is_posts(const face_look *look) {
    return look == &club_look_posting_one_post || look == &club_look_posting_one_yes || look == &club_look_posting_waiting_posts ||
           look == &club_look_posting_waiting_count || look == &club_look_posting_key_store ||
           look == &club_look_posting_planned_posts || look == &club_look_posting_not_sent_posts;
}

static bool posts_collect(const posting_view_sheet_ask *sheet, const posting_sheets_viewer *viewer, const face_day_ask *ask, face_day_answer *answer) {
    posting_sheets_page page = {.viewer = viewer, .place = answer->place, .capacity = answer->capacity};
    const bool is_one = ask->look == &club_look_posting_one_post;
    const bool whole = is_one ? posting_view_collect_post(sheet, &page) : posting_view_collect_list(sheet, &page);
    answer->bytes = page.bytes;
    answer->before = page.before;
    answer->gone = page.gone;
    return whole;
}

bool face_reads_posts(const face_day_from *from, const face_day_ask *ask) {
    const posting_ask_access *access = posts_state_of(from, "editorial.posting_access", sizeof(posting_ask_access));
    if (!ask->owner || access == NULL) return false;
    return ask->viewer || posting_ask_role_of(access, ask->person) >= POSTING_ROLE_READER;
}

core_str_t face_posts_title(const face_day_from *from, const face_day_ask *ask, char room[POSTING_SHEETS_TITLE_BYTES]) {
    const posting_sheets_books books = {.posts = posts_state_of(from, "editorial.posts", sizeof(posts_state)),
                                        .content = posts_state_of(from, "posting.content", sizeof(posting_content_state))};
    if (books.posts == NULL || books.content == NULL || !face_reads_posts(from, ask)) return (core_str_t){0};
    return posting_sheets_title_of(&books, ask->after, room);
}

static bool posts_from_service(const publications_record *rec) {
    return rec->state == EDITORIAL_PUB_FAILED_STATE && (rec->http_status != 0u || rec->actor == EDITORIAL_PUB_ACTOR_WORKER);
}

static bool posts_is_refused(const void *context, const uint8_t number[EDITORIAL_ID_BYTES]) {
    const publications_book *pubs = context;
    for (uint32_t slot = 0u; slot < pubs->count && slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &pubs->records[slot];
        if (memcmp(rec->pub_id, number, EDITORIAL_ID_BYTES) != 0 && memcmp(rec->post_id, number, EDITORIAL_ID_BYTES) != 0) continue;
        if (posts_from_service(rec) && publications_text(pubs, rec).len > 0u) return true;
    }
    return false;
}

bool face_posts_refused(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return posts_is_refused(facts->pubs, post_id);
}

static posting_sheets_viewer posts_viewer(const posting_view_facts *facts, const posting_ask_access *access, uint32_t person) {
    return (posting_sheets_viewer){.access = access, .context = facts->pubs, .names = facts->drafting, .posts = facts->posts,
                                   .is_refused = posts_is_refused, .person = person, .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S,
                                   .goes = {.content = facts->content,
                                            .keys_gone = goes_out_keys_gone(facts->alerts),
                                            .held = {.alerts = facts->alerts, .follow = facts->follow, .channels = facts->pubs->channels,
                                                     .now_utc = facts->now_utc}}};
}

typedef struct posts_yes_line {
    core_str_t number;
    core_str_t yes;
    core_str_t words;
    core_str_t person;
    core_str_t why;
    int64_t moment;
    bool has_moment;
    uint8_t reserved[7];
} posts_yes_line;

static core_str_t posts_yes_person(const venue_people_people *people, core_str_t raw) {
    const core_str_t gone = core_str_from_cstr("a person who is no longer in the team list");
    uint64_t number = 0;
    uint32_t person;
    core_str_t name;
    if (raw.ptr == NULL || raw.len == 0u) return (core_str_t){0};
    if (!core_parse_u64(raw, &number) || number == 0u || number > UINT32_MAX) return gone;
    person = number & UINT32_MAX;
    if (people == NULL || !venue_people_active(people, person)) return gone;
    name = venue_people_name(people, person);
    return name.len > 0u ? name : gone;
}

static bool posts_yes_line_read(const rows_data *data, rows_place place, const venue_people_people *people, posts_yes_line *line) {
    char digits[ROWS_DIGITS_BYTES];
    const core_str_t moment_text = rows_data_text(data, place, core_str_from_cstr("at"), digits);
    const core_str_t why_text = rows_data_text(data, place, core_str_from_cstr("why"), digits);
    const core_str_t raw_person = rows_data_text(data, place, core_str_from_cstr("person"), digits);
    int64_t micros = 0;
    *line = (posts_yes_line){0};
    line->number = rows_data_text(data, place, core_str_from_cstr("id"), digits);
    line->yes = rows_data_text(data, place, core_str_from_cstr("yes"), digits);
    line->words = rows_data_text(data, place, core_str_from_cstr("yes_words"), digits);
    if (line->words.ptr == NULL || line->words.len == 0u) line->words = yes_sheet_words_of(line->yes);
    line->person = posts_yes_person(people, raw_person);
    line->has_moment = yes_sheet_moment_of(moment_text, &micros);
    line->moment = micros / 1000000;
    line->why = why_text.ptr != NULL && why_text.len > 0u ? why_text : (core_str_t){0};
    return line->number.ptr != NULL && line->yes.ptr != NULL;
}

static void posts_yes_fill(rows *builder, const void *subject) {
    const posts_yes_line *line = subject;
    rows_begin(builder, POSTING_SHEETS_SHAPE_APPROVAL);
    rows_text(builder, POSTING_SHEETS_APPROVAL_KEY_ID, line->number);
    rows_text(builder, POSTING_SHEETS_APPROVAL_KEY_YES, line->yes);
    rows_text(builder, YES_SHEET_KEY_YES_WORDS, line->words);
    if (line->person.len > 0u) rows_text(builder, POSTING_SHEETS_APPROVAL_KEY_PERSON, line->person);
    if (line->has_moment) rows_signed(builder, POSTING_SHEETS_APPROVAL_KEY_AT, line->moment);
    if (line->why.len > 0u) rows_text(builder, POSTING_SHEETS_APPROVAL_KEY_WHY, line->why);
}

static bool posts_yes_answer(const unsigned char *raw_place, const venue_people_people *people, uint32_t raw_bytes,
                             face_day_answer *answer) {
    rows_data data;
    rows_place row = {0};
    posts_yes_line line;
    rows_reply reply;
    if (!rows_data_open(&data, raw_place, raw_bytes, &yes_sheet_table)) return false;
    if (!rows_data_next(&data, &row) || !posts_yes_line_read(&data, row, people, &line)) return false;
    reply = (rows_reply){.fill = posts_yes_fill, .subject = &line, .table = &yes_sheet_table};
    return rows_collect(&reply, answer->place, answer->capacity, &answer->bytes);
}

__attribute__((noinline)) static bool posts_collect_yes(const face_day_from *from, const face_day_ask *ask,
                                                        const posting_view_facts *facts, face_day_answer *answer) {
    const venue_people_people *people = posts_state_of(from, "venue.people", sizeof(venue_people_people));
    unsigned char *raw_place = (unsigned char *)&from->scratch->posts;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint32_t raw_bytes = 0u;
    core_str_t item = {0};
    if (people == NULL || !posts_one(ask, &item)) return false;
    if (!yes_sheet_parse_id(item, post_id)) return true;
    const yes_sheet_ask yes_ask = {.posts = facts->posts, .content = facts->content, .post_id = post_id, .hides_person = ask->viewer};
    if (!yes_sheet_collect(&yes_ask, raw_place, sizeof from->scratch->posts & UINT32_MAX, &raw_bytes)) return false;
    if (raw_bytes == 0u) return true;
    return posts_yes_answer(raw_place, people, raw_bytes, answer);
}

static core_str_t posts_count_words(uint32_t count, char room[64]) {
    core_buf_t out;
    if (!core_buf_init(&out, room, 64u)) return (core_str_t){0};
    if (count == 1u) {
        core_buf_put_str(&out, core_str_from_cstr("1 post is waiting"));
    } else {
        core_buf_put_u64(&out, count);
        core_buf_put_str(&out, core_str_from_cstr(" posts are waiting"));
    }
    return core_buf_overflow(&out) ? (core_str_t){0} : core_buf_str(&out);
}

static void posts_count_fill(rows *builder, const void *subject) {
    const uint32_t *count = subject;
    char room[64];
    core_str_t text;
    if (builder == NULL || count == NULL || *count == 0u) return;
    text = posts_count_words(*count, room);
    if (text.len == 0u) return;
    rows_begin(builder, POSTING_WAITING_COUNT_SHAPE);
    rows_text_data(builder, POSTING_WAITING_COUNT_KEY_ID, core_str_from_cstr("waiting"));
    rows_unsigned_data(builder, POSTING_WAITING_COUNT_KEY_COUNT, *count);
    rows_text_data(builder, POSTING_WAITING_COUNT_KEY_TEXT, text);
}

static bool posts_may_approve(const face_day_from *from, const face_day_ask *ask, const posting_ask_access *access) {
    return !ask->viewer && face_reads_posts(from, ask) && posting_ask_is_approver(access, ask->person);
}

typedef struct posts_room {
    posting_view_facts facts;
    posting_sheets_viewer viewer;
} posts_room;

static bool posts_collect_count(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer, posts_room *room) {
    const posting_ask_access *access = posts_state_of(from, "editorial.posting_access", sizeof(posting_ask_access));
    uint32_t count = 0u;
    rows_reply reply = {.fill = posts_count_fill, .subject = &count};
    if (!ask->owner || access == NULL) return false;
    bool readable = face_posts_facts(from, ask->now_utc, &room->facts);
    if (!posts_may_approve(from, ask, access)) return true;
    if (!readable) return false;
    room->viewer = posts_viewer(&room->facts, access, ask->person);
    if (!posting_view_count_waiting(&room->facts, &from->scratch->posts, &room->viewer, &count)) return false;
    if (count == 0u) return true;
    return rows_collect(&reply, answer->place, answer->capacity, &answer->bytes);
}

bool face_shows_keys(const face_day_ask *ask) {
    return ask->owner && !ask->viewer && ask->keys != NULL && ask->keys->state != KEYCARD_NOT_KNOWN;
}

static void posts_keys_fill(rows *builder, const void *subject) {
    keycard_fill(builder, subject);
}

static bool posts_collect_keys(const face_day_ask *ask, face_day_answer *answer) {
    int64_t show;
    keycard_ask keys;
    rows_reply reply = {.fill = posts_keys_fill, .subject = &keys};
    if (!ask->owner || ask->viewer) return false;
    if (!json_get_i64(json_obj_get(ask->arguments, core_str_from_cstr("show")), &show)) return false;
    if (show < KEYCARD_SHOW_WRONG || show > KEYCARD_SHOW_NOW) return false;
    if (!face_shows_keys(ask)) return true;
    keys = *ask->keys;
    keys.show = show == KEYCARD_SHOW_WRONG ? KEYCARD_SHOW_WRONG : (show == KEYCARD_SHOW_FINE ? KEYCARD_SHOW_FINE : KEYCARD_SHOW_NOW);
    return rows_collect(&reply, answer->place, answer->capacity, &answer->bytes);
}

bool face_collect_posts(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    const posting_ask_access *access;
    posts_room room;
    posting_view_sheet_ask sheet;
    if (ask->look == &club_look_posting_key_store) return posts_collect_keys(ask, answer);
    if (ask->look == &club_look_posting_waiting_count) return posts_collect_count(from, ask, answer, &room);
    access = posts_state_of(from, "editorial.posting_access", sizeof(posting_ask_access));
    if (!ask->owner || access == NULL || !face_posts_facts(from, ask->now_utc, &room.facts)) return false;
    sheet = (posting_view_sheet_ask){.facts = &room.facts, .scratch = &from->scratch->posts, .item = ask->after, .list = posts_list_of(ask->look)};
    if (!posts_asks(ask, &sheet)) return false;
    if (!face_reads_posts(from, ask)) return true;
    if (ask->look == &club_look_posting_one_yes) return posts_collect_yes(from, ask, &room.facts, answer);
    room.viewer = posts_viewer(&room.facts, access, ask->person);
    room.viewer.only_looks = ask->viewer;
    return posts_collect(&sheet, &room.viewer, ask, answer);
}
