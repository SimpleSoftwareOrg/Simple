#ifndef TOOLS_POSTSHADOW_TESTS_POSTSHADOW_TEST_KIT_H
#define TOOLS_POSTSHADOW_TESTS_POSTSHADOW_TEST_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/postshadow/postshadow.h"

enum {
    POSTSHADOW_KIT_FS_BYTES = 1048576,
    POSTSHADOW_KIT_DATA_BYTES = 983040,
    POSTSHADOW_KIT_LOG_BUF_BYTES = 524288,
    POSTSHADOW_KIT_OUT_BUF_BYTES = 65536,
    POSTSHADOW_KIT_MAX_LINES = 256,
    POSTSHADOW_KIT_BASE_UTC = 1800000000
};

typedef struct postshadow_kit_draft {
    uint8_t event_tag;
    uint8_t channel;
    uint8_t post_id_tag;
    char lang[EDITORIAL_LANG_BYTES];
    int64_t event_start_utc;
    const char *text;
    const char *images[EDITORIAL_IMAGES_MAX];
    uint8_t image_count;
    bool approve;
    bool schedule;
    bool withdraw;
    bool reject;
    bool mark_stale;
    uint8_t edit_count;
    const char *edit_text;
    int64_t due_utc;
} postshadow_kit_draft;

typedef struct postshadow_kit_lines {
    char data[POSTSHADOW_KIT_OUT_BUF_BYTES];
    size_t offsets[POSTSHADOW_KIT_MAX_LINES];
    size_t lengths[POSTSHADOW_KIT_MAX_LINES];
    size_t count;
    size_t used;
} postshadow_kit_lines;

typedef struct postshadow_kit_weekly {
    uint8_t event_tag;
    uint8_t channel;
    uint8_t post_id_tag;
    char lang[EDITORIAL_LANG_BYTES];
    const char *text;
    const char *images[EDITORIAL_IMAGES_MAX];
    uint8_t image_count;
    bool approve;
    bool schedule;
    bool mark_stale;
    int64_t due_utc;
    int64_t event_start_utc;
} postshadow_kit_weekly;

bool postshadow_kit_open(void);
bool postshadow_kit_open_posting_only(void);
bool postshadow_kit_open_house(const evreplay_config *house);
bool postshadow_kit_open_empty_fs(void);
void postshadow_kit_close(void);
bool postshadow_kit_set_zone(const posting_zone_setting *zone);
bool postshadow_kit_open_in_zone(void);
bool postshadow_kit_add_draft(const postshadow_kit_draft *spec);
bool postshadow_kit_add_weekly_draft(const postshadow_kit_weekly *spec);
bool postshadow_kit_step_event(uint16_t kind, const void *payload, uint32_t length);
bool postshadow_kit_route_and_hash(uint8_t channel, const char lang[EDITORIAL_LANG_BYTES],
                                   const uint8_t post_id[EDITORIAL_ID_BYTES],
                                   uint8_t out_hash[EDITORIAL_HASH_BYTES]);
bool postshadow_kit_add_routed_calendar_draft(uint8_t event_tag, uint8_t channel,
                                              const char lang[EDITORIAL_LANG_BYTES], const char *desc_en);
bool postshadow_kit_finish_log(void);
postshadow_log_source postshadow_kit_log_source(void);
postshadow_work *postshadow_kit_work(void);
uint64_t postshadow_kit_fs_fsyncs(void);
uint32_t postshadow_kit_fs_crc(size_t *out_bytes);
void postshadow_kit_event_id(uint8_t tag, uint8_t out_id[EDITORIAL_ID_BYTES]);
void postshadow_kit_event_hex(uint8_t tag, char out_hex[EDITORIAL_ID_BYTES * 2 + 1]);
void postshadow_kit_lines_clear(postshadow_kit_lines *lines);
postshadow_sink postshadow_kit_lines_sink(postshadow_kit_lines *lines);
const char *postshadow_kit_line_at(const postshadow_kit_lines *lines, size_t index);
bool postshadow_kit_lines_contain(const postshadow_kit_lines *lines, const char *needle);

#endif
