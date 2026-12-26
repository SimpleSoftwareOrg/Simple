#include "apps/club/face/face_collect_posts.h"

#include "apps/club/face/looks.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"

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
    return ask->look == &club_look_posting_one_post ? posts_one(ask, &sheet->item) : posts_limit(ask, &sheet->rows);
}

static uint8_t posts_list_of(const face_look *look) {
    if (look == &club_look_posting_planned_posts) return POSTING_VIEW_LIST_PLANNED;
    return look == &club_look_posting_not_sent_posts ? POSTING_VIEW_LIST_NOT_SENT : POSTING_VIEW_LIST_WAITING;
}

bool face_is_posts(const face_look *look) {
    return look == &club_look_posting_one_post || look == &club_look_posting_waiting_posts || look == &club_look_posting_planned_posts ||
           look == &club_look_posting_not_sent_posts;
}

static bool posts_collect(const posting_view_sheet_ask *sheet, const face_day_ask *ask, face_day_answer *answer) {
    posting_sheets_page page = {.place = answer->place, .capacity = answer->capacity};
    const bool is_one = ask->look == &club_look_posting_one_post;
    const bool whole = is_one ? posting_view_collect_post(sheet, &page) : posting_view_collect_list(sheet, &page);
    answer->bytes = page.bytes;
    answer->before = page.before;
    answer->gone = page.gone;
    return whole;
}

bool face_reads_posts(const face_day_from *from, const face_day_ask *ask) {
    const posting_ask_access *access = posts_state_of(from, "editorial.posting_access", sizeof(posting_ask_access));
    return ask->owner && access != NULL && posting_ask_role_of(access, ask->person) >= POSTING_ROLE_READER;
}

core_str_t face_posts_title(const face_day_from *from, const face_day_ask *ask, char room[POSTING_SHEETS_TITLE_BYTES]) {
    const posting_sheets_books books = {.posts = posts_state_of(from, "editorial.posts", sizeof(posts_state)),
                                        .content = posts_state_of(from, "posting.content", sizeof(posting_content_state))};
    if (books.posts == NULL || books.content == NULL || !face_reads_posts(from, ask)) return (core_str_t){0};
    return posting_sheets_title_of(&books, ask->after, room);
}

bool face_collect_posts(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    const bool access_there = posts_state_of(from, "editorial.posting_access", sizeof(posting_ask_access)) != NULL;
    const posting_view_facts facts = posts_facts(from, ask->now_utc);
    posting_view_sheet_ask sheet = {.facts = &facts, .scratch = &from->scratch->posts, .item = ask->after, .list = posts_list_of(ask->look)};
    if (!ask->owner || !access_there || !posts_first_there(&facts) || !posts_last_there(&facts)) return false;
    if (!posts_asks(ask, &sheet)) return false;
    if (!face_reads_posts(from, ask)) return true;
    return posts_collect(&sheet, ask, answer);
}
