#include "lib/view/screendoc/src/screendoc_internal.h"

static bool verbatim_from_data(const json_value_t *text) {
    return text != NULL && json_type(text) != JSON_STRING;
}

bool screendoc_text_stands(const json_value_t *part) {
    bool stands = false;
    if (!screendoc_is(part, "Text")) return true;
    const json_value_t *given = screendoc_get(part, "juiVerbatim");
    if (given == NULL) return !verbatim_from_data(screendoc_get(part, "text"));
    return json_get_bool(given, &stands) && stands;
}

void screendoc_verbatim(const screendoc_spot *spot) {
    if (screendoc_text_stands(spot->part->value)) return;
    screendoc_say(spot->judge, spot->where,
                  "needs \"juiVerbatim\":true, written so in the screen, because it shows words from the data. They must stand there sign for sign.");
}
