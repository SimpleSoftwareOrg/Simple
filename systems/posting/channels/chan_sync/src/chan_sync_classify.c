#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

static void fill_done_input(const chan_sync_channel *chan, const chan_sync_item *item, const outcall_done *event,
                            posting_media_done_input *input) {
    channels_done_arg arg;
    memcpy(&arg, event->done_arg, sizeof arg);
    memset(input, 0, sizeof *input);
    input->retry_after_s = event->retry_after_s;
    input->expires_in_s = arg.expires_in_s;
    input->operation = item->operation;
    input->http_status = event->http_status;
    input->step = item->step;
    input->attempts = event->attempts;
    input->outcome = event->outcome;
    input->flags = arg.flags;
    input->check_verdict = arg.check_verdict;
    input->remote_id_bytes = arg.remote_id_bytes;
    input->two_step = (chan->flags & EDITORIAL_CHAN_TWO_STEP) != 0 ? 1 : 0;
    input->retry_count = item->retry_count;
    memcpy(input->remote_id, arg.remote_id, POSTING_MEDIA_REMOTE_ID_MAX);
}

_Static_assert(sizeof(chan_sync_parsed_done) == sizeof(posting_media_done_output), "done output layout matches");

void chan_sync_classify_done(const chan_sync_channel *chan, const chan_sync_item *item, const outcall_done *event,
                             chan_sync_parsed_done *parsed) {
    posting_media_done_input input;
    posting_media_done_output output;
    if (chan == NULL || item == NULL || event == NULL || parsed == NULL) return;
    fill_done_input(chan, item, event, &input);
    posting_media_done_classify(&input, &output);
    memcpy(parsed, &output, sizeof *parsed);
}
