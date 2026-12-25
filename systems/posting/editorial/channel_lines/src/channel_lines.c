#include "systems/posting/editorial/channel_lines/channel_lines.h"

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_route/posting_route.h"

static void put_number(posting_view_buf *buf, const char *label, uint64_t value) {
    posting_view_buf_cstr(buf, label);
    posting_view_buf_u64(buf, value);
}

static void put_prefixes(posting_view_buf *buf, const posting_content_state *content) {
    for (uint8_t channel = 1u; channel <= POSTING_CONTENT_CHANNELS_CAP; channel++) {
        core_str_t prefix = posting_route_prefix_of(&content->places, channel);
        if (prefix.len == 0u) continue;
        put_number(buf, "  picture prefix ch=", channel);
        posting_view_buf_cstr(buf, ": ");
        posting_view_buf_raw(buf, prefix.ptr, prefix.len);
        posting_view_buf_raw(buf, "\n", 1u);
    }
}

void channel_lines_put(posting_view_buf *buf, const posting_content_state *content) {
    posting_view_buf_cstr(buf, "channels:\n");
    for (uint32_t idx = 0u; idx < POSTING_CONTENT_CHANNELS_CAP; idx++) {
        const posting_content_channel *chan = &content->channels[idx];
        if (chan->has_desc == 0u && chan->has_set == 0u) continue;
        put_number(buf, "  ch=", idx + 1u); put_number(buf, " mode=", chan->mode);
        put_number(buf, " enabled=", chan->enabled); put_number(buf, " desc=", chan->has_desc);
        put_number(buf, " service=", chan->desc.service); put_number(buf, " ids=", content->places.channel_route_ids[idx].present);
        if (content->places.channel_account[idx] == EDITORIAL_ACCOUNT_TEST) posting_view_buf_cstr(buf, " account=TEST");
        posting_view_buf_raw(buf, "\n", 1u);
    }
    put_prefixes(buf, content);
}
