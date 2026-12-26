#include <stddef.h>

#include "lib/view/face/src/face_internal.h"

const face_look *face_look_of(const face_book *book, core_str_t read) {
    if (book == NULL || book->looks == NULL) return NULL;
    for (uint32_t index = 0; index < book->look_count; index++) {
        if (core_str_eq(core_str_from_cstr(book->looks[index].read), read)) return &book->looks[index];
    }
    return NULL;
}

static const face_action *face_action_of(const face_book *book, const char *name) {
    for (uint32_t index = 0; index < book->action_count; index++) {
        if (face_same(book->actions[index].name, name)) return &book->actions[index];
    }
    return NULL;
}

static face_fault face_look_joined(const face_book *book, const face_look *look, core_arena_t *arena) {
    const face_action *action = NULL;
    face_fault fault = face_look_check(look);
    if (fault != FACE_SOUND) return fault;
    action = face_action_of(book, look->read);
    if (action == NULL) return FACE_LOOK_UNKNOWN;
    if (!action->read_only) return FACE_LOOK_CHANGES;
    return look->class == FACE_NEVER ? FACE_SOUND : face_schema_check(look, action->schema, arena);
}

static face_fault face_deed_joined(const face_book *book, const char *deed) {
    const face_action *action = face_action_of(book, deed);
    if (action == NULL) return FACE_DEED_UNKNOWN;
    return action->read_only ? FACE_DEED_LOOKS : FACE_SOUND;
}

static uint32_t face_rows_of(const face_book *book, const char *action) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < book->look_count; index++) {
        if (face_same(book->looks[index].read, action)) count++;
    }
    for (uint32_t index = 0; index < book->deed_count; index++) {
        if (face_same(book->deeds[index], action)) count++;
    }
    return count;
}

static bool face_book_there(const face_book *book) {
    if (book == NULL || (book->looks == NULL && book->look_count > 0) || (book->deeds == NULL && book->deed_count > 0)) return false;
    return book->actions != NULL && book->action_count > 0;
}

static face_fault face_actions_covered(const face_book *book, const char **name) {
    for (uint32_t index = 0; index < book->action_count; index++) {
        uint32_t count = face_rows_of(book, book->actions[index].name);
        *name = book->actions[index].name;
        if (count != 1) return count == 0 ? FACE_ACTION_FORGOTTEN : FACE_ACTION_TWICE;
    }
    *name = NULL;
    return FACE_SOUND;
}

face_fault face_book_check(const face_book *book, core_arena_t *arena, const char **name) {
    if (name == NULL || arena == NULL || !face_book_there(book)) return FACE_LOOK_BROKEN;
    for (uint32_t index = 0; index < book->look_count; index++) {
        face_fault fault = face_look_joined(book, &book->looks[index], arena);
        *name = book->looks[index].read;
        if (fault != FACE_SOUND) return fault;
    }
    for (uint32_t index = 0; index < book->deed_count; index++) {
        face_fault fault = face_deed_joined(book, book->deeds[index]);
        *name = book->deeds[index];
        if (fault != FACE_SOUND) return fault;
    }
    return face_actions_covered(book, name);
}
