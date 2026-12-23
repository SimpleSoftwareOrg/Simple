#include "systems/posting/channels/gbp/src/gbp_request_part.h"

gbp_req_reason gbp_req_add_button(posting_content_button *button, const posting_content_view *item, gbp_post_input *input) {
    if (item->is_written != 0) return GBP_REQ_OK;
    core_str_t base = posting_content_find_route_id(item, EDITORIAL_ROUTE_ID_OTHER);
    posting_content_button_of(base, item->event_slug, button);
    if (button->status == POSTING_CONTENT_BUTTON_NONE) return GBP_REQ_OK;
    if (button->status != POSTING_CONTENT_BUTTON_ADDRESS) return GBP_REQ_BAD_URL;
    input->cta_url = (core_str_t){button->address, button->len};
    return GBP_REQ_OK;
}

gbp_req_reason gbp_req_check_ended(const outcall_go *outgoing, const posting_content_view *item, int64_t now_us) {
    bool writes = outgoing->operation == CHANNELS_OP_SEND || outgoing->operation == CHANNELS_OP_EDIT;
    if (!writes || item == NULL || item->has_event_time == 0) return GBP_REQ_OK;
    return item->event_end_utc <= now_us / 1000000 ? GBP_REQ_BAD_TIME : GBP_REQ_OK;
}
