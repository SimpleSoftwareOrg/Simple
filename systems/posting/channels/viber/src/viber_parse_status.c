#include <stddef.h>

#include "systems/posting/channels/viber/src/viber_parse_part.h"

enum {
    VIBER_STATUS_ROWS = 12
};

static const viber_status_row status_rows[VIBER_STATUS_ROWS] = {
    {VIBER_STATUS_OK, OUTCALL_OUTCOME_OK, ""},
    {VIBER_STATUS_INVALID_URL, OUTCALL_OUTCOME_REFUSED,
     "Viber says an address is not valid. Nothing went out. First check that the picture address opens."},
    {VIBER_STATUS_INVALID_TOKEN, OUTCALL_OUTCOME_UNAUTHORIZED, ""},
    {VIBER_STATUS_BAD_DATA, OUTCALL_OUTCOME_REFUSED,
     "Viber could not read the post. Nothing went out. Make the text simpler; if it happens again, report it."},
    {VIBER_STATUS_MISSING_DATA, OUTCALL_OUTCOME_REFUSED,
     "Viber says data is missing. Nothing went out. Check the text, the picture and the sender's member id."},
    {VIBER_STATUS_UNKNOWN_RECEIVER, OUTCALL_OUTCOME_REFUSED,
     "Viber does not know the sender. Nothing went out. Set a super admin's member id for the channel."},
    {VIBER_STATUS_NOT_SUBSCRIBED, OUTCALL_OUTCOME_REFUSED,
     "The sender does not follow the Viber channel. Nothing went out. Set a super admin's member id."},
    {VIBER_STATUS_BLOCKED, OUTCALL_OUTCOME_REFUSED,
     "Viber has blocked the channel. Nothing went out. First ask Viber support to unblock it."},
    {VIBER_STATUS_NO_ACCOUNT, OUTCALL_OUTCOME_UNAUTHORIZED, ""},
    {VIBER_STATUS_SUSPENDED, OUTCALL_OUTCOME_REFUSED,
     "Viber has suspended the channel. Nothing went out. First ask Viber support to lift it."},
    {VIBER_STATUS_NO_WEBHOOK, OUTCALL_OUTCOME_REFUSED,
     "Viber has no webhook for this channel. Nothing went out. First register one with set_webhook."},
    {VIBER_STATUS_TOO_MANY, OUTCALL_OUTCOME_LIMITED, ""},
};

const viber_status_row *viber_status_row_of(uint32_t code) {
    for (size_t index = 0; index < VIBER_STATUS_ROWS; index++) {
        if (status_rows[index].code == code) return &status_rows[index];
    }
    return NULL;
}
