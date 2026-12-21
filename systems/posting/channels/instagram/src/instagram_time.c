#include "systems/posting/channels/instagram/src/instagram_part.h"

bool instagram_parse_iso_utc(core_str_t text, int64_t *utc_dest) {
    return posting_media_parse_iso_utc(text, utc_dest);
}
