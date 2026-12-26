#include "lib/fmt/jdom/jdom.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/form_setup/src/form_setup_internal.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

static const char *const ACCOUNT_KEYS[3] = {"kind", "channel", "enabled"};
static const char ACCOUNT_HEX[] = "0123456789abcdef";

static void form_setup_put(form_setup_run *run, const char *text) {
    core_buf_put_str(&run->sentence, core_str_from_cstr(text));
}

static const char *form_setup_account_shape(const form_setup_run *run, editorial_channel_account *item) {
    static const form_setup_range channels = {"channel", 1u, EDITORIAL_CHANNELS_MAX};
    const json_value_t *enabled = args_value(&run->args, "enabled");
    uint64_t channel = 0u;
    bool is_test = false;
    if (form_setup_number(run, &channels, &channel) != FORM_SETUP_GIVEN || !posting_values_narrow_u8(channel, &item->channel)) {
        return "Refused: channel must be 1..16.\n";
    }
    if (!form_setup_only(run, ACCOUNT_KEYS, 3u)) return "Refused: test_account takes only channel and enabled.\n";
    if (enabled == NULL || !json_get_bool(enabled, &is_test)) {
        return "Refused: enabled must be true (the test bot) or false (the live bot).\n";
    }
    item->account = is_test ? EDITORIAL_ACCOUNT_TEST : EDITORIAL_ACCOUNT_LIVE;
    return NULL;
}

static bool form_setup_has_test_account(const form_setup_run *run, uint8_t channel) {
    const posting_content_channel *row = &run->content->channels[channel - 1u];
    return row->has_desc == 0u || (row->desc.mode == EDITORIAL_MODE_API && row->desc.service == CHANNELS_SERVICE_BOT);
}

static void form_setup_put_count(form_setup_run *run, uint32_t count, const char *what) {
    if (count == 0u) return;
    form_setup_put(run, " ");
    core_buf_put_u64(&run->sentence, count);
    form_setup_put(run, what);
}

static void form_setup_put_id(form_setup_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (size_t index = 0u; index < EDITORIAL_ID_BYTES; index++) {
        core_buf_put_char(&run->sentence, ACCOUNT_HEX[post_id[index] >> 4]);
        core_buf_put_char(&run->sentence, ACCOUNT_HEX[post_id[index] & 15u]);
    }
}

static bool form_setup_account_is_busy(form_setup_run *run, uint8_t channel) {
    posting_content_busy busy = posting_content_busy_of(run->content, channel);
    if (busy.scheduled + busy.under_way + busy.live == 0u) return false;
    form_setup_put(run, "Refused: nothing was changed. A channel keeps its bot while posts of it are under way.");
    form_setup_put_count(run, busy.scheduled, " waiting for their time.");
    form_setup_put_count(run, busy.under_way, " due, being sent, or with a lost answer.");
    form_setup_put_count(run, busy.live, " online before the event, or without an event.");
    form_setup_put(run, " Withdraw them, or wait until their events have begun; a post without an event has to be withdrawn."
                        " The first one: call show with post_id=");
    form_setup_put_id(run, busy.first_post);
    form_setup_put(run, ".\n");
    form_setup_refuse(run, FORM_SETUP_REASON_BUSY, core_buf_cstr(&run->sentence));
    return true;
}

static void form_setup_say_account(form_setup_run *run, const editorial_channel_account *item) {
    form_setup_put(run, "Channel ");
    core_buf_put_u64(&run->sentence, item->channel);
    form_setup_put(run, item->account == EDITORIAL_ACCOUNT_TEST
                            ? " posts with the TEST bot (key TELEGRAM_BOT_TOKEN_TEST). A post approved for the live bot needs a new approval.\n"
                            : " posts with the live bot (key TELEGRAM_BOT_TOKEN). A post approved for the test bot needs a new approval.\n");
}

void form_setup_apply_account(form_setup_run *run) {
    editorial_channel_account item = {0};
    const char *refusal = form_setup_account_shape(run, &item);
    if (refusal == NULL && item.account == EDITORIAL_ACCOUNT_TEST && !form_setup_has_test_account(run, item.channel)) {
        refusal = "Refused: only a Telegram channel (mode 1, service 1) has a test bot.\n";
    }
    if (refusal != NULL) {
        form_setup_refuse(run, FORM_SETUP_REASON_BAD_ARGS, refusal);
        return;
    }
    if (item.account != posting_route_account_of(&run->content->places, item.channel)) {
        if (form_setup_account_is_busy(run, item.channel) || !form_setup_emit_account(run->out, &item)) return;
    }
    form_setup_say_account(run, &item);
    form_setup_accept(run);
}
