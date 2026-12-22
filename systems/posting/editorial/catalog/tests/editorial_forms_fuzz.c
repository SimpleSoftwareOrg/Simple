#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum { FORMS_FUZZ_HEADER = 3, FORMS_FUZZ_CAP = 24 + 17 * 296 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static unsigned char forms_fuzz_payload[FORMS_FUZZ_CAP];

static void forms_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void forms_fuzz_base(uint8_t which) {
    editorial_route_form_set form = {.route_id = 1, .channel = 1, .enabled = 1};
    editorial_image_form_set prefix = {.prefix_bytes = 2, .channel = 1};
    editorial_post_images_set images = {.event_id = {1}, .count = 1};
    editorial_post_image_row row = {.var_len = 6, .url_len = 21};
    memset(forms_fuzz_payload, 0, sizeof forms_fuzz_payload);
    if (which == 0) memcpy(forms_fuzz_payload, &form, sizeof form);
    if (which == 1) memcpy(forms_fuzz_payload, &prefix, sizeof prefix);
    if (which == 2) {
        memcpy(forms_fuzz_payload, &images, sizeof images);
        for (size_t index = 0; index < 17; index++) {
            memcpy(forms_fuzz_payload + sizeof images + index * sizeof row, &row, sizeof row);
        }
    }
}

static bool forms_fuzz_zero(const uint8_t *bytes, size_t length) {
    for (size_t index = 0; index < length; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static bool forms_fuzz_settings_model(const editorial_route_form_set *form) {
    if (form->parts > 127 || form->date_style > 1 || form->image_max > 4) return false;
    return form->variant_count <= 4 && form->enabled <= 1 && form->text_max_chars <= 8192;
}

static bool forms_fuzz_form_model(uint32_t length) {
    editorial_route_form_set form;
    memcpy(&form, forms_fuzz_payload, sizeof form);
    if (length != 140 || form.route_id < 1 || form.route_id > 64 || form.channel < 1 || form.channel > 16) return false;
    return forms_fuzz_settings_model(&form);
}

static bool forms_fuzz_prefix_model(uint32_t length) {
    editorial_image_form_set prefix;
    memcpy(&prefix, forms_fuzz_payload, sizeof prefix);
    if (prefix.prefix_bytes > 160 || length != 8u + prefix.prefix_bytes) return false;
    return prefix.channel >= 1 && prefix.channel <= 16 && forms_fuzz_zero(prefix.reserved, sizeof prefix.reserved);
}

static bool forms_fuzz_row_model(size_t offset) {
    editorial_post_image_row row;
    memcpy(&row, forms_fuzz_payload + offset, sizeof row);
    if (row.var_len < 1 || row.var_len > 32 || row.url_len < 9 || row.url_len > 256) return false;
    return row.reserved == 0 && forms_fuzz_zero(row.pad, sizeof row.pad);
}

static bool forms_fuzz_images_model(uint32_t length) {
    editorial_post_images_set images;
    memcpy(&images, forms_fuzz_payload, sizeof images);
    if (images.count > 4 || images.cut > 1 || !forms_fuzz_zero(images.reserved, sizeof images.reserved)) return false;
    if (length != 24u + images.count * 296u) return false;
    for (size_t index = 0; index < images.count; index++) {
        if (!forms_fuzz_row_model(24u + index * 296u)) return false;
    }
    return true;
}

static uint32_t forms_fuzz_length(uint8_t which, const uint8_t *data) {
    uint32_t wanted = (uint32_t)data[1] | ((uint32_t)data[2] << 8);
    if ((data[1] & 1u) != 0) return wanted % (FORMS_FUZZ_CAP + 1u);
    if (which == 0) return 140;
    if (which == 1) return 8u + (uint32_t)forms_fuzz_payload[0] + ((uint32_t)(forms_fuzz_payload[1] & 1u) << 8);
    return 24u + (uint32_t)(forms_fuzz_payload[16] % 18u) * 296u;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const ev_entry *const entries[] = {&editorial_route_form_set_entry, &editorial_image_form_set_entry,
                                              &editorial_post_images_set_entry};
    uint8_t which = size < FORMS_FUZZ_HEADER ? 0 : (uint8_t)(data[0] % 3u);
    uint32_t length;
    bool accepted;
    bool wanted;
    if (size < FORMS_FUZZ_HEADER) return 0;
    forms_fuzz_base(which);
    for (size_t index = FORMS_FUZZ_HEADER; index < size && index - FORMS_FUZZ_HEADER < FORMS_FUZZ_CAP; index++) {
        forms_fuzz_payload[index - FORMS_FUZZ_HEADER] = data[index];
    }
    length = forms_fuzz_length(which, data);
    accepted = evcat_layout(entries[which], forms_fuzz_payload, length) == EVCAT_VALID &&
               evcat_values(entries[which], forms_fuzz_payload, length) == EVCAT_VALID;
    wanted = which == 0 ? forms_fuzz_form_model(length) : forms_fuzz_prefix_model(length);
    if (which == 2) wanted = forms_fuzz_images_model(length);
    forms_fuzz_require(accepted == wanted);
    return 0;
}
