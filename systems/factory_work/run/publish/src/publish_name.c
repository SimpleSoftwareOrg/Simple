#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/factory_work/run/publish/publish.h"

enum { PUBLISH_NIBBLE = 4, PUBLISH_LOW_NIBBLE = 15, PUBLISH_DEL = 127, PUBLISH_LINK_BYTES = 3 };

const char publish_branch_prefix[] = "agent/";
const char *const publish_programs[PUBLISH_PROGRAMS] = {"git-remote-ref", "git-clone", "git-switch",
                                                        "git-apply", "git-commit", "git-head",
                                                        "git-push", "gh-pull-find", "gh-pull-make"};

static const char publish_digits[] = "0123456789abcdef";
static const char publish_dash[] = "-";
static const char publish_space[] = " ";
static const char publish_odd[] = "?";
static const char publish_link[] = "://";
static const char publish_untitled[] = "Work on issue ";

size_t publish_name(const publish_card *card, char *text, size_t cap) {
    core_buf_t name;
    if (!core_buf_init(&name, text, cap) || card->hash == NULL) return 0;
    core_buf_put_u64(&name, card->issue);
    core_buf_put(&name, publish_dash, 1u);
    core_buf_put_u64(&name, card->run_id);
    core_buf_put(&name, publish_dash, 1u);
    for (size_t index = 0; index < PUBLISH_NAME_HASH_BYTES; index++) {
        core_buf_put(&name, &publish_digits[card->hash[index] >> PUBLISH_NIBBLE], 1u);
        core_buf_put(&name, &publish_digits[card->hash[index] & PUBLISH_LOW_NIBBLE], 1u);
    }
    return core_buf_overflow(&name) ? 0u : core_buf_len(&name);
}

static bool dropped(core_str_t rest) {
    core_str_t link = core_str_from_cstr(publish_link);
    return rest.ptr[0] == '#' || rest.ptr[0] == '@' || core_str_starts_with(rest, link);
}

static size_t title_step(core_buf_t *title, core_str_t rest) {
    const unsigned char *bytes = (const unsigned char *)rest.ptr;
    size_t size = json_utf8_seq_len(bytes, rest.len);
    if (dropped(rest)) return 1;
    if (size == 0u && rest.len < UTF8_MAX_LENGTH && bytes[0] >= UTF8_TWO_BYTE_LEAD) return rest.len;
    if (core_buf_len(title) + (size == 0u ? 1u : size) > PUBLISH_TITLE_MAX) return rest.len;
    if (size == 0u) {
        core_buf_put(title, publish_odd, 1u);
        return 1;
    }
    if (bytes[0] < ' ' || bytes[0] == PUBLISH_DEL) {
        core_buf_put(title, publish_space, 1u);
        return 1;
    }
    core_buf_put(title, bytes, size);
    return size;
}

static bool blank(core_str_t text) {
    return core_str_trim(text).len == 0u;
}

size_t publish_title(const publish_card *card, char *text, size_t cap) {
    core_buf_t title;
    size_t used = 0;
    if (!core_buf_init(&title, text, cap)) return 0;
    while (card->title != NULL && used < card->title_len) {
        used += title_step(&title, (core_str_t){.ptr = card->title + used, .len = card->title_len - used});
    }
    if (blank(core_buf_str(&title))) {
        core_buf_truncate(&title, 0u);
        core_buf_put_str(&title, core_str_from_cstr(publish_untitled));
        core_buf_put_u64(&title, card->issue);
    }
    return core_buf_overflow(&title) ? 0u : core_buf_len(&title);
}
