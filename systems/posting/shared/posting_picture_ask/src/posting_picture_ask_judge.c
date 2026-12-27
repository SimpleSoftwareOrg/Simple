#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"

posting_picture_said posting_picture_ask_judge(bool is_answered, uint16_t status) {
    if (!is_answered) return POSTING_PICTURE_SAID_SILENT;
    if (status == 304u) return POSTING_PICTURE_SAID_SAME;
    if (status == 200u || status == 206u) return POSTING_PICTURE_SAID_REPLACED;
    if (status == 404u || status == 410u) return POSTING_PICTURE_SAID_MISSING;
    return POSTING_PICTURE_SAID_SILENT;
}
