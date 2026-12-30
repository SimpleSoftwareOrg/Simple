#include <string.h>

#include "lib/base/core/parse.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_pictures/posting_pictures.h"

static bool pictures_zero(const void *bytes, size_t count) {
    const uint8_t *data = bytes;
    for (size_t index = 0; index < count; index++) {
        if (data[index] != 0) return false;
    }
    return true;
}

static bool pictures_name_valid(const posting_pictures_image *image) {
    if (image->var_len == 0 || image->var_len > POSTING_PICTURES_NAME_BYTES) return false;
    for (size_t index = 0; index < image->var_len; index++) {
        unsigned char letter = (unsigned char)image->variant[index];
        bool lower = letter >= 'a' && letter <= 'z';
        bool digit = letter >= '0' && letter <= '9';
        if (!lower && !digit && letter != '-') return false;
    }
    return pictures_zero(image->variant + image->var_len, sizeof image->variant - image->var_len);
}

static bool pictures_printable(core_str_t address) {
    for (size_t index = 0; index < address.len; index++) {
        if (!core_ascii_visible((unsigned char)address.ptr[index])) return false;
    }
    return true;
}

bool posting_pictures_address_valid(core_str_t address, size_t max_bytes) {
    const core_str_t scheme = core_str_from_cstr("https://");
    if (address.ptr == NULL || address.len <= scheme.len || address.len > max_bytes) return false;
    if (!core_str_starts_with(address, scheme)) return false;
    if (address.ptr[scheme.len] == '/' || address.ptr[scheme.len] == '?' || address.ptr[scheme.len] == '#') return false;
    return pictures_printable(address);
}

bool posting_pictures_under_base(core_str_t base, core_str_t address) {
    if (base.ptr == NULL || base.len == 0 || address.len < base.len) return false;
    if (!posting_pictures_address_valid(address, POSTING_PICTURES_ADDRESS_MAX)) return false;
    if (memcmp(address.ptr, base.ptr, base.len) != 0) return false;
    return address.len == base.len || base.ptr[base.len - 1u] == '/' || address.ptr[base.len] == '/';
}

static bool pictures_address_ok(const posting_pictures_image *image) {
    core_str_t address = {.ptr = image->url, .len = image->url_len};
    if (!posting_pictures_address_valid(address, POSTING_PICTURES_ADDRESS_MAX)) return false;
    return pictures_zero(image->url + image->url_len, sizeof image->url - image->url_len);
}

static posting_pictures_why pictures_image_check(const posting_pictures_image *image) {
    if (image->reserved != 0 || !pictures_zero(image->pad, sizeof image->pad)) return POSTING_PICTURES_BAD_FORM;
    if (!pictures_name_valid(image)) return POSTING_PICTURES_BAD_NAME;
    return pictures_address_ok(image) ? POSTING_PICTURES_OK : POSTING_PICTURES_BAD_ADDRESS;
}

static bool pictures_form_ok(const posting_pictures_change *change) {
    if (change->cut > 1u || !pictures_zero(change->reserved, sizeof change->reserved)) return false;
    if (change->bytes != (uint32_t)change->count * POSTING_PICTURES_IMAGE_BYTES) return false;
    return change->count == 0 || change->images != NULL;
}

posting_pictures_change posting_pictures_change_of(const void *event_24_bytes, const void *images, uint32_t bytes) {
    posting_pictures_change change = {.images = images, .bytes = bytes};
    memcpy(&change, event_24_bytes, offsetof(posting_pictures_change, images));
    return change;
}

static posting_pictures_why pictures_images_check(const posting_pictures_change *change) {
    const unsigned char *bytes = change->images;
    posting_pictures_image image;
    if (!pictures_form_ok(change)) return POSTING_PICTURES_BAD_FORM;
    for (size_t index = 0; index < change->count; index++) {
        posting_pictures_why why;
        memcpy(&image, bytes + index * sizeof image, sizeof image);
        why = pictures_image_check(&image);
        if (why != POSTING_PICTURES_OK) return why;
    }
    return POSTING_PICTURES_OK;
}

bool posting_pictures_event_list_valid(const posting_pictures_change *change) {
    if (pictures_zero(change->event_id, sizeof change->event_id) || change->count > POSTING_PICTURES_PER_EVENT) return false;
    return pictures_images_check(change) == POSTING_PICTURES_OK;
}

posting_pictures_why posting_pictures_post_list_check(const posting_pictures_change *change) {
    if (!posting_approval_has_no_event(change->event_id)) return POSTING_PICTURES_HAS_EVENT;
    if (change->count > POSTING_PICTURES_PER_POST) return POSTING_PICTURES_TOO_MANY;
    return pictures_images_check(change);
}

bool posting_pictures_change_under_base(const posting_pictures_change *change, core_str_t base) {
    const unsigned char *bytes = change->images;
    posting_pictures_image image;
    if (!pictures_form_ok(change)) return false;
    for (size_t index = 0; index < change->count; index++) {
        memcpy(&image, bytes + index * sizeof image, sizeof image);
        if (!posting_pictures_under_base(base, (core_str_t){.ptr = image.url, .len = image.url_len})) return false;
    }
    return true;
}

posting_pictures_base_rc posting_pictures_take_base(char dest[POSTING_PICTURES_ADDRESS_MAX], uint16_t *dest_bytes,
                                                    const void *bytes, uint16_t len) {
    char wanted[POSTING_PICTURES_ADDRESS_MAX] = {0};
    if (len > sizeof wanted || (len > 0 && bytes == NULL)) return POSTING_PICTURES_BASE_REFUSED;
    if (len > 0) memcpy(wanted, bytes, len);
    if (len > 0 && !posting_pictures_address_valid((core_str_t){wanted, len}, sizeof wanted)) return POSTING_PICTURES_BASE_REFUSED;
    if (len == *dest_bytes && memcmp(wanted, dest, sizeof wanted) == 0) return POSTING_PICTURES_BASE_SAME;
    memcpy(dest, wanted, sizeof wanted);
    *dest_bytes = len;
    return POSTING_PICTURES_BASE_CHANGED;
}
