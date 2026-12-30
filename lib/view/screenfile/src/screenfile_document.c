#include <stddef.h>

#include "lib/base/core/narrow.h"
#include "lib/view/screenfile/src/screenfile_internal.h"

enum { DOCUMENT_PARTS = SCREENDOC_PARTS_MAX, DOCUMENT_BOTH = SCREENDOC_PARTS_MAX * 2, DOCUMENT_KIND_BYTES = 40, DOCUMENT_FIRST = 1, DOCUMENT_SECOND = 2 };

typedef struct document_parts {
    const json_value_t *parts[DOCUMENT_BOTH];
    uint16_t open[DOCUMENT_BOTH];
    bool standing[DOCUMENT_BOTH];
    uint8_t round[DOCUMENT_BOTH];
    uint32_t count;
    uint32_t open_count;
} document_parts;

static core_str_t document_id(const json_value_t *part) {
    return screenfile_text(screenfile_get(part, "id"));
}

static uint32_t document_named(const document_parts *all, core_str_t name) {
    uint32_t index = 0;
    while (index < all->count && !core_str_eq(document_id(all->parts[index]), name)) index++;
    return index;
}

static bool document_put(document_parts *all, const json_value_t *part, uint8_t round) {
    uint32_t place = document_named(all, document_id(part));
    if (place == DOCUMENT_BOTH || all->round[place] == round) return false;
    all->parts[place] = part;
    all->round[place] = round;
    if (place == all->count) all->count++;
    return true;
}

static bool document_stand(document_parts *all, core_str_t name) {
    uint32_t place = document_named(all, name);
    uint16_t entry = 0;
    if (place == all->count || all->standing[place] || !core_narrow_u16(place, &entry)) return false;
    all->standing[place] = true;
    all->open[all->open_count] = entry;
    all->open_count++;
    return true;
}

static bool document_children(document_parts *all, const json_value_t *part) {
    const json_value_t *children = screenfile_get(part, "children");
    const json_value_t *child = screenfile_get(part, "child");
    if (child != NULL && !document_stand(all, screenfile_text(child))) return false;
    if (json_type(children) == JSON_OBJECT) return document_stand(all, screenfile_text(screenfile_get(children, "componentId")));
    for (size_t index = 0; index < json_len(children); index++) {
        if (!document_stand(all, screenfile_text(json_at(children, index)))) return false;
    }
    return true;
}

static void document_value(core_buf_t *out, const json_value_t *value) {
    if (!json_write(out, value)) core_buf_put_str(out, core_str_from_cstr("null"));
}

static bool document_reach(document_parts *all) {
    if (!document_stand(all, core_str_from_cstr("root"))) return false;
    for (uint32_t next = 0; next < all->open_count; next++) {
        if (!document_children(all, all->parts[all->open[next]])) return false;
    }
    return true;
}

static void document_part_list(core_buf_t *out, const document_parts *all) {
    bool first = true;
    core_buf_put_str(out, core_str_from_cstr(",\"components\":["));
    for (uint32_t index = 0; index < all->count; index++) {
        if (!all->standing[index]) continue;
        if (!first) core_buf_put_char(out, ',');
        document_value(out, all->parts[index]);
        first = false;
    }
    core_buf_put_str(out, core_str_from_cstr("]}"));
}

static void document_field(core_buf_t *out, const char *before, const json_value_t *value) {
    if (value == NULL) return;
    core_buf_put_str(out, core_str_from_cstr(before));
    document_value(out, value);
}

static void document_source(core_buf_t *out, const json_value_t *source, bool joined) {
    const json_value_t *arguments = screenfile_get(source, "arguments");
    document_value(out, screenfile_get(source, "name"));
    core_buf_put_str(out, core_str_from_cstr(":{"));
    document_field(out, "\"read\":", screenfile_get(source, "read"));
    if (!joined && json_len(arguments) > 0) document_field(out, ",\"args\":", arguments);
    document_field(out, ",\"rows\":", screenfile_get(source, "rows"));
    core_buf_put_char(out, '}');
}

static void document_head(core_buf_t *out, const json_value_t *root) {
    const json_value_t *join = screenfile_get(root, "join");
    const json_value_t *list = screenfile_get(root, "sources");
    document_field(out, "{\"surfaceId\":", screenfile_get(root, "name"));
    core_buf_put_str(out, core_str_from_cstr(",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\","
                                             "\"metadata\":{\"extensions\":{\"simple_screen\":{"));
    document_field(out, "\"title\":", screenfile_get(root, "title"));
    if (screenfile_get(root, "icon") == NULL) core_buf_put_str(out, core_str_from_cstr(",\"icon\":\"home\""));
    document_field(out, ",\"icon\":", screenfile_get(root, "icon"));
    core_buf_put_str(out, core_str_from_cstr(",\"sources\":{"));
    if (join != NULL) document_source(out, join, true);
    for (size_t index = 0; join == NULL && index < json_len(list); index++) {
        if (index > 0) core_buf_put_char(out, ',');
        document_source(out, json_at(list, index), false);
    }
    core_buf_put_str(out, core_str_from_cstr("}}}}"));
}

static bool document_named_alone(const json_value_t *root) {
    const json_value_t *list = screenfile_get(root, "sources");
    for (size_t index = 0; index < json_len(list); index++) {
        if (!core_str_starts_with(screenfile_text(screenfile_get(json_at(list, index), "read")), core_str_from_cstr("knowhow."))) return false;
    }
    return json_len(list) > 0;
}

static void document_press(screenfile_work *work, const json_value_t *root, const json_value_t *part) {
    const json_value_t *event = screenfile_get(screenfile_get(part, "action"), "event");
    const json_value_t *context = screenfile_get(event, "context");
    const json_value_t *named = screenfile_get(context, "named");
    core_str_t kind = screenfile_text(screenfile_get(context, "kind"));
    bool flag = false;
    if (!core_str_eq(screenfile_text(screenfile_get(event, "name")), core_str_from_cstr("_press"))) return;
    if (named == NULL && kind.len > 0 && kind.len <= DOCUMENT_KIND_BYTES) return;
    if (named != NULL && json_get_bool(named, &flag) && flag && kind.len == 0 && document_named_alone(root)) return;
    screenfile_say(work, "document", "a button that presses says its 'kind' in fixed words of at most 40 bytes; only one of an article may be 'named'.");
}

static void document_take(screenfile_work *work, const json_value_t *root, const char *key, document_parts *all) {
    const json_value_t *list = screenfile_list(work, root, key, DOCUMENT_PARTS);
    uint8_t round = all->count == 0 ? DOCUMENT_FIRST : DOCUMENT_SECOND;
    if (json_len(list) == 0) screenfile_say(work, key, "is a list of parts.");
    for (size_t index = 0; index < json_len(list); index++) {
        document_press(work, root, json_at(list, index));
        if (document_put(all, json_at(list, index), round)) continue;
        screenfile_at(work, key, index);
        screenfile_say(work, "id", "stands twice in this list.");
        screenfile_at(work, "", 0);
    }
}

static bool document_all_stand(const document_parts *all) {
    for (uint32_t index = 0; index < all->count; index++) {
        if (all->round[index] == DOCUMENT_SECOND && !all->standing[index]) return false;
    }
    return true;
}

static const char *document_written(screenfile_work *work, const json_value_t *root, const document_parts *all) {
    core_buf_t out;
    char *place = core_arena_alloc(work->desk->scratch, PAGEBLOCKS_DOCUMENT_BYTES + 1, 1);
    if (place == NULL || !core_buf_init(&out, place, PAGEBLOCKS_DOCUMENT_BYTES + 1)) {
        screenfile_say(work, "document", "there is no room to write it.");
        return "";
    }
    document_head(&out, root);
    document_part_list(&out, all);
    if (!core_buf_overflow(&out)) return screenfile_kept(work, core_buf_str(&out));
    screenfile_say(work, "document", "is longer than 32768 bytes.");
    return "";
}

const char *screenfile_document(screenfile_work *work, const json_value_t *root, uint32_t form) {
    static const char *const keys[] = {[SCREENFILE_WIDE] = NULL, [SCREENFILE_NARROW] = "narrow", [SCREENFILE_PRESSED] = "pressed"};
    document_parts *all = core_arena_alloc(work->desk->scratch, sizeof *all, _Alignof(document_parts));
    if (all == NULL) {
        screenfile_say(work, "document", "there is no room to read it.");
        return "";
    }
    *all = (document_parts){0};
    document_take(work, root, "document", all);
    if (keys[form] != NULL) document_take(work, root, keys[form], all);
    if (!work->good) return "";
    if (form == SCREENFILE_WIDE) {
        for (uint32_t index = 0; index < all->count; index++) all->standing[index] = true;
    } else if (!document_reach(all) || !document_all_stand(all)) {
        screenfile_say(work, keys[form], "a part is missing, stands twice, or stands nowhere.");
        return "";
    }
    return document_written(work, root, all);
}
