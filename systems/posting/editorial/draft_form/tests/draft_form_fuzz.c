#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/draft_form/tests/draft_form_kit.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

enum {
    FUZZ_HEAD = 24,
    FUZZ_FIELDS = 8
};

static draft_form_room fuzz_second_room;
static draft_form_draft fuzz_second_draft;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_need(bool condition) {
    if (!condition) abort();
}

static draft_text_slice fuzz_slice(const uint8_t *data, size_t size, uint32_t field) {
    static const size_t caps[FUZZ_FIELDS] = {56u, 1024u, 512u, 1024u, 4096u, 8192u, 256u, 512u};
    size_t start = FUZZ_HEAD + (size - FUZZ_HEAD) * data[field] / 256u;
    size_t len = (size - start) * data[FUZZ_FIELDS + field] / 255u;
    return (draft_text_slice){(const char *)data + start, len, caps[field]};
}

static void fuzz_event(const uint8_t *data, size_t size) {
    draft_text_input *event = &draft_form_kit_now.event;
    event->name = fuzz_slice(data, size, 0u);
    event->djs = fuzz_slice(data, size, 1u);
    event->short_description_en = fuzz_slice(data, size, 2u);
    event->short_description_bg = fuzz_slice(data, size, 3u);
    event->description_en = fuzz_slice(data, size, 4u);
    event->description_bg = fuzz_slice(data, size, 5u);
    event->dress_code = fuzz_slice(data, size, 6u);
    event->dress_code_bg = fuzz_slice(data, size, 7u);
    memcpy(&event->start_utc, data + 16u, 4u);
    draft_form_kit_ticket_add(&(draft_form_kit_ticket){"Door", "Door", 700, 0});
}

static void fuzz_form(const uint8_t *data) {
    editorial_route_form_set *form = &draft_form_kit_now.form;
    form->date_style = data[21] & 1u;
    form->text_max_chars = (uint16_t)(data[22] * 4u);
    if ((data[21] & 2u) != 0) draft_form_kit_two_languages("bg", "en");
    if ((data[21] & 4u) != 0) draft_form_kit_two_languages("en", "bg");
    if ((data[21] & 8u) != 0) draft_form_kit_now.request.link = core_str_from_cstr("https://a.example/x");
    draft_form_kit_channel(data[23] % 7u, (uint32_t)data[23] * 8u, (uint32_t)data[22] * 3u);
}

static uint32_t fuzz_units(core_str_t text) {
    uint8_t service = draft_form_kit_now.channel.service;
    uint32_t units = 0;
    size_t offset = 0;
    while (offset < text.len) {
        unsigned char lead = (unsigned char)text.ptr[offset];
        size_t step = lead < 0x80u ? 1u : lead < 0xE0u ? 2u : lead < 0xF0u ? 3u : 4u;
        units += step == 4u && (service < 2u || service > 5u) ? 2u : 1u;
        offset += step;
    }
    return units;
}

static void fuzz_check_ready(core_str_t text) {
    const draft_form_draft *draft = &draft_form_kit_now.draft;
    const editorial_route_form_set *form = &draft_form_kit_now.form;
    fuzz_need(text.len <= EDITORIAL_TEXT_MAX);
    fuzz_need(posting_utf8_prefix(text.ptr, text.len, text.len) == text.len);
    fuzz_need(fuzz_units(text) == draft->units);
    fuzz_need(draft->limit == 0 || draft->units <= draft->limit);
    fuzz_need(form->text_max_chars == 0 || draft->units <= form->text_max_chars);
    fuzz_need((draft->dropped_parts & ((uint32_t)EDITORIAL_FORM_PART_TITLE | EDITORIAL_FORM_PART_DATE)) == 0);
    fuzz_need((form->parts & EDITORIAL_FORM_PART_PRICES) != 0 || (draft->used_fields & 128u) == 0);
}

static void fuzz_check_again(draft_form_status status) {
    const draft_form_draft *draft = &draft_form_kit_now.draft;
    uint8_t hash[EDITORIAL_HASH_BYTES];
    fuzz_need(draft_form_build(&draft_form_kit_now.request, &fuzz_second_room, &fuzz_second_draft) == status);
    fuzz_need(memcmp(&fuzz_second_draft, draft, sizeof fuzz_second_draft) == 0);
    fuzz_need(memcmp(fuzz_second_room.text, draft_form_kit_now.room.text, draft->text_bytes) == 0);
    fuzz_need(draft_form_source_hash(&draft_form_kit_now.request, hash));
    fuzz_need(memcmp(hash, draft->source_hash, sizeof hash) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    draft_form_status status;
    if (size <= FUZZ_HEAD) return 0;
    draft_form_kit_open(data[20] & 127u);
    fuzz_event(data, size);
    fuzz_form(data);
    status = draft_form_kit_build();
    fuzz_need(status == DRAFT_FORM_READY || status == DRAFT_FORM_TOO_LONG);
    if (status == DRAFT_FORM_READY) {
        fuzz_need(draft_form_used_fields(&draft_form_kit_now.request, draft_form_kit_now.draft.image_count) ==
                  draft_form_kit_now.draft.used_fields);
        fuzz_check_ready((core_str_t){draft_form_kit_now.room.text, draft_form_kit_now.draft.text_bytes});
    } else {
        fuzz_need(draft_form_kit_now.draft.text_bytes == 0 && draft_form_kit_now.draft.image_count == 0);
    }
    fuzz_check_again(status);
    return 0;
}
