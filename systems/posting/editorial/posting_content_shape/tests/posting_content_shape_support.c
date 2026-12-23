#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "posting_content_shape_support.h"

posting_content_state pcshape_test_state;
posting_content_shape_req pcshape_test_req;
posting_content_shape_out pcshape_test_out;
post_event pcshape_test_event;
post_limits pcshape_test_limits;
post_ticket_row pcshape_test_ticket_work[PCSHAPE_TEST_WORK_ROWS];
post_image_row pcshape_test_image_work[PCSHAPE_TEST_WORK_ROWS];
post_image_choice pcshape_test_images[PCSHAPE_TEST_IMAGES_CAP];
char pcshape_test_title[PCSHAPE_TEST_BUFFER_BYTES];
char pcshape_test_text[PCSHAPE_TEST_BUFFER_BYTES];
uint8_t pcshape_test_pub_id[EDITORIAL_ID_BYTES];

static void pcshape_test_set_id(uint8_t dest[EDITORIAL_ID_BYTES], uint8_t marker) {
    memset(dest, 0, EDITORIAL_ID_BYTES);
    dest[0] = marker;
}

static void pcshape_test_reset(void) {
    memset(&pcshape_test_state, 0, sizeof pcshape_test_state);
    memset(&pcshape_test_req, 0, sizeof pcshape_test_req);
    memset(&pcshape_test_out, 0, sizeof pcshape_test_out);
    memset(pcshape_test_title, 0, sizeof pcshape_test_title);
    memset(pcshape_test_text, 0, sizeof pcshape_test_text);
    memset(pcshape_test_images, 0, sizeof pcshape_test_images);
    memset(pcshape_test_ticket_work, 0, sizeof pcshape_test_ticket_work);
    memset(pcshape_test_image_work, 0, sizeof pcshape_test_image_work);
    memset(pcshape_test_pub_id, 0, sizeof pcshape_test_pub_id);
    pcshape_test_req.text_buf = pcshape_test_text;
    pcshape_test_req.text_cap = sizeof pcshape_test_text;
    pcshape_test_req.title_buf = pcshape_test_title;
    pcshape_test_req.title_cap = sizeof pcshape_test_title;
    pcshape_test_req.images = pcshape_test_images;
    pcshape_test_req.images_cap = PCSHAPE_TEST_IMAGES_CAP;
    pcshape_test_req.ticket_work = pcshape_test_ticket_work;
    pcshape_test_req.ticket_work_cap = PCSHAPE_TEST_WORK_ROWS;
    pcshape_test_req.image_work = pcshape_test_image_work;
    pcshape_test_req.image_work_cap = PCSHAPE_TEST_WORK_ROWS;
    pcshape_test_req.event_work = &pcshape_test_event;
    pcshape_test_req.limits_work = &pcshape_test_limits;
}

static void pcshape_test_default_desc(posting_content_channel *chan) {
    chan->has_desc = 1;
    chan->desc.channel = 1;
    chan->desc.enabled = 1;
    chan->desc.title_max_chars = 40;
    chan->desc.text_max_chars = 200;
    chan->desc.image_max = 4;
    chan->desc.image_min = 0;
    chan->desc.flags = 0;
}

static void pcshape_test_seed_event(void) {
    posting_content_event *event = &pcshape_test_state.events[0];
    pcshape_test_set_id(event->event_id, 0x22u);
    event->used = 1;
    event->has_core = 1;
    event->start_utc = 0;
    event->end_utc = 60;
    memcpy(event->name, "Night", 5);
    event->name_len = 5;
    event->has_name = 1;
    pcshape_test_default_desc(&pcshape_test_state.channels[0]);
}

void pcshape_test_seed_base(void) {
    posting_content_pub *pub;
    posting_content_post *post;
    pcshape_test_reset();
    pub = &pcshape_test_state.pubs[0];
    post = &pcshape_test_state.posts[0];
    pcshape_test_set_id(pub->pub_id, 0x33u);
    pcshape_test_set_id(pub->post_id, 0x11u);
    memcpy(pcshape_test_pub_id, pub->pub_id, EDITORIAL_ID_BYTES);
    pub->used = 1;
    pub->revision = 1;
    pub->channel = 1;
    pcshape_test_set_id(post->post_id, 0x11u);
    pcshape_test_set_id(post->event_id, 0x22u);
    post->used = 1;
    post->revision = 1;
    post->channel = 1;
    post->lang[0] = 'e';
    post->lang[1] = 'n';
    pcshape_test_seed_event();
}

void pcshape_test_set_name(const char *name) {
    posting_content_event *event = &pcshape_test_state.events[0];
    size_t len = strlen(name);
    memset(event->name, 0, sizeof event->name);
    memcpy(event->name, name, len);
    event->name_len = (uint8_t)len;
    event->has_name = 1;
}

void pcshape_test_add_post_variant(uint8_t index, const char *variant) {
    posting_content_post *post = &pcshape_test_state.posts[0];
    size_t len = strlen(variant);
    char *slot = post->images + (size_t)index * EDITORIAL_IMAGE_NAME_BYTES;
    memset(slot, 0, EDITORIAL_IMAGE_NAME_BYTES);
    memcpy(slot, variant, len);
    post->image_count = (uint8_t)(index + 1u);
}

void pcshape_test_add_image_row(uint8_t index, uint16_t order, const char *variant, const char *url) {
    posting_content_event *event = &pcshape_test_state.events[0];
    posting_pictures_image *row = &event->images[index];
    memset(row, 0, sizeof *row);
    row->order = order;
    row->var_len = (uint8_t)strlen(variant);
    row->url_len = (uint16_t)strlen(url);
    memcpy(row->variant, variant, row->var_len);
    memcpy(row->url, url, row->url_len);
    event->images_count = (uint8_t)(index + 1u);
}

void pcshape_test_add_ticket(uint8_t index, int64_t price, uint8_t per_couple, const char *name) {
    posting_content_event *event = &pcshape_test_state.events[0];
    posting_event_ticket *row = &event->tickets[index];
    size_t len = strlen(name);
    memset(row, 0, sizeof *row);
    row->price = price;
    row->per_couple = per_couple;
    row->en_len = (uint8_t)len;
    memcpy(row->name_en, name, len);
    event->tickets_count = (uint8_t)(index + 1u);
}

void pcshape_test_set_image_base(const char *base) {
    size_t len = strlen(base);
    pcshape_test_state.has_image_base = 1;
    pcshape_test_state.image_base_bytes = (uint16_t)len;
    memcpy(pcshape_test_state.image_base, base, len);
}

bool pcshape_test_run(void) {
    return posting_content_shape(&pcshape_test_state, pcshape_test_pub_id, &pcshape_test_req, &pcshape_test_out);
}

void pcshape_test_check_refused_zeroed(ctest_t *test) {
    static const posting_content_shape_out zeroed = {0};
    memset(&pcshape_test_out, 0x5Au, sizeof pcshape_test_out);
    CHECK(test, !pcshape_test_run());
    CHECK_EQ_MEM(test, &pcshape_test_out, sizeof pcshape_test_out, &zeroed, sizeof zeroed);
}

static size_t pcshape_test_utf8_need(unsigned char lead) {
    if (lead < 0x80u) return 1;
    if (lead < 0xC2u) return 0;
    if (lead < 0xE0u) return 2;
    if (lead <= 0xEFu) return 3;
    if (lead >= 0xF0u && lead <= 0xF4u) return 4;
    return 0;
}

static bool pcshape_test_utf8_second_ok(unsigned char lead, unsigned char second) {
    if ((second & 0xC0u) != 0x80u) return false;
    if (lead == 0xE0u) return second >= 0xA0u;
    if (lead == 0xEDu) return second <= 0x9Fu;
    if (lead == 0xF0u) return second >= 0x90u;
    if (lead == 0xF4u) return second <= 0x8Fu;
    return true;
}

static bool pcshape_test_utf8_seq(const char *bytes, size_t avail, size_t *used) {
    unsigned char lead = (unsigned char)bytes[0];
    size_t need = pcshape_test_utf8_need(lead);
    if (need == 0 || need > avail) return false;
    if (need == 1) {
        *used = 1;
        return true;
    }
    if (!pcshape_test_utf8_second_ok(lead, (unsigned char)bytes[1])) return false;
    for (size_t idx = 2; idx < need; idx++) {
        if (((unsigned char)bytes[idx] & 0xC0u) != 0x80u) return false;
    }
    *used = need;
    return true;
}

bool pcshape_test_valid_utf8(const char *bytes, size_t len) {
    size_t offset = 0;
    while (offset < len) {
        size_t used = 0;
        if (!pcshape_test_utf8_seq(bytes + offset, len - offset, &used)) return false;
        offset += used;
    }
    return true;
}
