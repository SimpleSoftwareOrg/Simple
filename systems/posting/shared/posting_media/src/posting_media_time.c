#include "lib/fmt/eutime/eutime.h"
#include "systems/posting/shared/posting_media/posting_media.h"

bool posting_media_parse_iso_utc(core_str_t text, int64_t *utc_dest) {
    return eutime_utc_read(text, utc_dest);
}
