#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

static reviews_answer_work reviews_answer_fuzz_work;
static reviews_answer_work reviews_answer_fuzz_helper_work;
static reviews_answer_item reviews_answer_fuzz_item;
static uint16_t reviews_answer_fuzz_accepted;
static size_t reviews_answer_fuzz_body_len;
static size_t reviews_answer_fuzz_huge_len;
static char reviews_answer_fuzz_body[40000];
static char reviews_answer_fuzz_huge_body[1050000];
static char reviews_answer_fuzz_token_body[4096];
static char reviews_answer_fuzz_id_buffer[300];
static char reviews_answer_fuzz_name_buffer[400];
static char reviews_answer_fuzz_preimage[400];
static char reviews_answer_fuzz_time_buffer[64];

static void reviews_answer_fuzz_sink(void *context, const reviews_answer_item *item) {
    (void)context;
    (void)item;
    reviews_answer_fuzz_accepted += 1U;
}

static core_str_t reviews_answer_fuzz_raw(const uint8_t *data, size_t size) {
    core_str_t raw = {NULL, 0};
    if (size > 0U) memcpy(&raw.ptr, &data, sizeof raw.ptr);
    raw.len = size;
    return raw;
}

static const char *reviews_answer_fuzz_comment_prefix(void) {
    return "{\"reviews\":[{\"reviewId\":\"rev-1\","
           "\"name\":\"accounts/100001/locations/200002/reviews/rev-1\","
           "\"starRating\":\"FIVE\",\"updateTime\":\"2026-02-01T08:00:00Z\",\"comment\":\"";
}

static bool reviews_answer_fuzz_build_many(size_t count) {
    static const char prefix[] = "{\"reviews\":[";
    static const char suffix[] = "]}";
    static const char item[] =
        "{\"reviewId\":\"rev-many\",\"name\":\"accounts/100001/locations/200002/reviews/rev-many\","
        "\"starRating\":\"FIVE\",\"comment\":\"ok\",\"updateTime\":\"2026-02-01T08:00:00Z\"}";
    size_t used = sizeof prefix - 1U;
    size_t item_len = sizeof item - 1U;
    if (used + sizeof suffix > sizeof reviews_answer_fuzz_body) return false;
    memcpy(reviews_answer_fuzz_body, prefix, used);
    for (size_t index = 0; index < count; index++) {
        if (index > 0U) {
            if (used + 1U >= sizeof reviews_answer_fuzz_body) return false;
            reviews_answer_fuzz_body[used] = ',';
            used += 1U;
        }
        if (used + item_len + sizeof suffix > sizeof reviews_answer_fuzz_body) return false;
        memcpy(reviews_answer_fuzz_body + used, item, item_len);
        used += item_len;
    }
    memcpy(reviews_answer_fuzz_body + used, suffix, sizeof suffix);
    reviews_answer_fuzz_body_len = used + sizeof suffix - 1U;
    return true;
}

static bool reviews_answer_fuzz_build_comment(size_t decoded, bool escaped) {
    static const char suffix[] = "\"}]}";
    const char *prefix = reviews_answer_fuzz_comment_prefix();
    size_t prefix_len = strlen(prefix);
    size_t content_len = escaped ? decoded * 2U : decoded;
    size_t suffix_len = sizeof suffix - 1U;
    if (decoded == 0U || prefix_len + content_len + suffix_len + 1U > sizeof reviews_answer_fuzz_body) return false;
    memcpy(reviews_answer_fuzz_body, prefix, prefix_len);
    size_t used = prefix_len;
    if (escaped) {
        for (size_t index = 0; index < decoded; index++) {
            reviews_answer_fuzz_body[used] = '\\';
            reviews_answer_fuzz_body[used + 1U] = 'n';
            used += 2U;
        }
    } else {
        memset(reviews_answer_fuzz_body + used, 'a', decoded);
        used += decoded;
    }
    memcpy(reviews_answer_fuzz_body + used, suffix, suffix_len + 1U);
    reviews_answer_fuzz_body_len = used + suffix_len;
    return true;
}

static bool reviews_answer_fuzz_build_nested(size_t total_depth) {
    size_t arrays;
    size_t used = 0;
    if (total_depth < 2U) return false;
    arrays = total_depth - 1U;
    if (arrays * 2U + 9U > sizeof reviews_answer_fuzz_body) return false;
    memcpy(reviews_answer_fuzz_body, "{\"x\":", 5);
    used = 5;
    for (size_t index = 0; index < arrays; index++) reviews_answer_fuzz_body[used++] = '[';
    reviews_answer_fuzz_body[used++] = '0';
    for (size_t index = 0; index < arrays; index++) reviews_answer_fuzz_body[used++] = ']';
    reviews_answer_fuzz_body[used++] = '}';
    reviews_answer_fuzz_body[used] = '\0';
    reviews_answer_fuzz_body_len = used;
    return true;
}

static bool reviews_answer_fuzz_build_token(size_t length, char symbol) {
    static const char prefix[] = "{\"nextPageToken\":\"";
    static const char suffix[] = "\"}";
    size_t prefix_len = sizeof prefix - 1U;
    size_t suffix_len = sizeof suffix - 1U;
    if (prefix_len + length + suffix_len + 1U > sizeof reviews_answer_fuzz_token_body) return false;
    memcpy(reviews_answer_fuzz_token_body, prefix, prefix_len);
    memset(reviews_answer_fuzz_token_body + prefix_len, symbol, length);
    memcpy(reviews_answer_fuzz_token_body + prefix_len + length, suffix, suffix_len + 1U);
    reviews_answer_fuzz_body_len = prefix_len + length + suffix_len;
    return true;
}

static bool reviews_answer_fuzz_build_lengths(size_t id_len, size_t name_len) {
    static const char prefix[] = "{\"reviews\":[{\"reviewId\":\"";
    static const char middle[] = "\",\"name\":\"";
    static const char suffix[] =
        "\",\"starRating\":\"FIVE\",\"comment\":\"ok\",\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    size_t prefix_len = sizeof prefix - 1U;
    size_t middle_len = sizeof middle - 1U;
    size_t suffix_len = sizeof suffix - 1U;
    if (id_len >= sizeof reviews_answer_fuzz_id_buffer || name_len >= sizeof reviews_answer_fuzz_name_buffer) return false;
    if (prefix_len + id_len + middle_len + name_len + suffix_len + 1U > sizeof reviews_answer_fuzz_body) return false;
    memset(reviews_answer_fuzz_id_buffer, 'r', id_len);
    memset(reviews_answer_fuzz_name_buffer, 'n', name_len);
    size_t used = 0;
    memcpy(reviews_answer_fuzz_body + used, prefix, prefix_len);
    used += prefix_len;
    memcpy(reviews_answer_fuzz_body + used, reviews_answer_fuzz_id_buffer, id_len);
    used += id_len;
    memcpy(reviews_answer_fuzz_body + used, middle, middle_len);
    used += middle_len;
    memcpy(reviews_answer_fuzz_body + used, reviews_answer_fuzz_name_buffer, name_len);
    used += name_len;
    memcpy(reviews_answer_fuzz_body + used, suffix, suffix_len + 1U);
    reviews_answer_fuzz_body_len = used + suffix_len;
    return true;
}

static bool reviews_answer_fuzz_build_huge(void) {
    static const char prefix[] = "{\"x\":\"";
    static const char suffix[] =
        "\",\"reviews\":[{\"reviewId\":\"rev-1\",\"name\":\"n\",\"starRating\":\"FIVE\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\",\"comment\":\"ok\"}]}";
    size_t prefix_len = sizeof prefix - 1U;
    size_t suffix_len = sizeof suffix - 1U;
    if (prefix_len + 1048576U + suffix_len + 1U > sizeof reviews_answer_fuzz_huge_body) return false;
    memcpy(reviews_answer_fuzz_huge_body, prefix, prefix_len);
    memset(reviews_answer_fuzz_huge_body + prefix_len, 'a', 1048576U);
    memcpy(reviews_answer_fuzz_huge_body + prefix_len + 1048576U, suffix, suffix_len + 1U);
    reviews_answer_fuzz_huge_len = prefix_len + 1048576U + suffix_len;
    return true;
}

static bool reviews_answer_fuzz_build_low(uint8_t mode, const uint8_t *data, size_t size, uint8_t selector) {
    uint8_t first = 0U;
    if (size > 0U) first = data[0];
    if (mode == 1U) return reviews_answer_fuzz_build_many((size_t)(first % 70U) + 1U);
    if (mode == 2U) return reviews_answer_fuzz_build_comment(16382U + (size_t)(first % 5U), (selector & 32U) != 0U);
    if (mode == 3U) return reviews_answer_fuzz_build_nested(15U + (size_t)(first % 4U));
    return false;
}

static bool reviews_answer_fuzz_build_high(uint8_t mode, const uint8_t *data, size_t size, uint8_t selector) {
    uint8_t first = 0U;
    uint8_t second = 0U;
    if (size > 0U) first = data[0];
    if (size > 1U) second = data[1];
    if (mode == 4U) {
        if ((selector & 32U) != 0U) return reviews_answer_fuzz_build_token(339U + (size_t)(first % 5U), '/');
        return reviews_answer_fuzz_build_token(1022U + (size_t)(first % 6U), 'a');
    }
    if (mode == 5U) {
        return reviews_answer_fuzz_build_lengths(255U + (size_t)(first % 4U), 359U + (size_t)(second % 4U));
    }
    if (mode == 6U && (selector & 128U) != 0U) return reviews_answer_fuzz_build_huge();
    return false;
}

static bool reviews_answer_fuzz_build_mode(uint8_t mode, const uint8_t *data, size_t size, uint8_t selector) {
    if (mode >= 1U && mode <= 3U) return reviews_answer_fuzz_build_low(mode, data, size, selector);
    if (mode >= 4U && mode <= 6U) return reviews_answer_fuzz_build_high(mode, data, size, selector);
    return false;
}

static void reviews_answer_fuzz_configure(const uint8_t *data, size_t size, uint8_t selector) {
    memset(&reviews_answer_fuzz_work, 0, sizeof reviews_answer_fuzz_work);
    reviews_answer_fuzz_accepted = 0;
    if ((selector & 1U) != 0U) {
        memcpy(reviews_answer_fuzz_work.target_account, "100001", 6);
        memcpy(reviews_answer_fuzz_work.target_location, "200002", 6);
        reviews_answer_fuzz_work.target_account_bytes = 6;
        reviews_answer_fuzz_work.target_location_bytes = 6;
        reviews_answer_fuzz_work.has_target = 1;
    }
    if ((selector & 2U) != 0U) {
        int64_t cutoff = 0;
        size_t copy = size > 8U ? 8U : size;
        if (copy > 0U) memcpy(&cutoff, data, copy);
        reviews_answer_fuzz_work.cutoff.utc = cutoff;
    }
}

static core_str_t reviews_answer_fuzz_make_body(const uint8_t *data, size_t size, uint8_t selector) {
    core_str_t body = {NULL, 0};
    uint8_t mode = (uint8_t)((selector >> 2U) & 7U);
    reviews_answer_fuzz_configure(data, size, selector);
    if (reviews_answer_fuzz_build_mode(mode, data, size, selector)) {
        if (mode == 6U && (selector & 128U) != 0U) {
            body.ptr = reviews_answer_fuzz_huge_body;
            body.len = reviews_answer_fuzz_huge_len;
            return body;
        }
        body.ptr = (mode == 4U) ? reviews_answer_fuzz_token_body : reviews_answer_fuzz_body;
        body.len = reviews_answer_fuzz_body_len;
        return body;
    }
    if (size > 0U) memcpy(&body.ptr, &data, sizeof body.ptr);
    body.len = size;
    return body;
}

static void reviews_answer_fuzz_parse_answer(const uint8_t *data, size_t size, uint8_t selector) {
    core_str_t body = reviews_answer_fuzz_make_body(data, size, selector);
    static const reviews_answer_sink_ops sink_ops = {.sink = reviews_answer_fuzz_sink};
    (void)reviews_answer_parse_envelope(&reviews_answer_fuzz_work, body, &sink_ops, NULL);
    memset(reviews_answer_fuzz_work.reader.text, 0, sizeof reviews_answer_fuzz_work.reader.text);
}

static void reviews_answer_fuzz_helpers_json(const uint8_t *data, size_t size, uint8_t selector) {
    core_str_t raw = reviews_answer_fuzz_raw(data, size);
    uint64_t value = 0;
    core_str_t text = {NULL, 0};
    char room[32];
    jpull_tok_t saved;
    memset(&reviews_answer_fuzz_helper_work, 0, sizeof reviews_answer_fuzz_helper_work);
    (void)reviews_answer_reader_open(NULL, raw);
    (void)reviews_answer_reader_open(&reviews_answer_fuzz_helper_work.reader, raw);
    if (reviews_answer_reader_open(&reviews_answer_fuzz_helper_work.reader, raw)) {
        jpull_kind_t kind = reviews_answer_next_tok(&reviews_answer_fuzz_helper_work.reader);
        (void)reviews_answer_read_u64(&reviews_answer_fuzz_helper_work.reader, kind,
                                      (uint64_t)selector + 1U, &value);
        (void)reviews_answer_read_str(&reviews_answer_fuzz_helper_work.reader, kind, &text);
        memset(&saved, 0, sizeof saved);
        if (kind == JP_KEY) {
            (void)reviews_answer_save_key(&reviews_answer_fuzz_helper_work.reader, room, &saved);
            (void)reviews_answer_key_is(&saved, "name");
        }
        (void)reviews_answer_skip_value(&reviews_answer_fuzz_helper_work.reader, kind);
    }
    (void)reviews_answer_raw_str_len(raw, size > 0U ? data[0] : 0U);
    (void)reviews_answer_raw_str_len(raw, (uint64_t)size + 1U);
}

static void reviews_answer_fuzz_helpers_hash(const uint8_t *data, size_t size) {
    core_str_t raw = reviews_answer_fuzz_raw(data, size);
    uint8_t out_hash[SOURCES_HASH_BYTES];
    reviews_answer_stamp stamp = {.utc = 1769932800, .nanos = size > 3U ? (uint32_t)data[3] : 0U, .reserved = 0};
    memset(reviews_answer_fuzz_preimage, 'a', sizeof reviews_answer_fuzz_preimage);
    (void)reviews_answer_thread_hash(raw, out_hash);
    (void)reviews_answer_sender_hash(raw, out_hash);
    (void)reviews_answer_ext_hash(raw, &stamp, out_hash);
    (void)reviews_answer_text_hash(raw, out_hash);
    (void)reviews_answer_thread_hash((core_str_t){reviews_answer_fuzz_preimage, 372}, out_hash);
    (void)reviews_answer_thread_hash((core_str_t){reviews_answer_fuzz_preimage, 373}, out_hash);
    (void)reviews_answer_sender_hash((core_str_t){reviews_answer_fuzz_preimage, 374}, out_hash);
    (void)reviews_answer_sender_hash((core_str_t){reviews_answer_fuzz_preimage, 375}, out_hash);
    (void)reviews_answer_ext_hash((core_str_t){reviews_answer_fuzz_preimage, 354}, &stamp, out_hash);
    (void)reviews_answer_ext_hash((core_str_t){reviews_answer_fuzz_preimage, 355}, &stamp, out_hash);
    (void)reviews_answer_ext_hash(raw, &stamp, NULL);
    (void)reviews_answer_text_hash(raw, NULL);
}

static void reviews_answer_fuzz_helpers_time(const uint8_t *data, size_t size) {
    core_str_t raw = reviews_answer_fuzz_raw(data, size);
    reviews_answer_stamp stamp = {0, 0, 0};
    reviews_answer_stamp other = {.utc = 1769932800, .nanos = 7, .reserved = 0};
    uint16_t milli = 0;
    static const char time_template[] = "2026-02-01T08:00:00.123456789+02:00";
    (void)reviews_answer_parse_rfc3339(raw, &stamp);
    memcpy(reviews_answer_fuzz_time_buffer, time_template, sizeof time_template);
    if (size > 0U) reviews_answer_fuzz_time_buffer[data[0] % (sizeof time_template - 1U)] = (char)data[0];
    (void)reviews_answer_parse_rfc3339(core_str_from_cstr(reviews_answer_fuzz_time_buffer), &stamp);
    (void)reviews_answer_parse_rating(raw, &milli);
    (void)reviews_answer_stamp_cmp(&stamp, &other);
    (void)reviews_answer_sat_add((uint16_t)milli, (uint16_t)size);
}

static void reviews_answer_fuzz_helpers_direct_objects(core_str_t raw) {
    memset(&reviews_answer_fuzz_helper_work, 0, sizeof reviews_answer_fuzz_helper_work);
    if (reviews_answer_reader_open(&reviews_answer_fuzz_helper_work.reader, raw)) {
        jpull_kind_t kind = reviews_answer_next_tok(&reviews_answer_fuzz_helper_work.reader);
        if (kind == JP_BEGIN_OBJ) {
            (void)reviews_answer_parse_item(&reviews_answer_fuzz_helper_work, raw, &reviews_answer_fuzz_item);
        }
    }
    memset(&reviews_answer_fuzz_helper_work, 0, sizeof reviews_answer_fuzz_helper_work);
    if (reviews_answer_reader_open(&reviews_answer_fuzz_helper_work.reader, raw)) {
        if (reviews_answer_next_tok(&reviews_answer_fuzz_helper_work.reader) == JP_BEGIN_OBJ) {
            (void)reviews_answer_parse_error_obj(&reviews_answer_fuzz_helper_work);
        }
    }
    memset(&reviews_answer_fuzz_helper_work, 0, sizeof reviews_answer_fuzz_helper_work);
    if (reviews_answer_reader_open(&reviews_answer_fuzz_helper_work.reader, raw)) {
        if (reviews_answer_next_tok(&reviews_answer_fuzz_helper_work.reader) == JP_BEGIN_ARR) {
            (void)reviews_answer_parse_reviews_array(&reviews_answer_fuzz_helper_work, raw);
        }
    }
}

static void reviews_answer_fuzz_helpers_direct_root(core_str_t raw, uint8_t selector) {
    static const char *const keys[] = {"reviewId", "name", "reviews", "error", "averageRating"};
    size_t key_index = (size_t)(selector % 5U);
    jpull_tok_t key = {.kind = JP_KEY, .text = core_str_from_cstr(keys[key_index])};
    memset(&reviews_answer_fuzz_helper_work, 0, sizeof reviews_answer_fuzz_helper_work);
    if (reviews_answer_reader_open(&reviews_answer_fuzz_helper_work.reader, raw)) {
        jpull_kind_t kind = reviews_answer_next_tok(&reviews_answer_fuzz_helper_work.reader);
        (void)reviews_answer_parse_root_scalar(&reviews_answer_fuzz_helper_work, &key, kind);
    }
    memset(&reviews_answer_fuzz_helper_work, 0, sizeof reviews_answer_fuzz_helper_work);
    if (reviews_answer_reader_open(&reviews_answer_fuzz_helper_work.reader, raw)) {
        (void)reviews_answer_parse_handle_root_key(&reviews_answer_fuzz_helper_work, &key, raw);
    }
}

static void reviews_answer_fuzz_helpers_steps(core_str_t raw) {
    memset(&reviews_answer_fuzz_helper_work, 0, sizeof reviews_answer_fuzz_helper_work);
    if (!reviews_answer_parse_begin(&reviews_answer_fuzz_helper_work, raw)) {
        (void)reviews_answer_parse_step(&reviews_answer_fuzz_helper_work, raw);
        return;
    }
    for (size_t index = 0; index < 256U; index++) {
        uint8_t step = reviews_answer_parse_step(&reviews_answer_fuzz_helper_work, raw);
        if (step != 1U) break;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t selector = 0U;
    if (size > 0U) selector = data[0];
    core_str_t raw = reviews_answer_fuzz_raw(data, size);
    reviews_answer_fuzz_parse_answer(data, size, selector);
    reviews_answer_fuzz_helpers_json(data, size, selector);
    reviews_answer_fuzz_helpers_hash(data, size);
    reviews_answer_fuzz_helpers_time(data, size);
    reviews_answer_fuzz_helpers_direct_objects(raw);
    reviews_answer_fuzz_helpers_direct_root(raw, selector);
    reviews_answer_fuzz_helpers_steps(raw);
    return 0;
}
