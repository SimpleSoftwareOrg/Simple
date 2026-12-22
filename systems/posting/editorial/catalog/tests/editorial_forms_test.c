#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { FORMS_PAYLOAD_CAP = 24 + 17 * 296 };

static unsigned char forms_payload[FORMS_PAYLOAD_CAP];

static evcat_validity forms_route_values(const editorial_route_form_set *form) {
    memcpy(forms_payload, form, sizeof *form);
    return evcat_values(&editorial_route_form_set_entry, forms_payload, sizeof *form);
}

static evcat_validity forms_prefix_check(const editorial_image_form_set *form, uint32_t tail) {
    evcat_validity layout;
    memset(forms_payload, 'a', sizeof forms_payload);
    memcpy(forms_payload, form, sizeof *form);
    layout = evcat_layout(&editorial_image_form_set_entry, forms_payload, (uint32_t)sizeof *form + tail);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(&editorial_image_form_set_entry, forms_payload, (uint32_t)sizeof *form + tail);
}

static editorial_post_image_row forms_row(void) {
    editorial_post_image_row row = {.order = 0, .var_len = 6, .url_len = 21};
    memcpy(row.variant, "poster", 6);
    memcpy(row.url, "https://example.org/a", 21);
    return row;
}

static evcat_validity forms_images_check(uint8_t count, uint8_t rows, const editorial_post_image_row *row) {
    editorial_post_images_set images = {.event_id = {1}, .count = count};
    uint32_t length = (uint32_t)sizeof images + (uint32_t)rows * (uint32_t)sizeof *row;
    evcat_validity layout;
    memset(forms_payload, 0, sizeof forms_payload);
    memcpy(forms_payload, &images, sizeof images);
    for (size_t index = 0; index < rows; index++) {
        memcpy(forms_payload + sizeof images + index * sizeof *row, row, sizeof *row);
    }
    layout = evcat_layout(&editorial_post_images_set_entry, forms_payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(&editorial_post_images_set_entry, forms_payload, length);
}

static void t_forms_route_form_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_route_form_set), 140);
    CHECK_EQ_U64(test, offsetof(editorial_route_form_set, route_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_route_form_set, channel), 2);
    CHECK_EQ_U64(test, offsetof(editorial_route_form_set, parts), 3);
    CHECK_EQ_U64(test, offsetof(editorial_route_form_set, date_style), 4);
    CHECK_EQ_U64(test, offsetof(editorial_route_form_set, image_max), 5);
    CHECK_EQ_U64(test, offsetof(editorial_route_form_set, variant_count), 6);
    CHECK_EQ_U64(test, offsetof(editorial_route_form_set, enabled), 7);
    CHECK_EQ_U64(test, offsetof(editorial_route_form_set, lang_two), 8);
    CHECK_EQ_U64(test, offsetof(editorial_route_form_set, text_max_chars), 10);
    CHECK_EQ_U64(test, offsetof(editorial_route_form_set, variants), 12);
    CHECK_EQ_U64(test, editorial_route_form_set_entry.fixed_bytes, 140);
    CHECK_EQ_I64(test, editorial_route_form_set_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_route_form_set_entry), 172);
}

static void t_forms_image_form_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_image_form_set), 8);
    CHECK_EQ_U64(test, offsetof(editorial_image_form_set, prefix_bytes), 0);
    CHECK_EQ_U64(test, offsetof(editorial_image_form_set, channel), 2);
    CHECK_EQ_U64(test, offsetof(editorial_image_form_set, reserved), 3);
    CHECK_EQ_U64(test, editorial_image_form_set_entry.fixed_bytes, 8);
    CHECK_EQ_I64(test, editorial_image_form_set_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, editorial_image_form_set_entry.tail_max_bytes, 160);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_image_form_set_entry), 200);
}

static void t_forms_post_images_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_post_images_set), 24);
    CHECK_EQ_U64(test, offsetof(editorial_post_images_set, event_id), 0);
    CHECK_EQ_U64(test, offsetof(editorial_post_images_set, count), 16);
    CHECK_EQ_U64(test, offsetof(editorial_post_images_set, cut), 17);
    CHECK_EQ_U64(test, offsetof(editorial_post_images_set, reserved), 18);
    CHECK_EQ_U64(test, editorial_post_images_set_entry.fixed_bytes, 24);
    CHECK_EQ_I64(test, editorial_post_images_set_entry.tail, EV_TAIL_RECORDS);
    CHECK_EQ_U64(test, editorial_post_images_set_entry.tail_record_bytes, 296);
    CHECK_EQ_U64(test, editorial_post_images_set_entry.tail_max_bytes, 4736);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&editorial_post_images_set_entry), 4792);
}

static void t_forms_post_images_match_the_calendar_rows(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_post_images_set), sizeof(calendar_event_images_set));
    CHECK_EQ_U64(test, offsetof(editorial_post_images_set, count), offsetof(calendar_event_images_set, count));
    CHECK_EQ_U64(test, offsetof(editorial_post_images_set, cut), offsetof(calendar_event_images_set, cut));
    CHECK_EQ_U64(test, sizeof(editorial_post_image_row), sizeof(calendar_image_row));
    CHECK_EQ_U64(test, offsetof(editorial_post_image_row, order), offsetof(calendar_image_row, order));
    CHECK_EQ_U64(test, offsetof(editorial_post_image_row, var_len), offsetof(calendar_image_row, var_len));
    CHECK_EQ_U64(test, offsetof(editorial_post_image_row, reserved), offsetof(calendar_image_row, reserved));
    CHECK_EQ_U64(test, offsetof(editorial_post_image_row, url_len), offsetof(calendar_image_row, url_len));
    CHECK_EQ_U64(test, offsetof(editorial_post_image_row, pad), offsetof(calendar_image_row, pad));
    CHECK_EQ_U64(test, offsetof(editorial_post_image_row, variant), offsetof(calendar_image_row, variant));
    CHECK_EQ_U64(test, offsetof(editorial_post_image_row, url), offsetof(calendar_image_row, url));
    CHECK_EQ_U64(test, editorial_post_images_set_entry.tail_max_bytes,
                 calendar_event_images_set_entry.tail_max_bytes);
}

static void t_forms_limits_hold_stated_values(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_FORM_PART_TITLE, 1);
    CHECK_EQ_U64(test, EDITORIAL_FORM_PART_DATE, 2);
    CHECK_EQ_U64(test, EDITORIAL_FORM_PART_SHORT, 4);
    CHECK_EQ_U64(test, EDITORIAL_FORM_PART_FULL, 8);
    CHECK_EQ_U64(test, EDITORIAL_FORM_PART_LINEUP, 16);
    CHECK_EQ_U64(test, EDITORIAL_FORM_PART_DRESS, 32);
    CHECK_EQ_U64(test, EDITORIAL_FORM_PART_PRICES, 64);
    CHECK_EQ_U64(test, EDITORIAL_FORM_DATE_SHORT, 0);
    CHECK_EQ_U64(test, EDITORIAL_FORM_DATE_LONG, 1);
    CHECK_EQ_U64(test, EDITORIAL_FORM_VARIANT_BYTES, EDITORIAL_IMAGE_NAME_BYTES);
    CHECK_EQ_U64(test, EDITORIAL_FORM_ROUTES_MAX, EDITORIAL_ROUTES_MAX);
    CHECK_EQ_U64(test, EDITORIAL_FORM_CHANNELS_MAX, EDITORIAL_CHANNELS_MAX);
}

static void t_forms_route_form_route_channel_and_parts_bounds(ctest_t *test) {
    editorial_route_form_set form = {.route_id = 1, .channel = 1};
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_VALID);
    form.route_id = 0;
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_OUT_OF_RANGE);
    form.route_id = 65;
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_OUT_OF_RANGE);
    form.route_id = 64;
    form.channel = 0;
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_OUT_OF_RANGE);
    form.channel = 17;
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_OUT_OF_RANGE);
    form.channel = 16;
    form.parts = 127;
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_VALID);
    form.parts = 128;
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_OUT_OF_RANGE);
}

static void t_forms_route_form_style_and_picture_bounds(ctest_t *test) {
    editorial_route_form_set form = {.route_id = 1, .channel = 1, .date_style = 1, .image_max = 4,
                                     .variant_count = 4, .enabled = 1};
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_VALID);
    form.date_style = 2;
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_OUT_OF_RANGE);
    form.date_style = 0;
    form.image_max = 5;
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_OUT_OF_RANGE);
    form.image_max = 0;
    form.variant_count = 5;
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_OUT_OF_RANGE);
    form.variant_count = 0;
    form.enabled = 2;
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_OUT_OF_RANGE);
}

static void t_forms_route_form_length_bounds(ctest_t *test) {
    editorial_route_form_set form = {.route_id = 1, .channel = 1, .enabled = 1, .text_max_chars = 8192};
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&editorial_route_form_set_entry, forms_payload, 140), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&editorial_route_form_set_entry, forms_payload, 139), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&editorial_route_form_set_entry, forms_payload, 141), EVCAT_LONG);
    form.text_max_chars = 8193;
    CHECK_EQ_I64(test, forms_route_values(&form), EVCAT_OUT_OF_RANGE);
}

static void t_forms_image_form_bounds_and_tail(ctest_t *test) {
    editorial_image_form_set form = {.prefix_bytes = 160, .channel = 16};
    CHECK_EQ_I64(test, forms_prefix_check(&form, 160), EVCAT_VALID);
    CHECK_EQ_I64(test, forms_prefix_check(&form, 159), EVCAT_TAIL_MISMATCH);
    form.prefix_bytes = 161;
    CHECK_EQ_I64(test, forms_prefix_check(&form, 161), EVCAT_LONG);
    form.prefix_bytes = 0;
    CHECK_EQ_I64(test, forms_prefix_check(&form, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, forms_prefix_check(&form, 1), EVCAT_TAIL_MISMATCH);
    form.channel = 0;
    CHECK_EQ_I64(test, forms_prefix_check(&form, 0), EVCAT_OUT_OF_RANGE);
    form.channel = 17;
    CHECK_EQ_I64(test, forms_prefix_check(&form, 0), EVCAT_OUT_OF_RANGE);
    form.channel = 1;
    form.reserved[4] = 1;
    CHECK_EQ_I64(test, forms_prefix_check(&form, 0), EVCAT_NOT_ZERO);
}

static void t_forms_post_images_count_and_tail_agree(ctest_t *test) {
    editorial_post_image_row row = forms_row();
    CHECK_EQ_I64(test, forms_images_check(0, 0, &row), EVCAT_VALID);
    CHECK_EQ_I64(test, forms_images_check(1, 1, &row), EVCAT_VALID);
    CHECK_EQ_I64(test, forms_images_check(4, 4, &row), EVCAT_VALID);
    CHECK_EQ_I64(test, forms_images_check(1, 0, &row), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, forms_images_check(1, 2, &row), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, forms_images_check(5, 5, &row), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, forms_images_check(16, 16, &row), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, forms_images_check(17, 17, &row), EVCAT_LONG);
    CHECK_EQ_I64(test, forms_images_check(1, 1, &row), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&editorial_post_images_set_entry, forms_payload, 319), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&editorial_post_images_set_entry, forms_payload, 321), EVCAT_TAIL_MISMATCH);
}

static void t_forms_post_images_row_bounds(ctest_t *test) {
    editorial_post_image_row row = forms_row();
    row.var_len = 0;
    CHECK_EQ_I64(test, forms_images_check(1, 1, &row), EVCAT_OUT_OF_RANGE);
    row.var_len = 32;
    CHECK_EQ_I64(test, forms_images_check(1, 1, &row), EVCAT_VALID);
    row.var_len = 33;
    CHECK_EQ_I64(test, forms_images_check(1, 1, &row), EVCAT_OUT_OF_RANGE);
    row = forms_row();
    row.url_len = 8;
    CHECK_EQ_I64(test, forms_images_check(1, 1, &row), EVCAT_OUT_OF_RANGE);
    row.url_len = 9;
    CHECK_EQ_I64(test, forms_images_check(1, 1, &row), EVCAT_VALID);
    row.url_len = 256;
    CHECK_EQ_I64(test, forms_images_check(1, 1, &row), EVCAT_VALID);
    row.url_len = 257;
    CHECK_EQ_I64(test, forms_images_check(1, 1, &row), EVCAT_OUT_OF_RANGE);
}

static void t_forms_post_images_reserved_and_cut(ctest_t *test) {
    editorial_post_images_set images = {.event_id = {1}, .cut = 1};
    editorial_post_image_row row = forms_row();
    memcpy(forms_payload, &images, sizeof images);
    CHECK_EQ_I64(test, evcat_values(&editorial_post_images_set_entry, forms_payload, 24), EVCAT_VALID);
    images.cut = 2;
    memcpy(forms_payload, &images, sizeof images);
    CHECK_EQ_I64(test, evcat_values(&editorial_post_images_set_entry, forms_payload, 24), EVCAT_OUT_OF_RANGE);
    images.cut = 0;
    images.reserved[5] = 1;
    memcpy(forms_payload, &images, sizeof images);
    CHECK_EQ_I64(test, evcat_layout(&editorial_post_images_set_entry, forms_payload, 24), EVCAT_NOT_ZERO);
    row.reserved = 1;
    CHECK_EQ_I64(test, forms_images_check(1, 1, &row), EVCAT_NOT_ZERO);
    row = forms_row();
    row.pad[1] = 1;
    CHECK_EQ_I64(test, forms_images_check(1, 1, &row), EVCAT_NOT_ZERO);
}

CTEST_SUITE("editorial_forms",
            {"route_form_layout", t_forms_route_form_layout},
            {"image_form_layout", t_forms_image_form_layout},
            {"post_images_layout", t_forms_post_images_layout},
            {"post_images_match_the_calendar_rows", t_forms_post_images_match_the_calendar_rows},
            {"limits_hold_stated_values", t_forms_limits_hold_stated_values},
            {"route_form_route_channel_and_parts_bounds", t_forms_route_form_route_channel_and_parts_bounds},
            {"route_form_style_and_picture_bounds", t_forms_route_form_style_and_picture_bounds},
            {"route_form_length_bounds", t_forms_route_form_length_bounds},
            {"image_form_bounds_and_tail", t_forms_image_form_bounds_and_tail},
            {"post_images_count_and_tail_agree", t_forms_post_images_count_and_tail_agree},
            {"post_images_row_bounds", t_forms_post_images_row_bounds},
            {"post_images_reserved_and_cut", t_forms_post_images_reserved_and_cut})
