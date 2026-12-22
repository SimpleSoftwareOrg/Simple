#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

static posting_content_state lines_images_state;
static pictures_kit_list lines_images_list;
static char lines_images_text[2048];

static const char LINES_IMAGES_NAMES[EDITORIAL_IMAGES_BYTES] = {
    [0] = 's', [1] = 'q', [2] = 'u', [3] = 'a', [4] = 'r', [5] = 'e', [32] = 'w', [33] = 'i', [34] = 'd', [35] = 'e',
    [64] = 's', [65] = 't', [66] = 'o', [67] = 'r', [68] = 'y'};

static void lines_images_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&lines_images_state, &head, payload);
    }
}

static void lines_images_base(const char *text) {
    unsigned char room[sizeof(editorial_image_base_set) + 64];
    editorial_image_base_set base = {.base_bytes = 0};
    size_t len = strlen(text);
    memcpy(&base.base_bytes, &len, sizeof base.base_bytes);
    memcpy(room, &base, sizeof base);
    memcpy(room + sizeof base, text, len);
    lines_images_fold(EDITORIAL_IMAGE_BASE_SET, room, (uint32_t)(sizeof base + len));
}

static void lines_images_start(bool has_event) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    memset(&lines_images_state, 0, sizeof lines_images_state);
    pictures_kit_id(event_id, 1, has_event);
    pictures_kit_start(&lines_images_list, event_id);
    pictures_kit_add(&lines_images_list, "square", "https://media.example.test/p/one.jpg");
    pictures_kit_add(&lines_images_list, "square", "https://media.example.test/p/later.jpg");
    pictures_kit_add(&lines_images_list, "wide", "https://media.example.test/pa.jpg");
    lines_images_fold(has_event ? POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET : EDITORIAL_POST_IMAGES_SET, lines_images_list.bytes,
                      lines_images_list.len);
}

static bool lines_images_read(const char *want) {
    posting_view_buf buf = {.data = lines_images_text, .cap = sizeof lines_images_text};
    uint8_t event_id[EDITORIAL_ID_BYTES];
    memcpy(event_id, lines_images_list.bytes, sizeof event_id);
    posting_lines_append_images(&buf, &lines_images_state, event_id, (core_str_t){LINES_IMAGES_NAMES, sizeof LINES_IMAGES_NAMES});
    return !buf.overflow && buf.used == strlen(want) && memcmp(lines_images_text, want, buf.used) == 0;
}

static void t_lines_images_calendar_reads_as_before(ctest_t *test) {
    lines_images_start(true);
    CHECK(test, lines_images_read("image: square (no address)\nimage: wide (no address)\nimage: story (no address)\n"));
    lines_images_base("https://media.example.test/p");
    CHECK(test, lines_images_read("image: square https://media.example.test/p/one.jpg\nimage: wide (no address)\n"
                                  "image: story (no address)\n"));
    lines_images_base("https://media.example.test/");
    CHECK(test, lines_images_read("image: square https://media.example.test/p/one.jpg\n"
                                  "image: wide https://media.example.test/pa.jpg\nimage: story (no address)\n"));
    lines_images_base("https://other.example.test/");
    CHECK(test, lines_images_read("image: square (no address)\nimage: wide (no address)\nimage: story (no address)\n"));
    lines_images_base("");
    CHECK(test, lines_images_read("image: square (no address)\nimage: wide (no address)\nimage: story (no address)\n"));
}

static void t_lines_images_composed_says_what_goes_out(ctest_t *test) {
    lines_images_start(false);
    CHECK(test, lines_images_read("image: square (will not be sent: no picture folder is set)\n"
                                  "image: wide (will not be sent: no picture folder is set)\n"
                                  "image: story (will not be sent: no picture of this name is stored)\n"));
    lines_images_base("https://media.example.test/p");
    CHECK(test, lines_images_read("image: square https://media.example.test/p/one.jpg\n"
                                  "image: wide (will not be sent: its address is outside the picture folder)\n"
                                  "image: story (will not be sent: no picture of this name is stored)\n"));
    lines_images_base("");
    CHECK(test, lines_images_read("image: square (will not be sent: no picture folder is set)\n"
                                  "image: wide (will not be sent: no picture folder is set)\n"
                                  "image: story (will not be sent: no picture of this name is stored)\n"));
}

CTEST_SUITE("posting_lines_images", {"calendar_reads_as_before", t_lines_images_calendar_reads_as_before},
            {"composed_says_what_goes_out", t_lines_images_composed_says_what_goes_out})
