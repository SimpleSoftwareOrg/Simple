#include "systems/posting/editorial/notice_setup/src/notice_setup_internal.h"

static const char NO_KEY[] = "It was not sent: the key of the bot for the staff chat is missing on the server, or it is the key of the bot "
                             "that posts. The staff group needs a bot of its own.";

static const char *const ENDS[CHANNELS_NOTICE_WHY_MAX + 1] = {
    [CHANNELS_NOTICE_WHY_NONE] = "It arrived.",
    [CHANNELS_NOTICE_WHY_OFF] = "It was not sent: the messages were switched off or the chat was changed.",
    [CHANNELS_NOTICE_WHY_LATE] = "It was not sent: it had waited too long.",
    [CHANNELS_NOTICE_WHY_TEXT] = "It was not sent: its text could not be written.",
    [CHANNELS_NOTICE_WHY_BUSY] = "It was not sent: too many calls were waiting.",
    [CHANNELS_NOTICE_WHY_NO_KEY] = NO_KEY,
    [CHANNELS_NOTICE_WHY_KEY] = "It was not sent: the key of the bot was refused. Give the server a new key.",
    [CHANNELS_NOTICE_WHY_CHAT] = "It was not sent: the bot may not write in this chat, or the number is wrong. Add the bot to the group.",
    [CHANNELS_NOTICE_WHY_TOO_MANY] = "It was not sent: the service asked to wait.",
    [CHANNELS_NOTICE_WHY_REFUSED] = "It was not sent: the service refused it.",
    [CHANNELS_NOTICE_WHY_NOT_REACHED] = "It was not sent: the service could not be reached.",
    [CHANNELS_NOTICE_WHY_NO_ANSWER] = "It may not have arrived: no answer came. It is not sent again.",
    [CHANNELS_NOTICE_WHY_UNREADABLE] = "It may not have arrived: the answer could not be read. It is not sent again.",
    [CHANNELS_NOTICE_WHY_OTHER_CHAT] = "It may be in another chat: the answer names a different one. Look into the chat, then check the number.",
    [CHANNELS_NOTICE_WHY_NOT_A_GROUP] = "It went to a chat that is no private group. Look into the chat, then set the staff group.",
    [CHANNELS_NOTICE_WHY_MOVED] = "It was not sent: the group has a new number.",
    [CHANNELS_NOTICE_WHY_KEY_WAITS] = "It was not sent: the key store is locked or cannot be reached.",
};

void notice_setup_put_end(posting_view_buf *buf, const notices_facts *facts) {
    const notices_state *state = facts->state;
    if (state->is_waiting != 0u) {
        posting_view_buf_cstr(buf, notices_in_flight(state, facts->now_us) ? "It is on its way.\n" : ENDS[CHANNELS_NOTICE_WHY_NO_ANSWER]);
        if (!notices_in_flight(state, facts->now_us)) posting_view_buf_cstr(buf, "\n");
        return;
    }
    if (state->last_result == 0u || state->last_why > CHANNELS_NOTICE_WHY_MAX) return;
    posting_view_buf_cstr(buf, ENDS[state->last_why]);
    if (state->last_result == CHANNELS_NOTICE_NOT_SENT && state->settings.enabled != 0u) {
        posting_view_buf_cstr(buf, " Simple tries again later.");
    }
    posting_view_buf_cstr(buf, "\n");
}

static void put_new_number(posting_view_buf *buf, int64_t chat_id) {
    if (chat_id >= 0) return;
    posting_view_buf_cstr(buf, "The service names the new number -");
    posting_view_buf_u64(buf, (uint64_t)-chat_id);
    posting_view_buf_cstr(buf, ". Simple does not follow it: set it as chat if it is your staff group.\n");
}

void notice_setup_put_stop(posting_view_buf *buf, const notices_state *state, const editorial_notices_set *settings) {
    if (state->stop_why == 0u || settings->enabled != 0u) return;
    if (state->comes_back != NOTICES_STAYS_OFF && state->key_lacking != 0u) {
        posting_view_buf_cstr(buf, "Simple switched the messages off after the last one. They come on by themselves once the key is in the key store.\n");
        return;
    }
    posting_view_buf_cstr(buf, "Simple switched the messages off after the last one. Repair the reason below, then switch them on again.\n");
    put_new_number(buf, state->new_chat_id);
}

static bool goes_on(const notices_state *state, const editorial_notices_set *settings) {
    return state->is_started != 0u && state->settings.enabled != 0u && settings->enabled != 0u &&
           state->settings.chat_id == settings->chat_id;
}

void notice_setup_put_first(posting_view_buf *buf, const notices_state *state, const editorial_notices_set *settings) {
    if (goes_on(state, settings)) return;
    posting_view_buf_cstr(buf, "First goes one message without any alert: \"");
    posting_view_buf_cstr(buf, notices_first_text());
    posting_view_buf_cstr(buf, "\" Alerts follow only after the service confirms that it is in this chat and that the chat is a private group.\n");
}
