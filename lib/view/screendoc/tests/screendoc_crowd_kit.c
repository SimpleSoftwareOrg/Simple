#include "lib/view/screendoc/tests/screendoc_crowd_kit.h"

#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { CROWD_TEXT = 16384, CROWD_GROUP = 24, CROWD_FULL = 4 };

static void crowd_dividers(core_buf_t *out, const char *letter, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_str(out, core_str_from_cstr(",{\"id\":\""));
        core_buf_put_str(out, core_str_from_cstr(letter));
        core_buf_put_u64(out, index);
        core_buf_put_str(out, core_str_from_cstr("\",\"component\":\"Divider\"}"));
    }
}

static void crowd_children(core_buf_t *out, const char *letter, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_str(out, core_str_from_cstr(index == 0 ? "\"" : ",\""));
        core_buf_put_str(out, core_str_from_cstr(letter));
        core_buf_put_u64(out, index);
        core_buf_put_char(out, '"');
    }
}

static void crowd_groups(core_buf_t *out, const char *setting) {
    static const char *const letters[CROWD_FULL] = {"h", "i", "j", "k"};
    for (uint32_t index = 0; index < CROWD_FULL; index++) {
        uint32_t count = index + 1 < CROWD_FULL ? CROWD_GROUP : 1;
        core_buf_put_str(out, core_str_from_cstr(",{\"id\":\"g"));
        core_buf_put_u64(out, index);
        core_buf_put_str(out, core_str_from_cstr("\",\"component\":\"Column\","));
        core_buf_put_str(out, core_str_from_cstr(setting));
        core_buf_put_str(out, core_str_from_cstr("\"children\":["));
        crowd_children(out, letters[index], count);
        core_buf_put_str(out, core_str_from_cstr("]}"));
        crowd_dividers(out, letters[index], count);
    }
}

const char *screendoc_kit_crowd(const screendoc_kit_crowded *one) {
    static char room[CROWD_TEXT];
    core_buf_t out;
    CORE_BUF_START(&out, room);
    core_buf_put_str(&out, core_str_from_cstr("{\"id\":\"root\",\"component\":\"Column\",\"children\":["));
    crowd_children(&out, "b", one->beside);
    core_buf_put_str(&out, core_str_from_cstr(",\"list\"]}"));
    crowd_dividers(&out, "b", one->beside);
    core_buf_put_str(&out, core_str_from_cstr(",{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},"
                                              "{\"id\":\"night\",\"component\":\"Column\",\"children\":[\"name\","));
    crowd_children(&out, "g", CROWD_FULL);
    core_buf_put_str(&out, core_str_from_cstr("]},{\"id\":\"name\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}"));
    crowd_groups(&out, one->setting);
    return core_buf_overflow(&out) ? "too long" : screendoc_kit_small(one->source, core_buf_cstr(&out));
}
