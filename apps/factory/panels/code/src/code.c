#include "apps/factory/panels/code/code.h"

#include <string.h>

enum {
    CODE_CHILDREN_ROOM = 96,
    CODE_SIZE_ROOM = 96,
    CODE_WORDS_ROOM = 96,
    CODE_RUN_ROOM = 24,
    CODE_PART_ROOM = 16,
    CODE_HEX_BYTES = 4,
    CODE_HEX_CHARS = 9,
    CODE_DIGEST_USED = 8,
    CODE_KIB = 1024,
    CODE_MIB = 1048576,
    CODE_HALF_KIB = 512,
    CODE_HALF_MIB = 524288,
    CODE_TENS = 10
};

static const uint64_t code_key_tag = UINT64_C(0x8000000000000000);
static const uint64_t code_fnv_offset = UINT64_C(0xcbf29ce484222325);
static const uint64_t code_fnv_prime = UINT64_C(0x100000001b3);
static const char code_log_catalog[] = "\"io.github.simplesoftwareorg.jui.log.v1\"";

static bool code_sound(const code_facts *facts) {
    if (facts == NULL || !panel_sound(&facts->head)) return false;
    if (facts->text_bytes > PANEL_CODE_MOST) return false;
    if (facts->part > facts->change.parts) return false;
    if (facts->change.opened > facts->change.parts) return false;
    return facts->head.total == facts->change.parts;
}

static uint32_t code_count_lines(const char *text, uint32_t bytes) {
    uint32_t count = 0;
    uint32_t offset = 0;
    while (offset < bytes) {
        const char *end = memchr(text + offset, '\n', bytes - offset);
        count++;
        if (end == NULL) break;
        offset = ((size_t)(end - text) + 1u) & UINT32_MAX;
    }
    return count;
}

static uint64_t code_hash_byte(uint64_t hash, uint64_t value) {
    return (hash ^ (value & 0xFFu)) * code_fnv_prime;
}

static uint64_t code_hash_u64(uint64_t hash, uint64_t value, uint32_t width) {
    for (uint32_t shift = 0; shift < width; shift++) {
        hash = code_hash_byte(hash, (value >> (shift * 8u)) & 0xFFu);
    }
    return hash;
}

static uint64_t code_key_of(const code_facts *facts) {
    uint64_t hash = code_hash_u64(code_fnv_offset, facts->run, 8u);
    for (uint32_t index = 0; index < CODE_DIGEST_USED; index++) {
        hash = code_hash_byte(hash, facts->change.digest[index]);
    }
    hash = code_hash_u64(hash, facts->part, 4u);
    return hash | code_key_tag;
}

bool code_lines(const code_facts *facts, viewlog_text *lines) {
    if (lines == NULL || !code_sound(facts)) return false;
    if (facts->part == 0u || facts->change.parts == 0u || facts->text_bytes == 0u) return false;
    *lines = (viewlog_text){.key = code_key_of(facts),
                            .first = 0u,
                            .end = code_count_lines(facts->text, facts->text_bytes),
                            .text = facts->text,
                            .bytes = facts->text_bytes,
                            .plain = true};
    return true;
}

static void code_put(core_buf_t *line, const char *words) {
    core_buf_put_str(line, core_str_from_cstr(words));
}

static void code_add_child(core_buf_t *line, const char *name) {
    if (core_buf_len(line) > 0u) core_buf_put_char(line, ' ');
    code_put(line, name);
}

static void code_put_scaled(core_buf_t *line, uint64_t tenths, const char *unit) {
    core_buf_put_u64(line, tenths / CODE_TENS);
    core_buf_put_char(line, '.');
    core_buf_put_u64(line, tenths % CODE_TENS);
    code_put(line, unit);
}

static void code_put_bytes(core_buf_t *line, uint32_t bytes) {
    if (bytes < CODE_KIB) {
        core_buf_put_u64(line, bytes);
        code_put(line, " B");
        return;
    }
    if (bytes < CODE_MIB) {
        code_put_scaled(line, ((uint64_t)bytes * CODE_TENS + CODE_HALF_KIB) / CODE_KIB, " KB");
        return;
    }
    code_put_scaled(line, ((uint64_t)bytes * CODE_TENS + CODE_HALF_MIB) / CODE_MIB, " MB");
}

static uint32_t code_draw_title(panels_pen *pen, const code_facts *facts) {
    core_str_t title = panel_words_str(&facts->title);
    if (title.len == 0u) title = core_str_from_cstr("No title");
    panels_part(pen, "title", "Text");
    panels_text(pen, "text", title);
    panels_prop(pen, "juiVerbatim", "true");
    panels_prop(pen, "juiStrong", "true");
    return 1u;
}

static uint32_t code_draw_size(panels_pen *pen, const code_facts *facts) {
    char bytes[CODE_SIZE_ROOM];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return 0u;
    if ((facts->has & PANEL_HAS_CHANGE) == 0u) {
        code_put(&line, "not known");
    } else {
        core_buf_put_u64(&line, facts->change.files);
        code_put(&line, facts->change.files == 1u ? " file, +" : " files, +");
        core_buf_put_u64(&line, facts->change.added);
        code_put(&line, " \xE2\x88\x92");
        core_buf_put_u64(&line, facts->change.removed);
        code_put(&line, ", ");
        code_put_bytes(&line, facts->change.bytes);
    }
    return parts_pair(pen, "size", "Size", core_buf_str(&line));
}

static void code_text_line(panels_pen *pen, const char *part, core_str_t text) {
    panels_part(pen, part, "Text");
    panels_text(pen, "text", text);
    panels_prop(pen, "juiVerbatim", "true");
}

static uint32_t code_draw_marks(panels_pen *pen, const code_facts *facts) {
    char bytes[CODE_WORDS_ROOM];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return 0u;
    if ((facts->has & PANEL_HAS_MARKS) == 0u) {
        code_put(&line, "Nobody looked for keys yet");
    } else if (facts->change.marks == 0u) {
        code_put(&line, "No line looks like a key or a path");
    } else {
        core_buf_put_u64(&line, facts->change.marks);
        code_put(&line, facts->change.marks == 1u ? " line looks like a key or a path: nothing on this page is hidden"
                                                  : " lines look like a key or a path: nothing on this page is hidden");
    }
    code_text_line(pen, "marks", core_buf_str(&line));
    return 1u;
}

static uint32_t code_draw_which(panels_pen *pen, const code_facts *facts) {
    char bytes[CODE_WORDS_ROOM];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return 0u;
    if (facts->change.parts == 1u) {
        code_put(&line, "The whole change");
    } else {
        code_put(&line, "Part ");
        core_buf_put_u64(&line, facts->part);
        code_put(&line, " of ");
        core_buf_put_u64(&line, facts->change.parts);
        code_put(&line, ", ");
        core_buf_put_u64(&line, facts->change.opened);
        code_put(&line, " opened");
    }
    code_text_line(pen, "which", core_buf_str(&line));
    return 1u;
}

static uint32_t code_draw_waits(panels_pen *pen) {
    code_text_line(pen, "waits", core_str_from_cstr("Publish waits until every part was opened."));
    return 1u;
}

static void code_put_hex(const uint8_t digest[PANEL_DIGEST_BYTES], char room[CODE_HEX_CHARS]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < CODE_HEX_BYTES; index++) {
        room[index * 2u] = digits[(digest[index] >> 4u) & 0xFu];
        room[index * 2u + 1u] = digits[digest[index] & 0xFu];
    }
    room[CODE_HEX_CHARS - 1u] = '\0';
}

static core_str_t code_format_u64(char *room, size_t cap, uint64_t value) {
    core_buf_t line;
    if (!core_buf_init(&line, room, cap)) return (core_str_t){0};
    core_buf_put_u64(&line, value);
    return core_buf_str(&line);
}

static uint32_t code_draw_nav(panels_pen *pen, const code_facts *facts, uint32_t target, bool is_next) {
    char run_room[CODE_RUN_ROOM];
    char part_room[CODE_PART_ROOM];
    char hex_room[CODE_HEX_CHARS];
    parts_value values[3];
    parts_button_of button;
    code_put_hex(facts->change.digest, hex_room);
    values[0] = (parts_value){.name = "run", .text = code_format_u64(run_room, sizeof run_room, facts->run)};
    values[1] = (parts_value){.name = "patch", .text = core_str_from_cstr(hex_room)};
    values[2] = (parts_value){.name = "part", .text = code_format_u64(part_room, sizeof part_room, target)};
    button = (parts_button_of){.words = is_next ? "Next part" : "Previous part",
                               .press = {.word = is_next ? "next" : "previous", .values = values, .count = 3u},
                               .weight = PARTS_CALM};
    return parts_button(pen, is_next ? "next" : "prev", &button);
}

static uint32_t code_draw_buttons(panels_pen *pen, const code_facts *facts) {
    char children[CODE_WORDS_ROOM];
    core_buf_t line;
    uint32_t parts = 1u;
    bool has_prev = facts->part > 1u;
    bool has_next = facts->part < facts->change.parts;
    if (!core_buf_init(&line, children, sizeof children)) return 0u;
    if (has_prev) code_add_child(&line, "prev");
    if (has_next) code_add_child(&line, "next");
    panels_part(pen, "buttons", "Row");
    panels_children(pen, core_buf_cstr(&line));
    if (has_prev) parts += code_draw_nav(pen, facts, facts->part - 1u, false);
    if (has_next) parts += code_draw_nav(pen, facts, facts->part + 1u, true);
    return parts;
}

static uint32_t code_draw_view(panels_pen *pen) {
    panels_part(pen, "view", "LogView");
    panels_prop(pen, "@catalogId", code_log_catalog);
    panels_text(pen, "label", core_str_from_cstr("Change"));
    panels_prop(pen, "weight", "1");
    panels_prop(pen, "maxLines", "0");
    panels_prop(pen, "followTail", "false");
    panels_prop(pen, "diff", "true");
    return 1u;
}

static void code_begin_full(panels_pen *pen, bool waits, bool has_buttons) {
    char children[CODE_CHILDREN_ROOM];
    core_buf_t line;
    if (!core_buf_init(&line, children, sizeof children)) return;
    code_put(&line, "head title size marks which");
    if (waits) code_add_child(&line, "waits");
    if (has_buttons) code_add_child(&line, "buttons");
    code_add_child(&line, "view");
    panels_part(pen, "", "Column");
    panels_children(pen, core_buf_cstr(&line));
}

static uint32_t code_draw_full(panels_pen *pen, const panel_row *panel, const code_facts *facts) {
    bool waits = facts->change.opened < facts->change.parts;
    bool has_buttons = facts->change.parts > 1u;
    uint32_t parts;
    code_begin_full(pen, waits, has_buttons);
    parts = 1u + parts_head(pen, panel, &facts->head);
    parts += code_draw_title(pen, facts);
    parts += code_draw_size(pen, facts);
    parts += code_draw_marks(pen, facts);
    parts += code_draw_which(pen, facts);
    if (waits) parts += code_draw_waits(pen);
    if (has_buttons) parts += code_draw_buttons(pen, facts);
    parts += code_draw_view(pen);
    return parts;
}

uint32_t code_draw(panels_pen *pen, const void *facts) {
    const code_facts *data = facts;
    const panel_row *panel;
    if (pen == NULL || !code_sound(data)) return 0u;
    panel = panel_find(core_str_from_cstr("code"));
    if (panel == NULL) return 0u;
    if (data->part == 0u || data->change.parts == 0u) {
        panels_part(pen, "", "Column");
        panels_children(pen, "head");
        return 1u + parts_head(pen, panel, &data->head);
    }
    return code_draw_full(pen, panel, data);
}
