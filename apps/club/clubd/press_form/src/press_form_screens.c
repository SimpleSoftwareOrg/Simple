#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

static void screens_say_try(core_buf_t *words, const screenbook_found *held, bool stands) {
    press_form_say(words, "Try ");
    core_buf_put_u64(words, held->number);
    press_form_say(words, held->version->kind == SCREENBOOK_PAGE ? " of the page " : " of the block ");
    core_buf_put_str(words, held->name);
    press_form_say(words, stands ? " takes the place of what stands now." : " is new.");
    press_form_say(words, "\nEverybody who may open it sees it so at once.");
    if (held->reason.len == 0) return;
    press_form_say(words, "\nWhy: ");
    core_buf_put_str(words, held->reason);
}

static bool screens_find_try(const press_form_looking *looking, const screenbook_book *book, screenbook_found *held) {
    const screenbook_asker asker = {.person = looking->person, .owner = true};
    uint64_t number = 0;
    if (book == NULL || !json_get_u64(json_obj_get(looking->args, core_str_from_cstr("number")), &number) || number > UINT32_MAX) {
        return press_form_look_refuse(looking, "The tries cannot be read now. Nothing changed.");
    }
    if (screenbook_a_try(book, number & UINT32_MAX, &asker, held)) return true;
    return press_form_look_refuse(looking, "This try does not wait any more: it was kept or thrown away. Nothing changed.");
}

bool press_form_keep_look(const press_form_looking *looking) {
    press_form_room *room = looking->room;
    const screenbook_book *book = clubd_page_state(looking->memory, screenbook_state_name, sizeof(screenbook_book));
    screenbook_found held;
    screenbook_found stands;
    if (!screens_find_try(looking, book, &held)) return false;
    const screenbook_name name = {.name = held.name, .whose = held.version->whose, .kind = held.version->kind};
    bool stored = screenbook_now(book, &name, &stands);
    if (held.version->made_from != stands.number) {
        return press_form_look_refuse(looking, "Something newer stands meanwhile, and this try was made from an older one. Nothing changed.");
    }
    screens_say_try(&room->words, &held, stored || held.version->standard != 0);
    press_form_say(&room->sets, "{\"confirm\":true,\"seen\":");
    core_buf_put_u64(&room->sets, stands.number);
    press_form_say(&room->sets, "}");
    return !core_buf_overflow(&room->words) && !core_buf_overflow(&room->sets);
}
