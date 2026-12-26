#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/notice/catalog/notice_book.h"
#include "lib/mod/notice/catalog/notice_checks.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/notices/foryou/from_releases/from_releases.h"

enum { OUT_ROOM = sizeof(notice_raise) + NOTICE_TAIL_MOST, HEAD_BYTES = 32 };

static uint8_t out_bytes[OUT_ROOM];
static uint8_t head_bytes[HEAD_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static core_str_t slice_of(const uint8_t *data, size_t size, size_t offset, size_t length) {
    if (offset >= size) return (core_str_t){NULL, 0};
    size_t most = size - offset;
    return (core_str_t){(const char *)(data + offset), length < most ? length : most};
}

static void check_result(from_releases_result result, const from_releases_out *out, bool check_hurt, from_releases_users users) {
    if (result != FROM_RELEASES_RAISED) {
        require(out->len == 0);
        return;
    }
    require(out->len >= sizeof(notice_raise) && out->len <= out->cap);
    require(evcat_layout(&notice_raise_entry, out_bytes, out->len) == EVCAT_VALID);
    require(evcat_values(&notice_raise_entry, out_bytes, out->len) == EVCAT_VALID);
    notice_raise raise;
    memcpy(&raise, out_bytes, sizeof raise);
    require(notice_raise_holds(&raise));
    notice_texts texts;
    ev_bytes tail = {.bytes = out_bytes + sizeof(notice_raise), .len = out->len - sizeof(notice_raise)};
    require(notice_texts_read(&raise, tail, &texts));
    if (check_hurt && users != FROM_RELEASES_USERS_YES) require((raise.facts & NOTICE_FACT_USERS_HURT) == 0);
}

static void check_over(void) {
    from_releases_over_fact over = {
        .kind = (from_releases_fact_kind)(head_bytes[12] % 9),
        .source = head_bytes[13],
        .person = head_bytes[14],
        .source_system = head_bytes[15],
        .how = head_bytes[19],
        .key = head_bytes[20],
        .part_first = head_bytes[21],
        .part_second = head_bytes[22],
    };
    size_t cap = head_bytes[23];
    from_releases_out out = {.bytes = out_bytes, .cap = cap < sizeof out_bytes ? cap : sizeof out_bytes, .len = 9999};
    from_releases_result result = from_releases_over(&over, &out);
    if (result != FROM_RELEASES_OVER) {
        require(out.len == 0);
        return;
    }
    require(out.len == sizeof(notice_over));
    require(evcat_layout(&notice_over_entry, out_bytes, out.len) == EVCAT_VALID);
    require(evcat_values(&notice_over_entry, out_bytes, out.len) == EVCAT_VALID);
}

static void fuzz_release_group(const from_releases_meta *meta, from_releases_out *out, core_str_t first, core_str_t second) {
    uint8_t branch = head_bytes[0] % 8;
    if (branch == 0) {
        from_releases_stopped item = {head_bytes[4], head_bytes[5], head_bytes[6], first, second, first, second,
                                      (from_releases_users)(head_bytes[7] % 4)};
        check_result(from_releases_raise_stopped(meta, &item, out), out, true, item.users_hurt);
    } else if (branch == 1) {
        from_releases_way_back_failed item = {head_bytes[4], head_bytes[5], head_bytes[6], first, second, first,
                                              (from_releases_users)(head_bytes[7] % 4), (head_bytes[8] & 1) != 0};
        check_result(from_releases_raise_way_back_failed(meta, &item, out), out, true, item.users_hurt);
    } else if (branch == 2) {
        from_releases_went_live item = {head_bytes[4], head_bytes[5], head_bytes[6], first, second,
                                        (from_releases_live_step)(head_bytes[7] % 4),
                                        (from_releases_how_all)(head_bytes[8] % 4), head_bytes[9]};
        check_result(from_releases_raise_went_live(meta, &item, out), out, false, FROM_RELEASES_USERS_UNKNOWN);
        require(out->len == 0 || meta->person != 0);
    } else {
        from_releases_nothing_lands item = {head_bytes[4], head_bytes[7], (uint64_t)head_bytes[8] * 600,
                                            (uint64_t)head_bytes[25] * 600, (uint64_t)head_bytes[9] * 600};
        check_result(from_releases_raise_nothing_lands(meta, &item, out), out, false, FROM_RELEASES_USERS_UNKNOWN);
    }
}

static void fuzz_other_group(const from_releases_meta *meta, from_releases_out *out, core_str_t first, core_str_t second) {
    uint8_t branch = head_bytes[0] % 8;
    if (branch == 4) {
        from_releases_machine_doubted item = {head_bytes[4], first};
        check_result(from_releases_raise_machine_doubted(meta, &item, out), out, false, FROM_RELEASES_USERS_UNKNOWN);
    } else if (branch == 5) {
        from_releases_outgrown item = {head_bytes[4], head_bytes[5], head_bytes[6], first, head_bytes[7] & 15, second};
        check_result(from_releases_raise_outgrown(meta, &item, out), out, false, FROM_RELEASES_USERS_UNKNOWN);
    } else if (branch == 6) {
        from_releases_proposal item = {head_bytes[4], first, second};
        check_result(from_releases_raise_proposal(meta, &item, out), out, false, FROM_RELEASES_USERS_UNKNOWN);
    } else {
        from_releases_find item = {head_bytes[4], first, head_bytes[5], head_bytes[7], head_bytes[8], second};
        check_result(from_releases_raise_find(meta, &item, out), out, false, FROM_RELEASES_USERS_UNKNOWN);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(head_bytes, 0, sizeof head_bytes);
    memcpy(head_bytes, data, size < sizeof head_bytes ? size : sizeof head_bytes);
    from_releases_meta meta = {
        .source = head_bytes[1],
        .source_system = head_bytes[2],
        .person = head_bytes[24],
        .holds_up_known = (head_bytes[3] & 1) != 0,
        .holds_up = (head_bytes[3] & 2) != 0 ? head_bytes[10] : 0,
        .until_known = (head_bytes[3] & 4) != 0,
        .until_s = (head_bytes[3] & 8) != 0 ? head_bytes[11] : 0,
    };
    core_str_t first = slice_of(data, size, HEAD_BYTES, head_bytes[16]);
    core_str_t second = slice_of(data, size, HEAD_BYTES + first.len, head_bytes[17]);
    size_t cap = (size_t)head_bytes[18] * 8;
    from_releases_out out = {.bytes = out_bytes, .cap = cap < sizeof out_bytes ? cap : sizeof out_bytes, .len = 9999};
    if ((head_bytes[0] % 8) < 4) {
        fuzz_release_group(&meta, &out, first, second);
    } else {
        fuzz_other_group(&meta, &out, first, second);
    }
    check_over();
    return 0;
}
