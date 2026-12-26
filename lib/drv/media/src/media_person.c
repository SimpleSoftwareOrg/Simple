#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/media/src/media_internal.h"

static bool asks_for(const media_check *check, media_route route) {
    media_path path;
    return media_path_parse(check->fields.target.bytes, check->fields.target.len, &path) == route;
}

uint16_t media_person_status(media_check *check, bool reading) {
    webhead_site site = {.origin = check->site->origin, .token = check->site->token};
    webhead_signer signer = {.site = &site, .keys = check->head->keys, .now_utc = check->head->now_utc, .scratch = check->work->scratch,
                             .scratch_cap = sizeof check->work->scratch, .result = &check->work->result};
    webhead_asked asked = {.reading = reading, .page_itself = asks_for(check, MEDIA_ROUTE_PAGE),
                           .site_optional = asks_for(check, MEDIA_ROUTE_ITEM)};
    webhead_person person = {.email = check->request->email, .email_cap = sizeof check->request->email, .email_len = 0};
    uint16_t status = webhead_person_check(&check->fields, &signer, &asked, &person);
    check->request->email_len = person.email_len;
    return status;
}
