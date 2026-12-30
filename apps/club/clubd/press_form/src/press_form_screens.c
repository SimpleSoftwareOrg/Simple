#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/blockpage/words/blockpage_words.h"
#include "systems/front/system/front_needs.h"

static bool screens_page_need(clubd_screens_room *screens, const screenbook_found *held, screenblock_need *need) {
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    clubd_screens_desk_in(screens, &desk, &room, &scratch);
    const screenfile_page *page = screenfile_page_read(&desk, &(screenfile_ask){.name = held->name, .text = held->text});
    if (page != NULL) *need = page->need;
    return page != NULL;
}

static bool screens_in_force(const may_areas *areas, const screenblock_need *need) {
    const bool any = need->rule == SCREENBLOCK_ANY;
    for (uint32_t index = 0; index < need->term_count; index++) {
        const may_area *area = may_area_of(areas, need->terms[index].area);
        if ((area != NULL && area->armed != 0) == any) return any;
    }
    return !any;
}

static bool screens_say_terms(core_buf_t *words, const may_areas *areas, const screenblock_need *need, bool in_force) {
    uint32_t said = 0;
    for (uint32_t index = 0; index < need->term_count; index++) {
        const may_area *area = may_area_of(areas, need->terms[index].area);
        if (area == NULL) return false;
        if ((area->armed != 0) != in_force) continue;
        if (said > 0) press_form_say(words, need->rule == SCREENBLOCK_ANY ? " or to " : " and to ");
        press_form_say(words, need->terms[index].level == SCREENBLOCK_CHANGE ? "change " : "see ");
        press_form_say(words, area->name);
        said++;
    }
    return said > 0;
}

bool press_form_say_rights(core_buf_t *words, const may_areas *areas, const screenblock_need *need) {
    const bool in_force = screens_in_force(areas, need);
    press_form_say(words, in_force ? "\nWhoever has the right to " : "\nNobody can open it yet, not even an owner: the right to ");
    if (!screens_say_terms(words, areas, need, in_force)) return false;
    press_form_say(words, in_force ? " may open it and sees it so at once." : " is not in use.");
    return true;
}

static bool screens_say_who(clubd_screens_room *screens, core_buf_t *words, const screenbook_found *held) {
    screenblock_need need = {0};
    if (held->version->kind != SCREENBOOK_PAGE) {
        press_form_say(words, "\nEverybody who may open a page with it sees it so at once.");
        return true;
    }
    if (!screens_page_need(screens, held, &need)) return false;
    if (need.kind == SCREENBLOCK_AREA) return press_form_say_rights(words, front_needs.areas, &need);
    press_form_say(words, need.kind == SCREENBLOCK_OWNER ? "\nOnly owners may open it. They see it so at once."
                                                         : "\nEverybody on the list may open it and sees it so at once.");
    return true;
}

static core_str_t screens_title(clubd_screens_room *screens, const screenbook_found *held) {
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    const screenfile_ask ask = {.name = held->name, .text = held->text};
    clubd_screens_desk_in(screens, &desk, &room, &scratch);
    if (held->version->kind == SCREENBOOK_PAGE) {
        const screenfile_page *page = screenfile_page_read(&desk, &ask);
        return page == NULL ? (core_str_t){0} : core_str_from_cstr(page->address.title);
    }
    const screenfile_block *block = screenfile_block_read(&desk, &ask);
    return block == NULL ? (core_str_t){0} : core_str_from_cstr(block->row.title);
}

static void screens_say_which(clubd_screens_room *screens, core_buf_t *words, const screenbook_found *held) {
    core_str_t title = screens_title(screens, held);
    if (!blockpage_says(title)) title = held->name;
    press_form_say(words, held->version->kind == SCREENBOOK_PAGE ? "page \"" : "block \"");
    blockpage_clean(words, title, title.len);
    core_buf_put_char(words, '"');
}

static void screens_say_why(core_buf_t *words, const screenbook_found *held) {
    if (held->reason.len == 0) return;
    press_form_say(words, "\nWhy: ");
    blockpage_clean(words, held->reason, held->reason.len);
}

static bool screens_say_try(clubd_screens_room *screens, core_buf_t *words, const screenbook_found *held, bool stands) {
    press_form_say(words, stands ? "This try of the " : "The ");
    screens_say_which(screens, words, held);
    press_form_say(words, stands ? " takes the place of what everybody has now." : " is new.");
    if (!screens_say_who(screens, words, held)) return false;
    screens_say_why(words, held);
    return true;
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

bool press_form_drop_look(const press_form_looking *looking) {
    core_buf_t *words = &looking->room->words;
    const screenbook_book *book = clubd_page_state(looking->ports, screenbook_state_name, sizeof(screenbook_book));
    screenbook_found held;
    if (!screens_find_try(looking, book, &held)) return false;
    press_form_say(words, "This try of the ");
    screens_say_which(looking->screens, words, &held);
    press_form_say(words, " goes away for good. What everybody sees now stays as it is.");
    screens_say_why(words, &held);
    return !core_buf_overflow(words);
}

bool press_form_keep_look(const press_form_looking *looking) {
    press_form_room *room = looking->room;
    const screenbook_book *book = clubd_page_state(looking->ports, screenbook_state_name, sizeof(screenbook_book));
    screenbook_found held;
    screenbook_found stands;
    if (!screens_find_try(looking, book, &held)) return false;
    const screenbook_name name = {.name = held.name, .whose = held.version->whose, .kind = held.version->kind};
    bool stored = screenbook_now(book, &name, &stands);
    if (held.version->made_from != stands.number) {
        return press_form_look_refuse(looking, "Something newer stands meanwhile, and this try was made from an older one. Nothing changed.");
    }
    if (!screens_say_try(looking->screens, &room->words, &held, stored || held.version->standard != 0)) {
        return press_form_look_refuse(looking, "Who may open this page cannot be read now, so it cannot be kept. Nothing changed.");
    }
    press_form_say(&room->sets, "{\"confirm\":true,\"seen\":");
    core_buf_put_u64(&room->sets, stands.number);
    press_form_say(&room->sets, "}");
    return !core_buf_overflow(&room->words) && !core_buf_overflow(&room->sets);
}
