#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    KIT_HEAD = 24,
    KIT_ROW = 296,
    KIT_COUNT = 16,
    KIT_CUT = 17,
    KIT_RESERVED = 18,
    KIT_VAR_LEN = KIT_HEAD + 2,
    KIT_ROW_RESERVED = KIT_HEAD + 3,
    KIT_URL_LEN = KIT_HEAD + 4,
    KIT_PAD = KIT_HEAD + 6,
    KIT_VARIANT = KIT_HEAD + 8,
    KIT_URL = KIT_HEAD + 40,
    KIT_NONE = PICTURES_KIT_LIST_BYTES
};

static const char KIT_ADDRESS[] = "https://media.example.test/p/one.jpg";

const pictures_kit_case PICTURES_KIT_TABLE[PICTURES_KIT_CASES] = {
    {"one row", KIT_NONE, 0, 1, 1, POSTING_PICTURES_OK, true},
    {"no row", KIT_NONE, 0, 0, 0, POSTING_PICTURES_OK, true},
    {"four rows", KIT_NONE, 0, 4, 4, POSTING_PICTURES_OK, true},
    {"five rows", KIT_NONE, 0, 5, 5, POSTING_PICTURES_TOO_MANY, true},
    {"sixteen rows", KIT_NONE, 0, 16, 16, POSTING_PICTURES_TOO_MANY, true},
    {"seventeen rows", KIT_NONE, 0, 17, 17, POSTING_PICTURES_TOO_MANY, false},
    {"a row more than the count", KIT_NONE, 0, 2, 1, POSTING_PICTURES_BAD_FORM, false},
    {"a row less than the count", KIT_NONE, 0, 1, 2, POSTING_PICTURES_BAD_FORM, false},
    {"cut is one", KIT_CUT, 1, 1, 1, POSTING_PICTURES_OK, true},
    {"cut is two", KIT_CUT, 2, 1, 1, POSTING_PICTURES_BAD_FORM, false},
    {"first spare byte of the list", KIT_RESERVED, 1, 1, 1, POSTING_PICTURES_BAD_FORM, false},
    {"last spare byte of the list", KIT_HEAD - 1, 1, 1, 1, POSTING_PICTURES_BAD_FORM, false},
    {"spare byte of the row", KIT_ROW_RESERVED, 1, 1, 1, POSTING_PICTURES_BAD_FORM, false},
    {"spare byte of the row, high bit", KIT_ROW_RESERVED, 128, 1, 1, POSTING_PICTURES_BAD_FORM, false},
    {"first pad byte", KIT_PAD, 1, 1, 1, POSTING_PICTURES_BAD_FORM, false},
    {"second pad byte", KIT_PAD + 1, 1, 1, 1, POSTING_PICTURES_BAD_FORM, false},
    {"spare byte of the last row", KIT_ROW_RESERVED + 3 * KIT_ROW, 1, 4, 4, POSTING_PICTURES_BAD_FORM, false},
    {"name of no letters", KIT_VAR_LEN, 0, 1, 1, POSTING_PICTURES_BAD_NAME, false},
    {"name shorter than its letters", KIT_VAR_LEN, 5, 1, 1, POSTING_PICTURES_BAD_NAME, false},
    {"name longer than its letters", KIT_VAR_LEN, 7, 1, 1, POSTING_PICTURES_BAD_NAME, false},
    {"name of 33 letters", KIT_VAR_LEN, 33, 1, 1, POSTING_PICTURES_BAD_NAME, false},
    {"capital letter in the name", KIT_VARIANT, 'S', 1, 1, POSTING_PICTURES_BAD_NAME, false},
    {"letter outside ascii in the name", KIT_VARIANT, 0xD0, 1, 1, POSTING_PICTURES_BAD_NAME, false},
    {"byte behind the name", KIT_VARIANT + 6, 'x', 1, 1, POSTING_PICTURES_BAD_NAME, false},
    {"last byte behind the name", KIT_VARIANT + 31, 1, 1, 1, POSTING_PICTURES_BAD_NAME, false},
    {"address of eight letters", KIT_URL_LEN, 8, 1, 1, POSTING_PICTURES_BAD_ADDRESS, false},
    {"address shorter than its letters", KIT_URL_LEN, 35, 1, 1, POSTING_PICTURES_BAD_ADDRESS, false},
    {"address longer than its letters", KIT_URL_LEN, 37, 1, 1, POSTING_PICTURES_BAD_ADDRESS, false},
    {"address over the room", KIT_URL_LEN + 1, 1, 1, 1, POSTING_PICTURES_BAD_ADDRESS, false},
    {"space in the address", KIT_URL + 30, ' ', 1, 1, POSTING_PICTURES_BAD_ADDRESS, false},
    {"hidden byte in the address", KIT_URL + 30, 0xE2, 1, 1, POSTING_PICTURES_BAD_ADDRESS, false},
    {"address without a host", KIT_URL + 8, '/', 1, 1, POSTING_PICTURES_BAD_ADDRESS, false},
    {"byte behind the address", KIT_URL + 36, 'x', 1, 1, POSTING_PICTURES_BAD_ADDRESS, false},
    {"last byte behind the address", KIT_URL + 255, 1, 1, 1, POSTING_PICTURES_BAD_ADDRESS, false},
};

void pictures_kit_id(uint8_t out[EDITORIAL_ID_BYTES], uint32_t number, bool has_event) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = 0xE0u;
    if (!has_event) posting_approval_mark_no_event(out);
    memcpy(out + 12, &number, sizeof number);
}

void pictures_kit_start(pictures_kit_list *list, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    editorial_post_images_set head = {.count = 0};
    memset(list, 0, sizeof *list);
    memcpy(head.event_id, event_id, sizeof head.event_id);
    memcpy(list->bytes, &head, sizeof head);
    list->len = sizeof head;
}

void pictures_kit_add(pictures_kit_list *list, const char *name, const char *address) {
    calendar_image_row row = {.order = list->bytes[KIT_COUNT]};
    size_t name_bytes = strlen(name);
    size_t address_bytes = strlen(address);
    if (list->len + sizeof row > sizeof list->bytes || name_bytes > sizeof row.variant) return;
    memcpy(&row.var_len, &name_bytes, sizeof row.var_len);
    memcpy(&row.url_len, &address_bytes, sizeof row.url_len);
    memcpy(row.variant, name, name_bytes);
    memcpy(row.url, address, address_bytes < sizeof row.url ? address_bytes : sizeof row.url);
    memcpy(list->bytes + list->len, &row, sizeof row);
    list->len += sizeof row;
    list->bytes[KIT_COUNT] += 1u;
}

void pictures_kit_one(pictures_kit_list *list, uint32_t number, const char *address) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pictures_kit_id(event_id, number, false);
    pictures_kit_start(list, event_id);
    pictures_kit_add(list, "square", address);
}

void pictures_kit_case_list(const pictures_kit_case *item, bool has_event, pictures_kit_list *list) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pictures_kit_id(event_id, 1, has_event);
    pictures_kit_start(list, event_id);
    for (uint8_t row = 0; row < item->rows; row++) pictures_kit_add(list, "square", KIT_ADDRESS);
    list->bytes[KIT_COUNT] = item->count;
    if (item->offset < sizeof list->bytes) list->bytes[item->offset] = item->value;
}

posting_pictures_change pictures_kit_change(const pictures_kit_list *list) {
    posting_pictures_change change = {.images = list->bytes + KIT_HEAD, .bytes = list->len - KIT_HEAD};
    memcpy(&change, list->bytes, KIT_HEAD);
    return change;
}
