#include "systems/posting/editorial/posting_setup/src/posting_setup_switch.h"

#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

void posting_setup_switch_put_answer(posting_view_buf *buf, const posting_setup_switch *facts) {
    const uint8_t before = posting_channel_mode_of(facts->said_before);
    const uint8_t after = posting_channel_mode_of(facts->said_after);
    channel_side_put_mode(buf, facts->said_after, facts->channel);
    if (after == before || before == 0) return;
    if (before == POSTING_CHANNEL_MODE_API) channel_side_put_due(buf, posting_setup_switch_count_due(facts));
    if (after != POSTING_CHANNEL_MODE_API) return;
    posting_setup_switch_put_going(buf, facts);
    posting_setup_switch_put_staying(buf, facts);
}
