#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"

enum { FUZZ_PAYLOAD_CAP = 16000, FUZZ_HEAD = 2 };

static venue_calendar_content_state holder;
static unsigned char payload[FUZZ_PAYLOAD_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void apply_one(uint8_t choice, uint32_t length) {
    const ev_selector *selector = &venue_calendar_content_module.selectors[0];
    uint16_t index = choice % selector->fold_count;
    ev_head head = {.len = length, .kind = selector->folds[index].kind};
    if (length < selector->folds[index].least) return;
    selector->folds[index].fold(&holder.content, &head, payload);
}

static core_str_t fuzz_djs[CALENDAR_DJS_COUNT_MAX];
static calendar_ticket_row fuzz_tickets[CALENDAR_TICKETS_MAX];
static calendar_image_row fuzz_images[CALENDAR_IMAGES_MAX];

static void select_all(const uint8_t event_id[16]) {
    (void)venue_calendar_content_of(&holder.content, event_id);
    (void)venue_calendar_content_djs(&holder.content, event_id, fuzz_djs, CALENDAR_DJS_COUNT_MAX);
    (void)venue_calendar_content_tickets(&holder.content, event_id, fuzz_tickets, CALENDAR_TICKETS_MAX);
    (void)venue_calendar_content_images(&holder.content, event_id, fuzz_images, CALENDAR_IMAGES_MAX);
    (void)venue_calendar_content_image_by_variant(&holder.content, event_id, "portrait");
    (void)venue_calendar_content_cut(&holder.content, event_id);
}

static void run_zero_tails(void) {
    const ev_selector *selector = &venue_calendar_content_module.selectors[0];
    uint8_t event_id[16] = {0};
    memset(&holder, 0, sizeof holder);
    memset(payload, 0, sizeof payload);
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        ev_head head = {.len = selector->folds[index].least, .kind = selector->folds[index].kind};
        selector->folds[index].fold(&holder.content, &head, payload);
    }
    select_all(event_id);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const ev_selector *selector = &venue_calendar_content_module.selectors[0];
    uint8_t event_id[16];
    uint32_t length;
    if (size <= FUZZ_HEAD) {
        run_zero_tails();
        return 0;
    }
    memset(&holder, 0, sizeof holder);
    memset(payload, 0, sizeof payload);
    length = (uint32_t)(size - FUZZ_HEAD > FUZZ_PAYLOAD_CAP ? FUZZ_PAYLOAD_CAP : size - FUZZ_HEAD);
    memcpy(payload, data + FUZZ_HEAD, length);
    if (data[1] == 0u) length = selector->folds[data[0] % selector->fold_count].least;
    apply_one(data[0], length);
    memcpy(event_id, payload, sizeof event_id);
    select_all(event_id);
    return 0;
}
