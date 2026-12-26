#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posting_columns/src/posting_columns_internal.h"

enum {
    POSTING_COLUMNS_NIBBLE_BITS = 4,
    POSTING_COLUMNS_NIBBLE_MASK = 0x0F,
    POSTING_COLUMNS_OPEN_ROOM = 40
};

static void posting_columns_hex_encode(const uint8_t value[POSTING_COLUMNS_ID_BYTES],
                                       char hex[POSTING_COLUMNS_ID_HEX_BYTES]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < POSTING_COLUMNS_ID_BYTES; index++) {
        hex[index * 2u] = digits[(value[index] >> POSTING_COLUMNS_NIBBLE_BITS) & POSTING_COLUMNS_NIBBLE_MASK];
        hex[index * 2u + 1u] = digits[value[index] & POSTING_COLUMNS_NIBBLE_MASK];
    }
}

static void posting_columns_put_id(rows *builder, uint8_t key, uint8_t present,
                                   const uint8_t value[POSTING_COLUMNS_ID_BYTES]) {
    char hex[POSTING_COLUMNS_ID_HEX_BYTES];
    if (present == 0u) {
        return;
    }
    posting_columns_hex_encode(value, hex);
    rows_text(builder, key, (core_str_t){hex, sizeof hex});
}

static void posting_columns_put_open_post(rows *builder, uint8_t present,
                                          const uint8_t post_id[POSTING_COLUMNS_ID_BYTES]) {
    static const char prefix[] = "post:";
    char link[POSTING_COLUMNS_OPEN_ROOM];
    size_t prefix_len = sizeof prefix - 1u;
    if (present == 0u) {
        return;
    }
    memcpy(link, prefix, prefix_len);
    posting_columns_hex_encode(post_id, link + prefix_len);
    rows_text(builder, POSTING_COLUMNS_KEY_OPEN, (core_str_t){link, prefix_len + POSTING_COLUMNS_ID_HEX_BYTES});
}

static void posting_columns_put_text(rows *builder, uint8_t key, core_str_t text) {
    if (text.ptr != NULL && text.len > 0u) {
        rows_text(builder, key, text);
    }
}

static void posting_columns_put_masked(rows *builder, uint8_t key, core_str_t text) {
    if (text.ptr != NULL && text.len > 0u) {
        rows_text_masked(builder, key, text, ROWS_MASK_SPACE);
    }
}

static bool posting_columns_is_hex_lower(unsigned char byte) {
    return (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
}

static bool posting_columns_hash_valid(core_str_t hash) {
    if (hash.ptr == NULL || hash.len == 0u || hash.len > POSTING_COLUMNS_HASH_MAX_BYTES) {
        return false;
    }
    for (size_t index = 0; index < hash.len; index++) {
        if (!posting_columns_is_hex_lower((unsigned char)hash.ptr[index])) {
            return false;
        }
    }
    return true;
}

static void posting_columns_put_state(rows *builder, uint8_t key, uint8_t words_key, uint8_t state) {
    if (state == POSTING_COLUMNS_STATE_NONE || state > POSTING_COLUMNS_STATE_COUNT) {
        return;
    }
    rows_text(builder, key, core_str_from_cstr(posting_columns_states.rows[state - 1u].word));
    rows_text(builder, words_key, core_str_from_cstr(posting_columns_states.rows[state - 1u].shown));
}

static void posting_columns_put_item_head(rows *builder, const posting_columns_item *item, uint32_t unread) {
    posting_columns_put_id(builder, POSTING_COLUMNS_KEY_ID, item->has_item_id, item->item_id);
    posting_columns_put_open_post(builder, item->has_post_id, item->post_id);
    posting_columns_put_id(builder, POSTING_COLUMNS_KEY_POST, item->has_post_id, item->post_id);
    posting_columns_put_id(builder, POSTING_COLUMNS_KEY_PUB, item->has_pub_id, item->pub_id);
    if ((unread & POSTING_COLUMNS_UNREAD_TITLE) == 0u) {
        posting_columns_put_masked(builder, POSTING_COLUMNS_KEY_TITLE, item->title);
    }
    if (item->has_night != 0u && (unread & POSTING_COLUMNS_UNREAD_DAY) == 0u) {
        rows_signed(builder, POSTING_COLUMNS_KEY_NIGHT, item->night);
    }
    posting_columns_put_masked(builder, POSTING_COLUMNS_KEY_CHANNEL, item->channel);
    posting_columns_put_state(builder, POSTING_COLUMNS_KEY_STATE, POSTING_COLUMNS_KEY_STATE_WORDS, item->state);
}

static void posting_columns_put_item_tail(rows *builder, const posting_columns_item *item, uint32_t unread,
                                          bool with_approve) {
    if ((unread & POSTING_COLUMNS_UNREAD_LEAVES) == 0u) {
        if (item->leaves > 0) {
            rows_signed(builder, POSTING_COLUMNS_KEY_LEAVES, item->leaves);
        }
        posting_columns_put_masked(builder, POSTING_COLUMNS_KEY_LEAVES_WORDS, item->leaves_words);
    }
    posting_columns_put_masked(builder, POSTING_COLUMNS_KEY_NEEDS, item->needs);
    posting_columns_put_masked(builder, POSTING_COLUMNS_KEY_STEP, item->step);
    rows_unsigned(builder, POSTING_COLUMNS_KEY_STEP_KIND, item->step_kind);
    if ((unread & POSTING_COLUMNS_UNREAD_PICTURES) == 0u) {
        posting_columns_put_text(builder, POSTING_COLUMNS_KEY_PICTURE, item->picture);
        rows_unsigned(builder, POSTING_COLUMNS_KEY_PICTURE_STATE, item->picture_state);
    }
    posting_columns_put_masked(builder, POSTING_COLUMNS_KEY_LANG, item->lang);
    rows_unsigned(builder, POSTING_COLUMNS_KEY_TEST, item->test != 0u ? 1u : 0u);
    if (with_approve) {
        rows_unsigned(builder, POSTING_COLUMNS_KEY_CAN_APPROVE, item->can_approve != 0u ? 1u : 0u);
    }
}

static void posting_columns_put_item(rows *builder, const posting_columns_item *item, uint32_t unread,
                                     bool with_approve) {
    posting_columns_put_item_head(builder, item, unread);
    posting_columns_put_item_tail(builder, item, unread, with_approve);
}

void posting_columns_put_waiting(rows *builder, const posting_columns_waiting *waiting) {
    if (builder == NULL || waiting == NULL || waiting->item.has_item_id == 0u) {
        return;
    }
    rows_begin(builder, POSTING_COLUMNS_SHAPE_WAITING);
    posting_columns_put_item(builder, &waiting->item, 0u, false);
    posting_columns_put_masked(builder, POSTING_COLUMNS_KEY_BEGINNING, waiting->beginning);
}

static void posting_columns_put_show_when(rows *builder, const posting_columns_show *show, uint32_t unread) {
    posting_columns_put_id(builder, POSTING_COLUMNS_KEY_EVENT, show->has_event_id, show->event_id);
    rows_unsigned(builder, POSTING_COLUMNS_KEY_REVISION, show->revision);
    if ((unread & POSTING_COLUMNS_UNREAD_GOES_TO) == 0u) {
        posting_columns_put_masked(builder, POSTING_COLUMNS_KEY_GOES_TO, show->goes_to);
    }
    if (show->has_day != 0u && (unread & POSTING_COLUMNS_UNREAD_DAY) == 0u) {
        rows_signed(builder, POSTING_COLUMNS_KEY_DAY, show->day);
    }
    if (show->starts > 0 && (unread & POSTING_COLUMNS_UNREAD_STARTS) == 0u) {
        rows_signed(builder, POSTING_COLUMNS_KEY_STARTS, show->starts);
    }
    if (show->ends > 0 && (unread & POSTING_COLUMNS_UNREAD_STARTS) == 0u) {
        rows_signed(builder, POSTING_COLUMNS_KEY_ENDS, show->ends);
    }
}

static void posting_columns_put_prices(rows *builder, core_str_t prices) {
    if (prices.ptr == NULL || prices.len == 0u) {
        return;
    }
    if (memchr(prices.ptr, '\n', prices.len) != NULL) {
        rows_text(builder, POSTING_COLUMNS_KEY_PRICES, prices);
        return;
    }
    rows_text_masked(builder, POSTING_COLUMNS_KEY_PRICES, prices, ROWS_MASK_SPACE);
}

static void posting_columns_put_show_deed(rows *builder, const posting_columns_show *show, uint32_t unread) {
    if ((unread & POSTING_COLUMNS_UNREAD_PRICES) == 0u || show->prices.len > 0u) {
        posting_columns_put_prices(builder, show->prices);
    }
    if ((unread & POSTING_COLUMNS_UNREAD_BUTTON) == 0u) {
        posting_columns_put_masked(builder, POSTING_COLUMNS_KEY_BUTTON, show->button);
    }
    if ((unread & POSTING_COLUMNS_UNREAD_DEED) == 0u) {
        if (show->deed != POSTING_COLUMNS_DEED_NONE) {
            rows_unsigned(builder, POSTING_COLUMNS_KEY_DEED, show->deed);
        }
        posting_columns_put_masked(builder, POSTING_COLUMNS_KEY_DEED_WORDS, show->deed_words);
    }
}

static void posting_columns_put_show_body(rows *builder, const posting_columns_show *show, uint32_t unread) {
    const posting_columns_channel_pair *channel = posting_columns_channel_pair_of(show->channel_state);
    posting_columns_put_masked(builder, POSTING_COLUMNS_KEY_WRITTEN, show->written);
    if ((unread & POSTING_COLUMNS_UNREAD_TEXT) == 0u) {
        posting_columns_put_text(builder, POSTING_COLUMNS_KEY_TEXT, show->text);
    }
    if ((unread & POSTING_COLUMNS_UNREAD_HASH) == 0u) {
        posting_columns_put_text(builder, POSTING_COLUMNS_KEY_HASH, show->hash);
    }
    posting_columns_put_masked(builder, POSTING_COLUMNS_KEY_STATE_SAYS, show->state_says);
    if (channel != NULL) {
        rows_text(builder, POSTING_COLUMNS_KEY_CHANNEL_STATE, core_str_from_cstr(channel->word));
        rows_text(builder, POSTING_COLUMNS_KEY_CHANNEL_STATE_WORDS, core_str_from_cstr(channel->shown));
    }
    rows_unsigned(builder, POSTING_COLUMNS_KEY_CAN_DELETE, show->can_delete != 0u ? 1u : 0u);
    rows_unsigned(builder, POSTING_COLUMNS_KEY_UNREAD, unread);
}

static bool posting_columns_hash_needed(const posting_columns_show *show) {
    if (show->item.can_approve != 0u) {
        return true;
    }
    return show->hash.ptr != NULL && show->hash.len > 0u;
}

static uint32_t posting_columns_show_unread_of(const posting_columns_show *show) {
    uint32_t unread = show->unread;
    if (show->text.ptr != NULL && show->text.len > POSTING_COLUMNS_TEXT_MAX_BYTES) {
        unread |= POSTING_COLUMNS_UNREAD_TEXT;
    }
    if (posting_columns_hash_needed(show) && !posting_columns_hash_valid(show->hash)) {
        unread |= POSTING_COLUMNS_UNREAD_HASH;
    }
    return unread;
}

void posting_columns_put_show(rows *builder, const posting_columns_show *show) {
    uint32_t unread = 0u;
    posting_columns_item item;
    if (builder == NULL || show == NULL || show->item.has_item_id == 0u) {
        return;
    }
    unread = posting_columns_show_unread_of(show);
    item = show->item;
    if (unread != 0u) {
        item.can_approve = 0u;
    }
    rows_begin(builder, POSTING_COLUMNS_SHAPE_SHOW);
    posting_columns_put_item(builder, &item, unread, true);
    posting_columns_put_show_when(builder, show, unread);
    posting_columns_put_show_deed(builder, show, unread);
    posting_columns_put_show_body(builder, show, unread);
}

void posting_columns_put_picture(rows *builder, const posting_columns_picture *picture) {
    if (builder == NULL || picture == NULL || picture->has_item_id == 0u) {
        return;
    }
    rows_begin(builder, POSTING_COLUMNS_SHAPE_PICTURE);
    posting_columns_put_id(builder, POSTING_COLUMNS_PIC_KEY_ID, picture->has_item_id, picture->item_id);
    posting_columns_put_text(builder, POSTING_COLUMNS_PIC_KEY_PICTURE, picture->picture);
    posting_columns_put_masked(builder, POSTING_COLUMNS_PIC_KEY_NAME, picture->name);
}

void posting_columns_put_place(rows *builder, const posting_columns_place *place) {
    if (builder == NULL || place == NULL || place->has_item_id == 0u) {
        return;
    }
    rows_begin(builder, POSTING_COLUMNS_SHAPE_PLACE);
    posting_columns_put_id(builder, POSTING_COLUMNS_PLACE_KEY_ID, place->has_item_id, place->item_id);
    posting_columns_put_masked(builder, POSTING_COLUMNS_PLACE_KEY_CHANNEL, place->channel);
    posting_columns_put_state(builder, POSTING_COLUMNS_PLACE_KEY_STATE, POSTING_COLUMNS_PLACE_KEY_STATE_WORDS,
                              place->state);
    if (place->since > 0) {
        rows_signed(builder, POSTING_COLUMNS_PLACE_KEY_SINCE, place->since);
    }
    posting_columns_put_masked(builder, POSTING_COLUMNS_PLACE_KEY_ADDRESS, place->address);
    rows_unsigned(builder, POSTING_COLUMNS_PLACE_KEY_VERSION, place->version);
    posting_columns_put_masked(builder, POSTING_COLUMNS_PLACE_KEY_SAYS, place->says);
}

void posting_columns_put_note(rows *builder, const posting_columns_note *note) {
    if (builder == NULL || note == NULL || note->note_id.ptr == NULL || note->note_id.len == 0u) {
        return;
    }
    rows_begin(builder, POSTING_COLUMNS_SHAPE_NOTE);
    posting_columns_put_text(builder, POSTING_COLUMNS_NOTE_KEY_ID, note->note_id);
    posting_columns_put_text(builder, POSTING_COLUMNS_NOTE_KEY_TEXT, note->text);
}
