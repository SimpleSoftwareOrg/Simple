#include <string.h>

#include "apps/desk/ctl_status/desk_ctl_status.h"

enum {
    DESK_CTL_NET_OK = 0,
    DESK_CTL_NET_MISSING = 1,
    DESK_CTL_NET_BAD = 2
};

static const char desk_ctl_net_prefix[] = "refused_count ";

static bool desk_ctl_net_digits(core_str_t text, size_t *pos, uint64_t *out_val) {
    size_t start;
    size_t cursor;
    uint64_t value = 0u;
    if (text.ptr == NULL || pos == NULL || out_val == NULL) return false;
    start = *pos;
    cursor = start;
    while (cursor < text.len) {
        unsigned char byte = (unsigned char)text.ptr[cursor];
        if (byte < '0' || byte > '9') break;
        cursor++;
    }
    if (cursor == start || cursor - start > DESK_CTL_U64_DIGITS_MAX) return false;
    if (!desk_ctl_parse_u64_span((desk_ctl_span){text.ptr + start, cursor - start}, &value)) return false;
    *pos = cursor;
    *out_val = value;
    return true;
}

static bool desk_ctl_net_prefix_ok(core_str_t text) {
    size_t prefix_len = sizeof desk_ctl_net_prefix - 1u;
    if (text.ptr == NULL || text.len <= prefix_len) return false;
    return memcmp(text.ptr, desk_ctl_net_prefix, prefix_len) == 0;
}

static bool desk_ctl_net_tail_ok(core_str_t text, size_t pos) {
    if (pos == text.len) return true;
    if (pos + 1u != text.len) return false;
    return text.ptr[pos] == '\n';
}

bool desk_ctl_parse_net_counter(core_str_t text, uint64_t *out_packets, uint64_t *out_bytes) {
    size_t pos = sizeof desk_ctl_net_prefix - 1u;
    uint64_t packets = 0u;
    uint64_t bytes = 0u;
    if (out_packets == NULL || out_bytes == NULL) return false;
    if (!desk_ctl_net_prefix_ok(text)) return false;
    if (!desk_ctl_net_digits(text, &pos, &packets)) return false;
    if (pos >= text.len || text.ptr[pos] != ' ') return false;
    pos++;
    if (!desk_ctl_net_digits(text, &pos, &bytes)) return false;
    if (!desk_ctl_net_tail_ok(text, pos)) return false;
    *out_packets = packets;
    *out_bytes = bytes;
    return true;
}

static void desk_ctl_net_put_unknown(core_buf_t *out, const char *reason) {
    core_buf_put_str(out, core_str_from_cstr("refused_connections=unknown\n"));
    core_buf_put_str(out, core_str_from_cstr("refused_counter_age_s=unknown\n"));
    core_buf_put_str(out, core_str_from_cstr("refused_counter_reason="));
    core_buf_put_str(out, core_str_from_cstr(reason));
    core_buf_put_char(out, '\n');
}

static void desk_ctl_net_put_good(core_buf_t *out, uint64_t packets, uint64_t age_s) {
    core_buf_put_str(out, core_str_from_cstr("refused_connections="));
    core_buf_put_u64(out, packets);
    core_buf_put_char(out, '\n');
    core_buf_put_str(out, core_str_from_cstr("refused_counter_age_s="));
    core_buf_put_u64(out, age_s);
    core_buf_put_char(out, '\n');
}

static const char *desk_ctl_net_reason(uint8_t state) {
    return state == DESK_CTL_NET_MISSING ? "missing" : "bad";
}

static uint8_t desk_ctl_net_read_packets(const desk_ctl_net_input *input, uint64_t *out_packets) {
    ports_kfs_err_t read_rc;
    size_t got = 0u;
    char raw[DESK_CTL_NET_COUNTER_MAX];
    uint64_t ignored_bytes = 0u;
    if (input == NULL || out_packets == NULL || input->files.ops == NULL ||
        input->files.ops->read_all == NULL) return DESK_CTL_NET_MISSING;
    read_rc = input->files.ops->read_all(input->files.ctx, input->file_name, (ports_room_t){raw, sizeof raw}, &got);
    if (read_rc == PORTS_KFS_E_NOT_FOUND) return DESK_CTL_NET_MISSING;
    if (read_rc != PORTS_KFS_OK) return DESK_CTL_NET_BAD;
    if (!desk_ctl_parse_net_counter((core_str_t){raw, got}, out_packets, &ignored_bytes)) return DESK_CTL_NET_BAD;
    return DESK_CTL_NET_OK;
}

static uint64_t desk_ctl_net_elapsed(int64_t now_utc_s, int64_t mtime_sec) {
    if (mtime_sec < 0 || now_utc_s < 0 || now_utc_s <= mtime_sec) return 0u;
    return (uint64_t)(now_utc_s - mtime_sec);
}

static uint8_t desk_ctl_net_age(const desk_ctl_net_input *input, uint64_t *out_age) {
    desk_ctl_stat_info info;
    desk_ctl_stat_rc probe_rc;
    memset(&info, 0, sizeof info);
    if (input->stat_port.ops == NULL || input->stat_port.ops->probe == NULL ||
        input->full_path.ptr == NULL) return DESK_CTL_NET_BAD;
    probe_rc = input->stat_port.ops->probe(input->stat_port.context, input->full_path.ptr, &info);
    if (probe_rc == DESK_CTL_STAT_MISSING) return DESK_CTL_NET_MISSING;
    if (probe_rc != DESK_CTL_STAT_REGULAR) return DESK_CTL_NET_BAD;
    *out_age = desk_ctl_net_elapsed(input->now_utc_s, info.mtime_sec);
    return DESK_CTL_NET_OK;
}

void desk_ctl_put_net_status(const desk_ctl_net_input *input, core_buf_t *out) {
    uint64_t packets = 0u;
    uint64_t age_s = 0u;
    uint8_t state;
    if (out == NULL) return;
    state = desk_ctl_net_read_packets(input, &packets);
    if (state != DESK_CTL_NET_OK) {
        desk_ctl_net_put_unknown(out, desk_ctl_net_reason(state));
        return;
    }
    state = desk_ctl_net_age(input, &age_s);
    if (state != DESK_CTL_NET_OK) {
        desk_ctl_net_put_unknown(out, desk_ctl_net_reason(state));
        return;
    }
    desk_ctl_net_put_good(out, packets, age_s);
}
