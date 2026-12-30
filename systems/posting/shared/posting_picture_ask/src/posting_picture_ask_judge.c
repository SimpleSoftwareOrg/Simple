#include "lib/fmt/httpdef/httpdef.h"
#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"

posting_picture_said posting_picture_ask_judge(bool is_answered, uint16_t status) {
    if (!is_answered) return POSTING_PICTURE_SAID_SILENT;
    if (status == HTTP_STATUS_NOT_MODIFIED) return POSTING_PICTURE_SAID_SAME;
    if (status == HTTP_STATUS_OK || status == HTTP_STATUS_PARTIAL_CONTENT) return POSTING_PICTURE_SAID_REPLACED;
    if (status == HTTP_STATUS_NOT_FOUND || status == HTTP_STATUS_GONE) return POSTING_PICTURE_SAID_MISSING;
    return POSTING_PICTURE_SAID_SILENT;
}
