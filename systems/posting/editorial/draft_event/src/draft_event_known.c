#include <stddef.h>

#include "systems/posting/editorial/draft_event/draft_event.h"

uint16_t drafting_known_cut_mask(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES]) {
    if (event == NULL) return 0;
    if (drafting_has_field_lengths(event)) return drafting_event_cut_mask(event);
    return drafting_cut_mask_for_lang(event, lang);
}

uint16_t drafting_known_used_fields(const drafting_event *event, draft_form_aim aim, uint8_t image_count, uint8_t *has_used) {
    if (!drafting_has_field_lengths(event)) {
        *has_used = 0u;
        return 0u;
    }
    *has_used = 1u;
    return drafting_used_fields(event, aim, image_count);
}
