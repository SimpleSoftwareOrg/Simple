#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/deskimage/deskimage.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static deskimage_work deskimage_fuzz_work;
static char deskimage_fuzz_input[DESKIMAGE_MAX_PLAYBOOK_BYTES];
static char deskimage_fuzz_playbook[DESKIMAGE_MAX_PLAYBOOK_BYTES];
static char deskimage_fuzz_crop_ref[DESKIMAGE_MAX_PLAYBOOK_BYTES];

typedef struct deskimage_fuzz_template {
    const char *prefix;
    const char *suffix;
} deskimage_fuzz_template;

static const deskimage_fuzz_template deskimage_fuzz_check_template = {
    "playbook fuzz_pb 1 1280 800\n"
    "host fuzz.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control send_btn 10,20,100,40 none none Send\n"
    "screen home_screen\n"
    "check home_screen crop 0,0,100,40 "
    "1111111111111111111111111111111111111111111111111111111111111111 5 ",
    "\n"
    "screen done_screen\n"
    "check done_screen model 0,0,100,40 screen_matches\n"
    "step 1 move send_btn home_screen 1000\n"
    "step 2 click send_btn done_screen 1000\n"
    "preview 0,0,100,40 preview_matches title\n"
    "gate 2 send_btn submit_ready\n"
    "readback done_screen readback_outcome 1500\n"
};

static const deskimage_fuzz_template deskimage_fuzz_control_template = {
    "playbook fuzz_pb 1 1280 800\n"
    "host fuzz.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control send_btn 10,20,100,40 "
    "1111111111111111111111111111111111111111111111111111111111111111:5:",
    " locate_control Send\n"
    "screen home_screen\n"
    "check home_screen model 0,0,100,40 screen_matches\n"
    "step 1 move send_btn home_screen 1000\n"
    "step 2 click send_btn home_screen 1000\n"
    "preview 0,0,100,40 preview_matches title\n"
    "gate 2 send_btn submit_ready\n"
    "readback home_screen readback_outcome 1500\n"
};

static void deskimage_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void deskimage_fuzz_check_hosts(const deskimage_work *work) {
    deskimage_fuzz_require(work->hosts.count >= 1u && work->hosts.count <= 8u);
    for (uint32_t index = 0; index < work->hosts.count; index++) {
        const deskimage_host_entry *entry = &work->hosts.entries[index];
        deskimage_fuzz_require(entry->length >= 4u && entry->length <= 128u);
        deskimage_fuzz_require(memchr(entry->name, '.', entry->length) != NULL);
    }
}

static void deskimage_fuzz_check_parsed(const char *bytes, size_t size) {
    size_t source_size = size > DESKIMAGE_MAX_PLAYBOOK_BYTES ? DESKIMAGE_MAX_PLAYBOOK_BYTES + 1u : size;
    deskimage_source source = {bytes, source_size, "fuzz"};
    deskimage_work_reset(&deskimage_fuzz_work);
    bool parsed = deskimage_parse_playbook(&deskimage_fuzz_work, &source);
    if (parsed) {
        deskimage_fuzz_require(!deskimage_fuzz_work.error.set);
        deskimage_fuzz_check_hosts(&deskimage_fuzz_work);
    } else {
        deskimage_fuzz_require(deskimage_fuzz_work.error.set);
        deskimage_fuzz_require(deskimage_fuzz_work.error.text[0] != '\0');
    }
}

static size_t deskimage_fuzz_compose(const deskimage_fuzz_template *template, const uint8_t *data,
                                     size_t size) {
    size_t prefix_length = strlen(template->prefix);
    size_t suffix_length = strlen(template->suffix);
    size_t capacity = sizeof deskimage_fuzz_playbook - prefix_length - suffix_length;
    size_t take = size < capacity ? size : capacity;
    memcpy(deskimage_fuzz_playbook, template->prefix, prefix_length);
    if (take > 0u) {
        memcpy(deskimage_fuzz_playbook + prefix_length, data, take);
    }
    memcpy(deskimage_fuzz_playbook + prefix_length + take, template->suffix, suffix_length);
    return prefix_length + take + suffix_length;
}

static void deskimage_fuzz_run_template(const deskimage_fuzz_template *template, const uint8_t *data,
                                        size_t size) {
    size_t total = deskimage_fuzz_compose(template, data, size);
    deskimage_fuzz_require(total >= DESKIMAGE_MIN_PLAYBOOK_BYTES && total <= DESKIMAGE_MAX_PLAYBOOK_BYTES);
    deskimage_fuzz_check_parsed(deskimage_fuzz_playbook, total);
}

static void deskimage_fuzz_check_crop_ref(const uint8_t *data, size_t size) {
    static const char prefix[] =
        "1111111111111111111111111111111111111111111111111111111111111111:5:";
    size_t prefix_length = sizeof prefix - 1u;
    size_t capacity = sizeof deskimage_fuzz_crop_ref - prefix_length;
    size_t take = size < capacity ? size : capacity;
    memcpy(deskimage_fuzz_crop_ref, prefix, prefix_length);
    if (take > 0u) {
        memcpy(deskimage_fuzz_crop_ref + prefix_length, data, take);
    }
    core_str_t candidate = {deskimage_fuzz_crop_ref, prefix_length + take};
    bool matched = deskimage_text_matches_crop_ref(candidate);
    if (matched) {
        deskimage_fuzz_require(candidate.len > DESKIMAGE_SHA256_HEX_BYTES + 3u);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t copy_size = size < sizeof deskimage_fuzz_input ? size : sizeof deskimage_fuzz_input;
    if (copy_size > 0u) {
        memcpy(deskimage_fuzz_input, data, copy_size);
    }
    deskimage_fuzz_check_parsed(deskimage_fuzz_input, size);
    deskimage_fuzz_run_template(&deskimage_fuzz_check_template, data, size);
    deskimage_fuzz_run_template(&deskimage_fuzz_control_template, data, size);
    deskimage_fuzz_check_crop_ref(data, size);
    deskimage_work_reset(&deskimage_fuzz_work);
    core_str_t candidate = {deskimage_fuzz_input, copy_size};
    bool valid = deskimage_validate_hostname(&deskimage_fuzz_work, candidate);
    if (valid) {
        deskimage_fuzz_require(copy_size >= 4u && copy_size <= 128u);
    } else {
        deskimage_fuzz_require(deskimage_fuzz_work.error.set);
    }
    return 0;
}
