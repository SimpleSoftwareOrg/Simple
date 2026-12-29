#include "apps/club/clubd/clubd_page_kept.h"

#include <string.h>

#include "apps/club/face/face_collect_money.h"
#include "apps/club/face/looks.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/money/money/view_month/view_month_sheet.h"

static const char *kept_name(const face_look *look) {
    if (look == &club_look_money_month) return "month";
    return look == &club_look_money_night_costs ? "night" : NULL;
}

static bool kept_word(const face_day_ask *ask, char *word) {
    const char *name = kept_name(ask->look);
    core_str_t text = {0};
    if (name == NULL || !ask->owner) return false;
    if (!json_get_str(json_obj_get(ask->arguments, core_str_from_cstr(name)), &text)) return false;
    if (text.len >= CLUBD_PAGE_KEPT_WORD) return false;
    memset(word, 0, CLUBD_PAGE_KEPT_WORD);
    memcpy(word, text.ptr, text.len);
    return true;
}

static uint32_t kept_absent(const face_day_from *from, const face_look *look) {
    uint32_t absent = 0;
    if (look != &club_look_money_month) return 0;
    for (uint32_t card = VIEW_MONTH_CARD_COSTS; card <= VIEW_MONTH_CARD_NIGHTS; card++) {
        if (!view_month_sheet_has(&from->scratch->month, card)) absent |= 1u << card;
    }
    return absent;
}

static void kept_answer(const clubd_page_kept *kept, uint32_t card, face_day_answer *answer) {
    answer->bytes = (kept->absent >> card & 1u) != 0 ? 0 : kept->bytes;
    memcpy(answer->place, kept->place, answer->bytes);
}

bool clubd_page_kept_collect(clubd_page_kept *kept, const face_day_from *from, const face_day_ask *ask, face_day_answer *answer) {
    char word[CLUBD_PAGE_KEPT_WORD];
    if (!kept_word(ask, word)) return face_collect_day(from, ask, answer);
    if (kept->look == ask->look && memcmp(kept->word, word, sizeof word) == 0 && kept->bytes <= answer->capacity) {
        kept_answer(kept, face_month_card(ask), answer);
        return true;
    }
    if (!face_collect_day(from, ask, answer) || answer->bytes > sizeof kept->place) return false;
    if (answer->bytes == 0) return true;
    memcpy(kept->place, answer->place, answer->bytes);
    memcpy(kept->word, word, sizeof word);
    kept->bytes = answer->bytes;
    kept->look = ask->look;
    kept->absent = kept_absent(from, ask->look);
    return true;
}

void clubd_page_kept_drop(clubd_page_kept *kept) {
    kept->look = NULL;
}
