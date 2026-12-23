#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "tools/deskproxy/deskproxy.h"

static const int64_t day_seconds = 86400;
static const int64_t last_utc = 7258118399;

static const char *const reason_words[] = {
    "allowed",
    "refused no-request",
    "refused slow-head",
    "refused long-head",
    "refused bad-request",
    "refused bad-name",
    "refused bad-hosts-file",
    "refused not-listed",
    "refused plain-http",
    "refused port",
    "refused no-address",
    "refused closed-address",
    "refused no-answer",
};

static void deskproxy_put_two(core_buf_t *buf, uint32_t value) {
    core_buf_put_char(buf, (char)('0' + (char)(value / 10u % 10u)));
    core_buf_put_char(buf, (char)('0' + (char)(value % 10u)));
}

static void deskproxy_put_time(core_buf_t *buf, int64_t utc) {
    char day[EUTIME_DAY_TEXT_BYTES + 1];
    int64_t bounded = utc < 0 || utc > last_utc ? 0 : utc;
    uint32_t second = (uint32_t)(bounded % day_seconds);
    size_t length = eutime_day_to_text((int32_t)(bounded / day_seconds), day, sizeof day);
    core_buf_put(buf, day, length);
    core_buf_put_char(buf, 'T');
    deskproxy_put_two(buf, second / 3600u);
    core_buf_put_char(buf, ':');
    deskproxy_put_two(buf, second / 60u % 60u);
    core_buf_put_char(buf, ':');
    deskproxy_put_two(buf, second % 60u);
    core_buf_put_char(buf, 'Z');
}

static void deskproxy_put_host(core_buf_t *buf, const deskproxy_record *record) {
    if (record->host.len == 0u) {
        core_buf_put_str(buf, core_str_from_cstr("- -"));
        return;
    }
    core_buf_put_str(buf, deskproxy_name_valid(record->host) ? record->host : core_str_from_cstr("bad-name"));
    core_buf_put_char(buf, ' ');
    core_buf_put_u64(buf, record->port);
}

size_t deskproxy_line_write(const deskproxy_record *record, int64_t utc, char *out, size_t cap) {
    core_buf_t buf;
    size_t reason = (size_t)record->verdict;
    if (!core_buf_init(&buf, out, cap) || reason >= sizeof reason_words / sizeof reason_words[0]) {
        return 0u;
    }
    deskproxy_put_time(&buf, utc);
    core_buf_put_char(&buf, ' ');
    deskproxy_put_host(&buf, record);
    core_buf_put_char(&buf, ' ');
    core_buf_put_str(&buf, core_str_from_cstr(reason_words[reason]));
    core_buf_put_char(&buf, '\n');
    return core_buf_overflow(&buf) ? 0u : core_buf_len(&buf);
}
