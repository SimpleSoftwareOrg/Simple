#include "lib/fmt/pushoffer/tests/pushoffer_kit.h"

enum { PUSHOFFER_KIT_HEX_SHIFT = 12, PUSHOFFER_KIT_MASK = 15, PUSHOFFER_KIT_HEAD = 4 };

const char pushoffer_kit_zero_id[PUSHOFFER_ID_BYTES + 1] = "0000000000000000000000000000000000000000";
const char pushoffer_kit_aaa_id[PUSHOFFER_ID_BYTES + 1] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
const char pushoffer_kit_bbb_id[PUSHOFFER_ID_BYTES + 1] = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";

bool pushoffer_kit_init(pushoffer_kit_buf *kit, size_t cap) {
    return core_buf_init(&kit->buf, kit->bytes, cap);
}

void pushoffer_kit_packet(pushoffer_kit_buf *kit, core_str_t body) {
    static const char hex[] = "0123456789abcdef";
    size_t length = body.len + PUSHOFFER_KIT_HEAD;
    core_buf_put_char(&kit->buf, hex[(length >> PUSHOFFER_KIT_HEX_SHIFT) & PUSHOFFER_KIT_MASK]);
    core_buf_put_char(&kit->buf, hex[(length >> 8) & PUSHOFFER_KIT_MASK]);
    core_buf_put_char(&kit->buf, hex[(length >> 4) & PUSHOFFER_KIT_MASK]);
    core_buf_put_char(&kit->buf, hex[length & PUSHOFFER_KIT_MASK]);
    core_buf_put_str(&kit->buf, body);
}

void pushoffer_kit_flush(pushoffer_kit_buf *kit) {
    core_buf_put(&kit->buf, "0000", PUSHOFFER_KIT_HEAD);
}

void pushoffer_kit_command(pushoffer_kit_buf *kit, const char *old_id, const char *new_id, core_str_t name) {
    static const char hex[] = "0123456789abcdef";
    size_t length = PUSHOFFER_ID_BYTES + 1 + PUSHOFFER_ID_BYTES + 1 + name.len + PUSHOFFER_KIT_HEAD;
    core_buf_put_char(&kit->buf, hex[(length >> PUSHOFFER_KIT_HEX_SHIFT) & PUSHOFFER_KIT_MASK]);
    core_buf_put_char(&kit->buf, hex[(length >> 8) & PUSHOFFER_KIT_MASK]);
    core_buf_put_char(&kit->buf, hex[(length >> 4) & PUSHOFFER_KIT_MASK]);
    core_buf_put_char(&kit->buf, hex[length & PUSHOFFER_KIT_MASK]);
    core_buf_put(&kit->buf, old_id, PUSHOFFER_ID_BYTES);
    core_buf_put_char(&kit->buf, ' ');
    core_buf_put(&kit->buf, new_id, PUSHOFFER_ID_BYTES);
    core_buf_put_char(&kit->buf, ' ');
    core_buf_put_str(&kit->buf, name);
}

core_str_t pushoffer_kit_push(pushoffer_kit_buf *kit, pushoffer_kit_list names, pushoffer_kit_list options) {
    CORE_BUF_START(&kit->buf, kit->bytes);
    if (options.count > 0) {
        pushoffer_kit_packet(kit, (core_str_t){"version=1\0push-options\n", 23});
    } else {
        pushoffer_kit_packet(kit, (core_str_t){"version=1\n", 10});
    }
    pushoffer_kit_flush(kit);
    for (uint32_t index = 0; index < names.count; index++) {
        pushoffer_kit_command(kit, pushoffer_kit_zero_id, pushoffer_kit_aaa_id, core_str_from_cstr(names.items[index]));
    }
    pushoffer_kit_flush(kit);
    for (uint32_t index = 0; index < options.count; index++) {
        pushoffer_kit_packet(kit, core_str_from_cstr(options.items[index]));
    }
    if (options.count > 0) {
        pushoffer_kit_flush(kit);
    }
    return core_buf_str(&kit->buf);
}

core_str_t pushoffer_kit_good(pushoffer_kit_buf *kit) {
    static const char *const names[] = {"refs/for/latest/item-500"};
    static const char *const options[] = {"item=500", "class=repair-latest"};
    return pushoffer_kit_push(kit, (pushoffer_kit_list){names, 1}, (pushoffer_kit_list){options, 2});
}

pushoffer_state pushoffer_kit_read(pushoffer_reader *reader, core_str_t bytes) {
    pushoffer_start(reader);
    return pushoffer_feed(reader, bytes);
}
