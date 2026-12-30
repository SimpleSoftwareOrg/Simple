#include "systems/posting/editorial/posting_length/posting_length.h"

#include "lib/fmt/jutf8/jutf8.h"

enum { UTF16_UNITS_OF_SURROGATE_PAIR = 2 };

bool posting_length_units(uint8_t service, core_str_t text, uint64_t *units) {
    size_t offset = 0;
    uint64_t total = 0;
    if (units == NULL || (text.ptr == NULL && text.len > 0)) return false;
    while (offset < text.len) {
        size_t width = json_utf8_seq_len((const unsigned char *)text.ptr + offset, text.len - offset);
        if (width == 0) return false;
        total += service == POSTING_LENGTH_SERVICE_TELEGRAM && width == UTF8_MAX_LENGTH ? UTF16_UNITS_OF_SURROGATE_PAIR : 1u;
        offset += width;
    }
    *units = total;
    return true;
}

posting_length posting_length_limits(const editorial_channel_desc *desc, bool pictured) {
    bool captioned = pictured && desc->caption_max_chars > 0;
    return (posting_length){.limit = captioned ? desc->caption_max_chars : desc->text_max_chars,
                            .bare_limit = desc->text_max_chars};
}

bool posting_length_fits(const editorial_channel_desc *desc, core_str_t text, bool pictured, posting_length *out) {
    *out = posting_length_limits(desc, pictured);
    if (out->limit == 0) return true;
    return posting_length_units(desc->service, text, &out->units) && out->units <= out->limit;
}

static void say_over(posting_view_buf *words, const posting_length *size) {
    posting_view_buf_cstr(words, "Refused: the text has ");
    posting_view_buf_u64(words, size->units);
    posting_view_buf_cstr(words, " characters, ");
    posting_view_buf_u64(words, size->units - size->limit);
    posting_view_buf_cstr(words, " over the ");
    posting_view_buf_u64(words, size->limit);
    posting_view_buf_cstr(words, " this channel allows with a picture (");
    if (size->bare_limit == 0) {
        posting_view_buf_cstr(words, "no limit without), so shorten it.");
        return;
    }
    posting_view_buf_u64(words, size->bare_limit);
    posting_view_buf_cstr(words, " without), so shorten it.");
}

static bool goes_with_picture(const posting_content_state *content, const editorial_post_drafted *draft) {
    posting_content_approval found;
    if (!posting_content_approval_of(content, draft->post_id, &found) || found.can_edit == 0) return draft->image_count > 0;
    return posting_content_stays_online(&found) ? found.live_picture != 0 : draft->image_count > 0;
}

__attribute__((noinline)) static bool caption_over_channel(const posting_content_state *content,
                                                           const editorial_post_drafted *draft, const char *text,
                                                           posting_length *size) {
    posting_content_channel found;
    if (!posting_content_channel_of(content, draft->channel, &found) || found.has_desc == 0) return false;
    return !posting_length_fits(&found.desc, (core_str_t){text, draft->text_bytes}, true, size);
}

bool posting_length_caption_over(const posting_content_state *content, const editorial_post_drafted *draft,
                                 const char *text, posting_view_buf *words) {
    posting_length size;
    if (!goes_with_picture(content, draft) || !caption_over_channel(content, draft, text, &size)) return false;
    say_over(words, &size);
    return true;
}
