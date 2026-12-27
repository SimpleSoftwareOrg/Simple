#include "systems/posting/system/tests/posting_composed_kit.h"

#include <stdio.h>
#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_kit_checks.h"

static pictures_kit_list composed_kit_list;
static _Alignas(8) unsigned char composed_kit_room[sizeof(editorial_draft_wanted) + 64];

static void composed_kit_event_id(uint8_t out[EDITORIAL_ID_BYTES]) {
    posting_bench_id(out, 0x20u, APPROVAL_KIT_EVENT);
    posting_approval_mark_no_event(out);
}

void composed_kit_draft(ctest_t *test, uint8_t channel) {
    composed_kit_draft_for(test, channel, APPROVAL_KIT_START);
}

void composed_kit_draft_for(ctest_t *test, uint8_t channel, int64_t day_utc) {
    editorial_draft_wanted draft = {.event_start_utc = day_utc, .revision = 1, .editor = APPROVAL_KIT_PERSON,
                                    .text_bytes = 14, .channel = channel, .brand = 1, .image_count = 1, .lang = {'e', 'n'},
                                    .origin = EDITORIAL_ORIGIN_PERSON, .images = "poster", .actor = EDITORIAL_ORIGIN_PERSON};
    posting_bench_id(draft.post_id, 0x10u, APPROVAL_KIT_EVENT);
    composed_kit_event_id(draft.event_id);
    memcpy(composed_kit_room, &draft, sizeof draft);
    memcpy(composed_kit_room + sizeof draft, "Come and dance", 14);
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_DRAFT_WANTED, composed_kit_room, sizeof draft + 14u),
                 EVSTEP_DONE, __LINE__);
    posting_kit_true(test, approval_kit_post() != NULL, __LINE__);
}

evstep_rc composed_kit_picture(const char *address) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    composed_kit_event_id(event_id);
    pictures_kit_start(&composed_kit_list, event_id);
    if (address != NULL) pictures_kit_add(&composed_kit_list, "poster", address);
    return posting_bench_step(approval_kit_bench(), EDITORIAL_POST_IMAGES_SET, composed_kit_list.bytes, composed_kit_list.len);
}

pictures_kit_list *composed_kit_last(void) {
    return &composed_kit_list;
}

void composed_kit_schedule(ctest_t *test, int64_t due_utc) {
    char more[64];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)due_utc);
    posting_kit_true(test, approval_kit_approve(test), __LINE__);
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more), __LINE__);
    posting_kit_u64(test, approval_kit_post()->state, EDITORIAL_POST_SCHEDULED_STATE, __LINE__);
}
