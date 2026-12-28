#include "systems/posting/editorial/posting_setup/src/posting_setup_switch.h"

#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

static const char SWITCH_IS_OFF[] = "Publishing is switched off on this channel now. To switch it on call switch_set: it shows first what goes out.\n";

void posting_setup_switch_put_answer(posting_view_buf *buf, const posting_setup_switch *facts) {
    const uint8_t before = posting_channel_mode_of(facts->said_before);
    const uint8_t after = posting_channel_mode_of(facts->said_after);
    channel_side_put_mode(buf, facts->said_after, facts->channel);
    if (before == 0) return;
    if (after == before) {
        if (facts->is_shut != 0 && after == POSTING_CHANNEL_MODE_API) posting_view_buf_cstr(buf, SWITCH_IS_OFF);
        return;
    }
    if (before == POSTING_CHANNEL_MODE_API) channel_side_put_due(buf, posting_setup_switch_count_due(facts));
    if (after != POSTING_CHANNEL_MODE_API) return;
    posting_view_buf_cstr(buf, SWITCH_IS_OFF);
    posting_setup_switch_put_going(buf, facts);
    posting_setup_switch_put_staying(buf, facts);
}
