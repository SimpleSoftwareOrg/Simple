#include "tools/whatships/whatships.h"

enum { HEX = 16, MARKS = 5 };

static const char *const program_words[] = {
    [WHATSHIPS_SAME] = "same", [WHATSHIPS_CHANGED] = "changed", [WHATSHIPS_NEW] = "new", [WHATSHIPS_GONE] = "gone"};
static const char *const mark_words[MARKS] = {"sign-in", "rights", "payment", "outside", "foreign"};

static void put(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void put_digest(core_buf_t *text, const whatships_app *app) {
    static const char digits[] = "0123456789abcdef";
    put(text, app == NULL ? " -" : " ");
    for (uint32_t index = 0; app != NULL && index < RELCLASS_DIGEST_BYTES; index++) {
        core_buf_put_char(text, digits[app->digest.bytes[index] / HEX]);
        core_buf_put_char(text, digits[app->digest.bytes[index] % HEX]);
    }
}

static void put_systems(core_buf_t *text, const whatships_change *change) {
    if (change->system_count == 0) put(text, "-");
    for (uint32_t index = 0; index < change->system_count; index++) {
        if (index > 0) put(text, ",");
        core_buf_put_str(text, change->systems[index]);
    }
}

static void put_marks(core_buf_t *text, relclass_folder folder) {
    const char *before = "";
    if (!folder.known) put(text, "not-known");
    else if (folder.marks == 0) put(text, "none");
    for (uint32_t bit = 0; folder.known && bit < MARKS; bit++) {
        if ((folder.marks >> bit & 1u) == 0) continue;
        put(text, before);
        put(text, mark_words[bit]);
        before = ",";
    }
}

static core_str_t name_of(const whatships_change *change) {
    return change->after != NULL ? change->after->name : change->before->name;
}

static void put_facts(core_buf_t *text, const whatships_change *change) {
    for (uint32_t index = 0; index < change->folder_count; index++) {
        put(text, "folder ");
        core_buf_put_str(text, name_of(change));
        put(text, " ");
        core_buf_put_str(text, change->folders[index]);
        put(text, " marks=");
        put_marks(text, change->marks[index]);
        put(text, whatships_is_module(change->folders[index]) ? " handlers=changed\n" : " handlers=none\n");
    }
}

void whatships_write(const whatships_change *change, core_buf_t *text) {
    put(text, "app=");
    core_buf_put_str(text, name_of(change));
    put(text, " program=");
    put(text, program_words[change->program]);
    put(text, " systems=");
    put_systems(text, change);
    put(text, change->program == WHATSHIPS_SAME ? "\nnothing will be restarted\nship 1 " : "\nship 1 ");
    core_buf_put_str(text, name_of(change));
    put(text, " ");
    put(text, program_words[change->program]);
    put(text, " ");
    put_systems(text, change);
    put_digest(text, change->before);
    put_digest(text, change->after);
    put(text, " ");
    core_buf_put_u64(text, change->folders_changed);
    put(text, "\n");
    put_facts(text, change);
}

static void put_room(core_buf_t *text, const char *label, const whatships_app *app) {
    put(text, label);
    if (app == NULL) put(text, "-");
    else core_buf_put_u64(text, app->room_bytes);
}

void whatships_write_memory(const whatships_change *change, uint64_t limit_bytes, core_buf_t *text) {
    const uint64_t too_much = whatships_too_much(change, limit_bytes);
    put(text, "memory ");
    core_buf_put_str(text, name_of(change));
    put_room(text, " before=", change->before);
    put_room(text, " after=", change->after);
    put(text, " limit=");
    if (limit_bytes == 0) put(text, "-");
    else core_buf_put_u64(text, limit_bytes);
    put(text, " too_much=");
    core_buf_put_u64(text, too_much);
    put(text, "\n");
}

int whatships_show(whatships_walk *walk, const whatships_limits *limits, whatships_change *change, core_buf_t *text) {
    int answer = WHATSHIPS_FINE;
    while (whatships_next(walk, change)) {
        const uint64_t limit_bytes = limits == NULL ? 0 : whatships_limit_of(limits, name_of(change));
        whatships_write(change, text);
        if (limits != NULL) whatships_write_memory(change, limit_bytes, text);
        if (whatships_too_much(change, limit_bytes) != 0) answer = WHATSHIPS_TOO_MUCH;
    }
    return core_buf_overflow(text) ? WHATSHIPS_NOT_WRITTEN : answer;
}
