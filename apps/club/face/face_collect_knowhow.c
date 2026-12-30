#include "apps/club/face/face_collect_knowhow.h"

#include "apps/club/face/looks.h"

enum { KNOW_ASKED_ALL, KNOW_ASKED_TO_READ, KNOW_ASKED_REST };

static knowhow_keep_read know_read(const face_day_from *from, const face_day_ask *ask) {
    return (knowhow_keep_read){.roles = from->state(from->context, "house.roles", sizeof(house_roles_book)),
                               .book = from->state(from->context, "knowhow.book", sizeof(knowhow_book)),
                               .text = from->state(from->context, "knowhow.text", sizeof(knowhow_text)),
                               .receipts = from->state(from->context, "knowhow.receipts", sizeof(knowhow_receipts)),
                               .scratch = &from->scratch->knowhow,
                               .now_utc = ask->now_utc,
                               .person = ask->person,
                               .looks = ask->viewer,
                               .may_press = ask->may_press && !ask->viewer,
                               .rows = (ask->rows < ROWS_PAGE_ROWS ? ask->rows : ROWS_PAGE_ROWS) & UINT8_MAX};
}

static bool know_to_read(const face_day_ask *ask, knowhow_keep_want *to_read) {
    const json_value_t *given = json_obj_get(ask->arguments, core_str_from_cstr("to_read"));
    int64_t value = 0;
    if (given == NULL) return true;
    if (!json_get_i64(given, &value)) return false;
    if (value == KNOW_ASKED_ALL) *to_read = KNOWHOW_KEEP_WANT_ALL;
    else if (value == KNOW_ASKED_TO_READ) *to_read = KNOWHOW_KEEP_WANT_TO_READ;
    else if (value == KNOW_ASKED_REST) *to_read = KNOWHOW_KEEP_WANT_REST;
    else return false;
    return true;
}

static bool know_list(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    knowhow_keep_read read = know_read(from, ask);
    if (!know_to_read(ask, &read.to_read)) return false;
    if (ask->after.len > 0) answer->gone = !knowhow_keep_list_before(&read, ask->after, &read.before);
    answer->before = read.before;
    return knowhow_keep_list_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

static bool know_article(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    knowhow_keep_read read = know_read(from, ask);
    core_str_t text = {0};
    if (!json_get_str(json_obj_get(ask->arguments, core_str_from_cstr("article")), &text)) return false;
    if (!knowhow_keep_from_text(text, &read)) read.article = 0;
    return knowhow_keep_article_collect(&read, answer->place, answer->capacity, &answer->bytes);
}

bool face_is_knowhow(const face_look *look) {
    return look == &club_look_knowhow_list || look == &club_look_knowhow_get;
}

bool face_collect_knowhow(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    return ask->look == &club_look_knowhow_list ? know_list(from, ask, answer) : know_article(from, ask, answer);
}

core_str_t face_knowhow_title(const face_day_from *from, const face_day_ask *ask) {
    knowhow_keep_read read = know_read(from, ask);
    if (!knowhow_keep_from_text(ask->after, &read)) return (core_str_t){0};
    return knowhow_keep_title(&read);
}
