#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_content_desk/posting_content_desk.h"

static posting_content_state state;
static posting_content_view fuzz_view;
static posting_content_desk_data fuzz_desk;
static posting_content_button fuzz_button;
static posting_route_form fuzz_form;

static void posting_content_fuzz_button(const uint8_t *data, size_t size) {
    size_t split = size > 0 ? data[0] : 0;
    if (split + 1u > size) return;
    posting_content_button_of((core_str_t){(const char *)data + 1u, split},
                              (core_str_t){(const char *)data + 1u + split, size - 1u - split}, &fuzz_button);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const ev_selector *sel = &posting_content_module.selectors[0];
    size_t offset = 0;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    memset(&state, 0, sizeof state);
    while (offset + 2 <= size) {
        uint8_t idx = data[offset] % sel->fold_count;
        uint8_t len = data[offset + 1];
        const ev_fold *fold = &sel->folds[idx];
        ev_head head;
        offset += 2;
        if (offset + len > size) break;
        if (len >= fold->least) {
            memset(&head, 0, sizeof head);
            head.len = len;
            head.kind = fold->kind;
            head.time_us = 1800000000000000LL;
            fold->fold(&state, &head, data + offset);
        }
        offset += len;
    }
    memset(pub_id, 0, sizeof pub_id);
    if (size >= sizeof pub_id) memcpy(pub_id, data, sizeof pub_id);
    (void)posting_content_lookup(&state, pub_id, &fuzz_view);
    (void)posting_content_desk_facts(&state, pub_id, &fuzz_desk);
    (void)posting_content_post_form_of(&state, pub_id, &fuzz_form);
    (void)posting_content_counts_of(&state);
    posting_content_fuzz_button(data, size);
    return 0;
}
