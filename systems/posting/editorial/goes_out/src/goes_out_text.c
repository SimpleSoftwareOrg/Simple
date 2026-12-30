#include "systems/posting/editorial/goes_out/src/goes_out_internal.h"
#include "systems/posting/editorial/posting_length/posting_length.h"

enum {
    TEXT_BOT_MOST = 4096,
    TEXT_BOT_PICTURE_MOST = 1024,
    TEXT_BROADCAST_MOST = 7000,
    TEXT_BROADCAST_PICTURE_MOST = 768,
    TEXT_BUSINESS_MOST = 1500,
    TEXT_SOCIAL_FEED_MOST = 63206,
    TEXT_PHOTO_NET_MOST = 2200
};

static uint32_t said_or(uint32_t said, uint32_t otherwise) {
    return said > 0u ? said : otherwise;
}

static uint32_t least_of(uint32_t said, uint32_t most) {
    return said > 0u && said < most ? said : most;
}

static uint32_t limit_of(const editorial_channel_desc *desc, bool has_picture) {
    const uint32_t said = has_picture ? desc->caption_max_chars : desc->text_max_chars;
    switch (desc->service) {
    case GOES_OUT_SERVICE_BOT: return least_of(said, has_picture ? TEXT_BOT_PICTURE_MOST : TEXT_BOT_MOST);
    case GOES_OUT_SERVICE_BROADCAST:
        return said_or(said, has_picture ? TEXT_BROADCAST_PICTURE_MOST : TEXT_BROADCAST_MOST);
    case GOES_OUT_SERVICE_BUSINESS: return TEXT_BUSINESS_MOST;
    case GOES_OUT_SERVICE_SOCIAL_FEED: return said_or(said, TEXT_SOCIAL_FEED_MOST);
    case GOES_OUT_SERVICE_PHOTO_NET: return said_or(desc->caption_max_chars, said_or(desc->text_max_chars, TEXT_PHOTO_NET_MOST));
    default: return UINT32_MAX;
    }
}

static bool has_no_limit(const editorial_channel_desc *desc) {
    if (desc->service != GOES_OUT_SERVICE_BROADCAST && desc->service != GOES_OUT_SERVICE_SOCIAL_FEED) return false;
    return (desc->flags & EDITORIAL_CHAN_TEXT_UNLIMITED) != 0;
}

uint32_t goes_out_text_limit(const editorial_channel_desc *desc, bool has_picture) {
    return has_no_limit(desc) ? UINT32_MAX : limit_of(desc, has_picture);
}

bool goes_out_text_fits(const editorial_channel_desc *desc, core_str_t text, bool has_picture) {
    uint64_t units = 0u;
    if (!posting_length_units(desc->service, text, &units)) return false;
    return units <= goes_out_text_limit(desc, has_picture);
}
