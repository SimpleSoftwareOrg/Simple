#include <string.h>

#include "ctest/ctest.h"
#include "tools/postshadow/postshadow.h"

enum { EXP_ERR_BUF = 8192, EXP_ERR_MAX = 32, EXP_BIG_CAP = 327680, EXP_SMALL_CAP = 4096 };

typedef struct postshadow_exp_errs {
    char data[EXP_ERR_BUF];
    size_t offsets[EXP_ERR_MAX];
    size_t count;
    size_t used;
} postshadow_exp_errs;

static postshadow_export exp_store;
static postshadow_exp_errs exp_errs;
static unsigned char exp_big_buf[EXP_BIG_CAP];
static unsigned char exp_small_buf[EXP_SMALL_CAP];

static bool postshadow_exp_sink_line(void *context, core_str_t line) {
    postshadow_exp_errs *errs = context;
    if (errs->count >= EXP_ERR_MAX || line.len + 1u > sizeof errs->data - errs->used) return false;
    if (line.len > 0) memcpy(errs->data + errs->used, line.ptr, line.len);
    errs->data[errs->used + line.len] = '\0';
    errs->offsets[errs->count] = errs->used;
    errs->count += 1;
    errs->used += line.len + 1u;
    return true;
}

static bool postshadow_exp_parse_cstr(const char *text, postshadow_exp_errs *errs) {
    postshadow_sink sink = {errs, postshadow_exp_sink_line};
    size_t length = strlen(text);
    memset(errs, 0, sizeof *errs);
    if (length > sizeof exp_small_buf) return false;
    if (length > 0) memcpy(exp_small_buf, text, length);
    return postshadow_export_parse(&exp_store, exp_small_buf, length, sink);
}

static void postshadow_exp_channels_and_fields(ctest_t *test) {
    uint8_t channel = 0;
    const char *sample =
        "telegram\t20000000000000000000000000000001\t2027-01-15T18:30:00Z\ten\tLine\\nTab\\tSlash\\\\CR\\r\tportrait,square\n"
        "viber\t20000000000000000000000000000002\t2027-01-16T10:00:00Z\tbg\t\t\n"
        "google_business\t20000000000000000000000000000003\t2027-01-16T11:00:00Z\ten\tText\tbanner-1\n"
        "facebook\t20000000000000000000000000000004\t2027-01-16T12:00:00Z\ten\tText\t\n"
        "instagram\t20000000000000000000000000000005\t2027-01-16T13:00:00Z\ten\tText\t\n"
        "manual\t20000000000000000000000000000006\t2027-01-16T14:00:00Z\ten\tText\t\n"
        "desk\t20000000000000000000000000000007\t2027-01-16T15:00:00Z\ten\tText\t\n"
        "channel_16\t20000000000000000000000000000008\t2027-01-16T16:00:00Z\ten\tText\t\n";
    CHECK(test, postshadow_exp_parse_cstr(sample, &exp_errs));
    CHECK_EQ_U64(test, exp_store.count, 8);
    CHECK_EQ_U64(test, exp_store.bad_lines, 0);
    CHECK_EQ_U64(test, exp_store.records[0].channel, 1);
    CHECK_EQ_U64(test, exp_store.records[0].image_count, 2);
    CHECK_EQ_MEM(test, exp_store.texts[0], exp_store.records[0].text_bytes, "Line\nTab\tSlash\\CR\r", 18);
    CHECK_EQ_U64(test, exp_store.records[1].channel, 2);
    CHECK_EQ_U64(test, exp_store.records[1].text_bytes, 0);
    CHECK_EQ_U64(test, exp_store.records[1].image_count, 0);
    CHECK_EQ_U64(test, exp_store.records[7].channel, 16);
    CHECK(test, postshadow_channel_from_name(core_str_from_cstr("channel_8"), &channel));
    CHECK_EQ_U64(test, channel, 8);
    CHECK_EQ_STR(test, postshadow_channel_name(3), "google_business");
}

static void postshadow_exp_empty_file_is_valid(ctest_t *test) {
    postshadow_sink sink = {&exp_errs, postshadow_exp_sink_line};
    memset(&exp_errs, 0, sizeof exp_errs);
    CHECK(test, postshadow_export_parse(&exp_store, NULL, 0, sink));
    CHECK_EQ_U64(test, exp_store.count, 0);
    CHECK_EQ_U64(test, exp_errs.count, 0);
}

static void postshadow_exp_reports_all_malformed_lines(ctest_t *test) {
    const char *bad =
        "telegram\t20000000000000000000000000000001\t2027-01-15T18:30:00Z\ten\tValid\t\n"
        "unknown\t20000000000000000000000000000002\t2027-01-15T18:30:00Z\ten\tBadChan\t\n"
        "telegram\t20000000000000000000000000000003\t2027-02-30T18:30:00Z\ten\tBadDate\t\n"
        "\n"
        "telegram\t20000000000000000000000000000004\t2027-01-15T18:30:00Z\ten\tBad\\xEsc\t\n"
        "telegram\t20000000000000000000000000000005\t2027-01-15T18:30:00Z\tEN\tBadLang\t\n"
        "telegram\t20000000000000000000000000000006\t2027-01-15T18:30:00Z\ten\tTooManyImg\ta,b,c,d,e\n"
        "telegram\t20000000000000000000000000000001\t2027-01-15T18:30:00Z\ten\tDup\t\n";
    CHECK(test, !postshadow_exp_parse_cstr(bad, &exp_errs));
    CHECK_EQ_U64(test, exp_store.count, 1);
    CHECK_EQ_U64(test, exp_store.bad_lines, 7);
    CHECK_EQ_U64(test, exp_errs.count, 7);
    CHECK_EQ_STR(test, exp_errs.data + exp_errs.offsets[0], "line 2: unknown channel name");
    CHECK_EQ_STR(test, exp_errs.data + exp_errs.offsets[1], "line 3: invalid published UTC timestamp");
    CHECK_EQ_STR(test, exp_errs.data + exp_errs.offsets[2], "line 4: empty line");
    CHECK_EQ_STR(test, exp_errs.data + exp_errs.offsets[3], "line 5: invalid escaped UTF-8 text");
    CHECK_EQ_STR(test, exp_errs.data + exp_errs.offsets[4], "line 6: invalid language code");
    CHECK_EQ_STR(test, exp_errs.data + exp_errs.offsets[5], "line 7: invalid image list");
    CHECK_EQ_STR(test, exp_errs.data + exp_errs.offsets[6], "line 8: duplicate record");
}

static void postshadow_exp_rejects_bad_ids_utf8_and_fields(ctest_t *test) {
    const char *bad =
        "telegram\t00000000000000000000000000000000\t2027-01-15T18:30:00Z\ten\tZeroId\t\n"
        "telegram\t2000000000000000000000000000000A\t2027-01-15T18:30:00Z\ten\tUpperHex\t\n"
        "telegram\t20000000000000000000000000000002\t2027-01-15T18:30:00Z\ten\tOnlyFive\n"
        "telegram\t20000000000000000000000000000003\t2027-01-15T18:30:00Z\ten\t\xff\t\n"
        "telegram\t20000000000000000000000000000004\t2027-01-15T18:30:00Z\ten\tLone\\\t\n"
        "telegram\t20000000000000000000000000000005\t2027-01-15T18:30:00Z\ten\tRaw\rCR\t\n";
    CHECK(test, !postshadow_exp_parse_cstr(bad, &exp_errs));
    CHECK_EQ_U64(test, exp_store.bad_lines, 6);
    CHECK_EQ_U64(test, exp_store.count, 0);
}

static void postshadow_exp_rejects_bad_images_and_timestamps(ctest_t *test) {
    const char *bad =
        "telegram\t20000000000000000000000000000001\t1969-12-31T23:59:59Z\ten\tOldYear\t\n"
        "telegram\t20000000000000000000000000000002\t2027-01-15T24:00:00Z\ten\tBadHour\t\n"
        "telegram\t20000000000000000000000000000003\t2027-01-15 18:30:00Z\ten\tBadSep\t\n"
        "telegram\t20000000000000000000000000000004\t2027-01-15T18:30:00Z\ten\tBadImg\tUpper\n"
        "telegram\t20000000000000000000000000000005\t2027-01-15T18:30:00Z\ten\tEmptyImg\tgood,\n"
        "telegram\t20000000000000000000000000000006\t2027-01-15T18:30:00Z\ten\tLongImg\tabcdefghijklmnopqrstuvwxyz0123456\n";
    CHECK(test, !postshadow_exp_parse_cstr(bad, &exp_errs));
    CHECK_EQ_U64(test, exp_store.bad_lines, 6);
    CHECK_EQ_U64(test, exp_store.count, 0);
}

static size_t postshadow_exp_build_many(uint32_t total_records) {
    static const char prefix[] = "telegram\t200000000000000000000000";
    static const char suffix[] = "\t2027-01-15T18:30:00Z\ten\tSample\t\n";
    static const char hex[] = "0123456789abcdef";
    size_t prefix_len = strlen(prefix);
    size_t suffix_len = strlen(suffix);
    size_t used = 0;
    for (uint32_t index = 0; index < total_records; index++) {
        uint32_t num = index + 1u;
        char digits[8];
        if (used + prefix_len + 8u + suffix_len > sizeof exp_big_buf) return 0;
        for (size_t pos = 0; pos < 8; pos++) {
            digits[7u - pos] = hex[num & 0x0fu];
            num >>= 4;
        }
        memcpy(exp_big_buf + used, prefix, prefix_len);
        used += prefix_len;
        memcpy(exp_big_buf + used, digits, 8);
        used += 8;
        memcpy(exp_big_buf + used, suffix, suffix_len);
        used += suffix_len;
    }
    return used;
}

static void postshadow_exp_cap_4096_enforced(ctest_t *test) {
    postshadow_sink sink = {&exp_errs, postshadow_exp_sink_line};
    size_t exact_len = postshadow_exp_build_many(4096u);
    size_t over_len = postshadow_exp_build_many(4097u);
    memset(&exp_errs, 0, sizeof exp_errs);
    CHECK(test, exact_len > 0);
    CHECK(test, postshadow_export_parse(&exp_store, exp_big_buf, exact_len, sink));
    CHECK_EQ_U64(test, exp_store.count, 4096);
    CHECK(test, !exp_store.overflow);
    memset(&exp_errs, 0, sizeof exp_errs);
    CHECK(test, over_len > 0);
    CHECK(test, !postshadow_export_parse(&exp_store, exp_big_buf, over_len, sink));
    CHECK_EQ_U64(test, exp_store.count, 4096);
    CHECK(test, exp_store.overflow);
    CHECK_EQ_U64(test, exp_store.bad_lines, 1);
    CHECK_EQ_STR(test, exp_errs.data + exp_errs.offsets[0], "line 4097: too many records (max 4096)");
}

CTEST_SUITE("postshadow_export",
            {"channels_and_fields", postshadow_exp_channels_and_fields},
            {"empty_file_is_valid", postshadow_exp_empty_file_is_valid},
            {"reports_all_malformed_lines", postshadow_exp_reports_all_malformed_lines},
            {"rejects_bad_ids_utf8_and_fields", postshadow_exp_rejects_bad_ids_utf8_and_fields},
            {"rejects_bad_images_and_timestamps", postshadow_exp_rejects_bad_images_and_timestamps},
            {"cap_4096_enforced", postshadow_exp_cap_4096_enforced})
