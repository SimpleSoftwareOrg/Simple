#include <string.h>

#include "systems/inbox/sources/hooks_in/src/hooks_in_internal.h"

bool hooks_in_parse_entry_obj(const hooks_in_book *book, hooks_in_parse_work *work, core_str_t body) {
    char key_room[HOOKS_IN_KEY_MAX_BYTES];
    jpull_tok_t key;
    memset(&work->entry, 0, sizeof work->entry);
    work->entry.saved_ended = work->ended;
    work->entry.saved_accepted = work->ended.accepted;
    work->entry.saved_items = work->items_seen;
    for (;;) {
        jpull_kind_t kind = hooks_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !hooks_in_save_key(&work->reader, key_room, &key)) return false;
        if (!hooks_in_handle_entry_key(book, work, &key, body)) return false;
    }
    return hooks_in_finalize_entry(book, work);
}

