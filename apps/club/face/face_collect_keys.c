#include "apps/club/face/face_collect_keys.h"

#include "lib/base/core/parse.h"

#include "apps/club/face/keycard/keycard.h"
#include "apps/club/face/looks.h"

bool face_shows_keys(const face_day_ask *ask) {
    return ask->owner && !ask->viewer && ask->keys != NULL && ask->keys->state != KEYCARD_NOT_KNOWN;
}

bool face_is_keys(const face_look *look) {
    return look == &club_look_posting_key_store;
}

static void keys_fill(rows *builder, const void *subject) {
    keycard_fill(builder, subject);
}

bool face_collect_keys(const face_day_ask *ask, face_day_answer *answer) {
    int64_t show;
    keycard_ask keys;
    rows_reply reply = {.fill = keys_fill, .subject = &keys};
    if (!ask->owner || ask->viewer) return false;
    if (!json_get_i64(json_obj_get(ask->arguments, core_str_from_cstr("show")), &show)) return false;
    if (show < KEYCARD_SHOW_WRONG || show > KEYCARD_SHOW_NOW) return false;
    if (!face_shows_keys(ask)) return true;
    keys = *ask->keys;
    keys.show = show == KEYCARD_SHOW_WRONG ? KEYCARD_SHOW_WRONG : (show == KEYCARD_SHOW_FINE ? KEYCARD_SHOW_FINE : KEYCARD_SHOW_NOW);
    return rows_collect(&reply, answer->place, answer->capacity, &answer->bytes);
}
