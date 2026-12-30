#include <string.h>

#include "rt/require.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static uint8_t fx_u8(size_t value) {
    uint8_t out = 0;
    if (value <= UINT8_MAX) memcpy(&out, &value, sizeof out);
    return out;
}

static uint16_t fx_u16(size_t value) {
    uint16_t out = 0;
    if (value <= UINT16_MAX) memcpy(&out, &value, sizeof out);
    return out;
}

void manual_fx_fill_id(uint8_t out[ASSIST_ID_BYTES], uint8_t seed) {
    for (uint8_t index = 0; index < ASSIST_ID_BYTES; index++) {
        uint32_t next = (uint32_t)seed + index;
        out[index] = fx_u8(next & 0xFFu);
    }
}

void manual_fx_fill_hash(uint8_t out[ASSIST_HASH_BYTES], uint8_t seed) {
    for (uint8_t index = 0; index < ASSIST_HASH_BYTES; index++) {
        uint32_t next = (uint32_t)seed ^ (index + 1u);
        out[index] = fx_u8(next & 0xFFu);
    }
}

void manual_fx_make_open_req(manual_open_req *req, uint8_t seed, uint8_t channel, int64_t due_utc) {
    uint32_t hash_seed = (uint32_t)seed + 10u;
    memset(req, 0, sizeof *req);
    manual_fx_fill_id(req->due.post_id, seed);
    req->due.due_utc = due_utc;
    req->due.revision = 1;
    req->due.attempt = 0;
    req->due.channel = channel;
    req->due.mode = EDITORIAL_MODE_MANUAL;
    manual_fx_fill_hash(req->approval_hash, fx_u8(hash_seed & 0xFFu));
}

void manual_fx_fold_outcome(manual_state *state, const manual_outcome *outcome, uint64_t *seq) {
    for (uint8_t index = 0; index < outcome->emit_count; index++) {
        ev_head head;
        uint16_t kind = outcome->emits[index].kind;
        if (kind < ASSIST_MANUAL_OPENED || kind > ASSIST_MANUAL_ALERTED) continue;
        *seq += 1;
        head.len = outcome->emits[index].len;
        head.kind = kind;
        head.reserved = 0;
        head.seq = *seq;
        head.cause = 0;
        head.time_us = 1000;
        rigor_require(manual_fold(state, &head, outcome->emits[index].payload));
    }
}

static manual_outcome fx_outcome;

bool manual_fx_open_and_fold(manual_state *state, const manual_fx_spec *spec, uint8_t pub_id[ASSIST_ID_BYTES]) {
    manual_open_req req;
    uint64_t seq = 0;
    manual_fx_make_open_req(&req, spec->seed, spec->channel, spec->due_utc);
    if (!manual_pub_key(req.due.post_id, req.due.revision, spec->channel, pub_id)) return false;
    memcpy(req.due.pub_id, pub_id, ASSIST_ID_BYTES);
    if (!manual_open(state, &req, &fx_outcome)) return false;
    manual_fx_fold_outcome(state, &fx_outcome, &seq);
    return true;
}

void manual_fx_make_desc(editorial_channel_desc *desc, uint8_t channel, uint16_t title_max, uint32_t text_max) {
    memset(desc, 0, sizeof *desc);
    desc->channel = channel;
    desc->mode = EDITORIAL_MODE_MANUAL;
    desc->outcome_class = EDITORIAL_CLASS_MANUAL;
    desc->enabled = 1;
    desc->image_rule = EDITORIAL_IMAGE_PACK;
    desc->media_formats = EDITORIAL_MEDIA_ANY;
    desc->title_max_chars = title_max;
    desc->text_max_chars = text_max;
    desc->caption_max_chars = text_max;
    desc->lang_count = 1;
    desc->langs[0] = 'e';
    desc->langs[1] = 'n';
    desc->name_bytes = 6;
    if (text_max == 0) desc->flags = EDITORIAL_CHAN_TEXT_UNLIMITED | EDITORIAL_CHAN_IMAGE_UNLIMITED;
}

void manual_fx_set_image(post_image_row *row, uint16_t order, const char *variant, const char *url) {
    size_t var_len = strlen(variant);
    size_t url_len = strlen(url);
    memset(row, 0, sizeof *row);
    row->order = order;
    row->variant_len = fx_u8(var_len);
    row->url_len = fx_u16(url_len);
    memcpy(row->variant, variant, var_len);
    memcpy(row->url, url, url_len);
}

static void fx_fill_media(post_event *event, post_ticket_row tickets[2], post_image_row images[3]) {
    const char *ticket_name = "Early entry";
    size_t ticket_len = strlen(ticket_name);
    memset(tickets, 0, sizeof(post_ticket_row) * 2u);
    tickets[0].price = 1200;
    tickets[0].name_en_len = fx_u8(ticket_len);
    tickets[0].name_bg_len = fx_u8(ticket_len);
    memcpy(tickets[0].name_en, ticket_name, ticket_len);
    memcpy(tickets[0].name_bg, ticket_name, ticket_len);
    tickets[1].price = 0;
    event->tickets = tickets;
    event->ticket_count = 2;
    manual_fx_set_image(&images[0], 30u, "square", "https://media.sample.example/events/one/square-30.jpg");
    manual_fx_set_image(&images[1], 20u, "portrait", "https://media.sample.example/events/one/portrait-20.jpg");
    manual_fx_set_image(&images[2], 10u, "portrait", "https://media.sample.example/events/one/portrait-10.jpg");
    event->images = images;
    event->image_count = 3;
}

void manual_fx_make_event(post_event *event, post_ticket_row tickets[2], post_image_row images[3]) {
    memset(event, 0, sizeof *event);
    event->name = core_str_from_cstr("Sample Evening");
    event->start_local = (post_local_date){2026u, 7u, 18u, 22u, 30u, 5u, 0u};
    event->djs = core_str_from_cstr("Artist One\nArtist Two");
    event->short_description_en = core_str_from_cstr("A sample event teaser for manual posting.");
    event->dress_code = core_str_from_cstr("Smart casual");
    fx_fill_media(event, tickets, images);
}

uint8_t manual_fx_byte(size_t value) {
    return fx_u8(value);
}

uint16_t manual_fx_short(size_t value) {
    return fx_u16(value);
}

uint32_t manual_fx_word(size_t value) {
    uint32_t out = 0;
    if (value <= UINT32_MAX) memcpy(&out, &value, sizeof out);
    return out;
}

static const uint64_t manual_fx_state_lead = 0x4040505060607070ULL;
static const uint64_t manual_fx_state_tail = 0x80809090a0a0b0b0ULL;
static const uint64_t manual_fx_outcome_lead = 0x1111222233334444ULL;
static const uint64_t manual_fx_outcome_tail = 0x5555666677778888ULL;

void manual_fx_state_begin(manual_fx_state_box *box) {
    box->lead = manual_fx_state_lead;
    box->tail = manual_fx_state_tail;
    manual_init(&box->value);
}

void manual_fx_state_mark(manual_fx_state_box *box) {
    memcpy(&box->snapshot, &box->value, sizeof box->value);
}

bool manual_fx_state_guard_same(manual_fx_state_box *box) {
    if (box->lead != manual_fx_state_lead || box->tail != manual_fx_state_tail) return false;
    return memcmp(&box->value, &box->snapshot, sizeof box->value) == 0;
}

bool manual_fx_state_guard_unapplied(manual_fx_state_box *box, uint32_t expected) {
    uint32_t saved;
    bool same;
    if (box->lead != manual_fx_state_lead || box->tail != manual_fx_state_tail) return false;
    if (box->value.unapplied != expected) return false;
    saved = box->value.unapplied;
    box->value.unapplied = box->snapshot.unapplied;
    same = memcmp(&box->value, &box->snapshot, sizeof box->value) == 0;
    box->value.unapplied = saved;
    return same;
}

void manual_fx_outcome_begin(manual_fx_outcome_box *box) {
    memset(&box->value, 0xA5, sizeof box->value);
    box->lead = manual_fx_outcome_lead;
    box->tail = manual_fx_outcome_tail;
}

bool manual_fx_outcome_guard(const manual_fx_outcome_box *box) {
    return box->lead == manual_fx_outcome_lead && box->tail == manual_fx_outcome_tail;
}

static bool manual_fx_rejected_reserved_zero(const assist_rejected *rejected) {
    for (size_t index = 0; index < sizeof rejected->reserved; index++) {
        if (rejected->reserved[index] != 0) return false;
    }
    return true;
}

static bool manual_fx_rejected_payload(const manual_outcome *outcome, uint8_t reason,
                                       const uint8_t subject[ASSIST_ID_BYTES]) {
    static const uint8_t zero_subject[ASSIST_ID_BYTES] = {0};
    const uint8_t *wanted = subject != NULL ? subject : zero_subject;
    assist_rejected rejected;
    memcpy(&rejected, outcome->emits[0].payload, sizeof rejected);
    if (rejected.reason != reason) return false;
    if (memcmp(rejected.subject, wanted, ASSIST_ID_BYTES) != 0) return false;
    return manual_fx_rejected_reserved_zero(&rejected);
}

static bool manual_fx_rejected_tail_clear(const manual_outcome *outcome) {
    return outcome->emits[1].len == 0 && outcome->emits[2].len == 0 &&
           outcome->emits[1].kind == 0 && outcome->emits[2].kind == 0;
}

bool manual_fx_rejected(const manual_outcome *outcome, uint8_t reason, const uint8_t subject[ASSIST_ID_BYTES]) {
    if (outcome->status != MANUAL_OUTCOME_REJECTED || outcome->reason != reason) return false;
    if (outcome->emit_count != 1) return false;
    if (outcome->emits[0].kind != ASSIST_REJECTED || outcome->emits[0].len != sizeof(assist_rejected)) {
        return false;
    }
    if (!manual_fx_rejected_tail_clear(outcome)) return false;
    return manual_fx_rejected_payload(outcome, reason, subject);
}

static manual_fx_pack_box manual_fx_pack_storage;

manual_fx_pack_box *manual_fx_pack_slot(void) {
    return &manual_fx_pack_storage;
}

static void manual_fx_pack_fill_guards(manual_fx_pack_box *box) {
    memset(box->text, 0x5A, sizeof box->text);
    memset(box->url, 0x5A, sizeof box->url);
    memset(box->pack_images, 0x5A, sizeof box->pack_images);
    memset(box->picked, 0x5A, sizeof box->picked);
    memset(box->checklist, 0x5A, sizeof box->checklist);
    memset(&box->view, 0xA5, sizeof box->view);
    box->view_lead = 0x0F0F1F1F2F2F3F3FULL;
    box->view_tail = 0x4F4F5F5F6F6F7F7FULL;
}

static void manual_fx_pack_default_buf(manual_fx_pack_box *box) {
    box->buf = (manual_pack_buf){
        .text_buf = box->text,
        .text_cap = 16384,
        .url_buf = box->url,
        .url_cap = 2048,
        .images = box->pack_images,
        .images_cap = 8,
        .picked = box->picked,
        .picked_cap = 16,
        .checklist = box->checklist,
        .checklist_cap = 8,
    };
}

static void manual_fx_pack_defaults(manual_fx_pack_box *box) {
    manual_fx_pack_fill_guards(box);
    manual_fx_pack_default_buf(box);
}

void manual_fx_pack_begin(manual_fx_pack_box *box, uint8_t seed, uint16_t title_max, uint32_t text_max) {
    manual_fx_spec spec = {.seed = seed, .channel = 6, .due_utc = 1700000000};
    manual_fx_pack_defaults(box);
    manual_fx_state_begin(&box->state);
    rigor_require(manual_fx_open_and_fold(&box->state.value, &spec, box->pub_id));
    manual_fx_state_mark(&box->state);
    manual_fx_make_event(&box->event, box->tickets, box->images);
    manual_fx_make_desc(&box->desc, 6, title_max, text_max);
    memset(&box->req, 0, sizeof box->req);
    memcpy(box->req.pub_id, box->pub_id, ASSIST_ID_BYTES);
    box->req.event = &box->event;
    box->req.desc = &box->desc;
    box->req.language = POST_LANG_EN;
    box->req.show_prices = 1;
}

bool manual_fx_pack_guard_same(manual_fx_pack_box *box) {
    if (!manual_fx_state_guard_same(&box->state)) return false;
    if (box->view_lead != 0x0F0F1F1F2F2F3F3FULL || box->view_tail != 0x4F4F5F5F6F6F7F7FULL) return false;
    if (memchr(box->text + box->buf.text_cap, 0x5A, sizeof box->text - box->buf.text_cap) !=
        box->text + box->buf.text_cap) return false;
    if (memchr(box->url + box->buf.url_cap, 0x5A, sizeof box->url - box->buf.url_cap) !=
        box->url + box->buf.url_cap) return false;
    if (memchr(&box->pack_images[box->buf.images_cap], 0x5A,
               sizeof box->pack_images - box->buf.images_cap * sizeof box->pack_images[0]) !=
        &box->pack_images[box->buf.images_cap]) return false;
    if (memchr(&box->picked[box->buf.picked_cap], 0x5A,
               sizeof box->picked - box->buf.picked_cap * sizeof box->picked[0]) !=
        &box->picked[box->buf.picked_cap]) return false;
    if (memchr(box->checklist + box->buf.checklist_cap, 0x5A,
               sizeof box->checklist - box->buf.checklist_cap) !=
        box->checklist + box->buf.checklist_cap) return false;
    return true;
}

bool manual_fx_pack_failed(const manual_fx_pack_box *box, uint8_t reason, uint8_t status) {
    return box->view.refused_reason == reason && box->view.post_status == status;
}
