#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { PICTURE_SERVICES = 6, PICTURE_SERVICE_WITH_STORIES = 5 };

static const uint8_t PICTURES_OF_SERVICE[PICTURE_SERVICES] = {POSTING_APPROVAL_ANY_PICTURES, 1u, 1u, 1u, 1u, 10u};

uint8_t posting_approval_pictures_max(const posting_approval_pictures *pictures) {
    uint8_t most = POSTING_APPROVAL_ANY_PICTURES;
    if (pictures->service < PICTURE_SERVICES) most = PICTURES_OF_SERVICE[pictures->service];
    if (pictures->is_story != 0u && pictures->service == PICTURE_SERVICE_WITH_STORIES) most = 1u;
    return pictures->set_max != 0u && pictures->set_max < most ? pictures->set_max : most;
}

uint8_t posting_approval_pictures_why(const posting_approval_pictures *pictures) {
    if (pictures->named > posting_approval_pictures_max(pictures)) return POSTING_APPROVAL_PICTURES_OVER;
    return pictures->ready < pictures->named ? POSTING_APPROVAL_PICTURE_UNUSABLE : POSTING_APPROVAL_OK;
}
