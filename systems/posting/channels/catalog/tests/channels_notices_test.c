#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/catalog/channels_notices.h"

static bool takes(channels_notice_ended event) {
    _Alignas(8) unsigned char bytes[sizeof event];
    memcpy(bytes, &event, sizeof event);
    return evcat_values(&channels_notice_ended_entry, bytes, sizeof bytes) == EVCAT_VALID;
}

static void t_channels_notices_layout_and_numbers(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(channels_notice_ended), 24u);
    CHECK_EQ_U64(test, offsetof(channels_notice_ended, new_chat_id), 0u);
    CHECK_EQ_U64(test, offsetof(channels_notice_ended, number), 8u);
    CHECK_EQ_U64(test, offsetof(channels_notice_ended, http_status), 12u);
    CHECK_EQ_U64(test, offsetof(channels_notice_ended, result), 14u);
    CHECK_EQ_U64(test, offsetof(channels_notice_ended, why), 15u);
    CHECK_EQ_U64(test, offsetof(channels_notice_ended, stopped), 16u);
    CHECK_EQ_U64(test, CHANNELS_NOTICE_ENDED, 8227u);
    CHECK_EQ_U64(test, CHANNELS_SERVICE_NOTICE, 6u);
    CHECK_EQ_U64(test, CHANNELS_OP_NOTICE, 16u);
}

static void t_channels_notices_take_only_known_ends(ctest_t *test) {
    const channels_notice_ended good = {.number = 1u, .http_status = 200u, .result = CHANNELS_NOTICE_ARRIVED};
    channels_notice_ended wrong = good;
    CHECK(test, takes(good));
    wrong.result = 0u;
    CHECK(test, !takes(wrong));
    wrong.result = CHANNELS_NOTICE_UNSURE;
    wrong.why = CHANNELS_NOTICE_WHY_MAX;
    CHECK(test, takes(wrong));
    wrong.why = CHANNELS_NOTICE_WHY_MAX + 1u;
    CHECK(test, !takes(wrong));
    wrong = good;
    wrong.stopped = 1u;
    wrong.new_chat_id = INT64_MIN;
    CHECK(test, takes(wrong));
    wrong.stopped = 2u;
    CHECK(test, !takes(wrong));
    wrong = good;
    wrong.result = CHANNELS_NOTICE_UNSURE + 1u;
    CHECK(test, !takes(wrong));
}

CTEST_SUITE("channels_notices",
            {"layout_and_numbers", t_channels_notices_layout_and_numbers},
            {"take_only_known_ends", t_channels_notices_take_only_known_ends})
