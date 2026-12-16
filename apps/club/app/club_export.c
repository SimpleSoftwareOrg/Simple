#include "apps/club/app/club_app.h"
#include "apps/club/app/club_house.h"

uint8_t club_export_make(const void *context, const exports_ask *ask, exports_text *text) {
    house_export_ask wanted = {.case_id = ask->case_id, .editor = ask->editor};
    house_export made = house_export_make(&wanted, text->bytes, text->capacity);
    (void)context;
    text->len = made.len;
    return made.outcome;
}
