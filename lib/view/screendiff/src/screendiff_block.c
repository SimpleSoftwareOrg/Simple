#include "lib/view/screendiff/src/screendiff_internal.h"

static const char block_join[] = "How its lists are put together changed.";

static const diff_row block_rows[] = {
    {"title", "The block is called \"~n\", before \"~w\".", NULL, NULL},
    {"says", "Its description is \"~n\", before \"~w\".", "Its description is \"~n\", before it had none.", "It has no description now, before \"~w\"."},
    {"icon", "Its sign is ~n, before ~w.", "Its sign is ~n, before it had none.", "It has no sign now, before ~w."},
    {"leads", "Its big line says \"~n\", before \"~w\".", "Its big line says \"~n\", before it had none.", "It has no big line now, before \"~w\"."},
    {"self_titled", NULL, "It writes its heading itself now.", "It gets its heading from the page now."},
    {"quiet", NULL, "It is left out when it is empty now.", "It stays when it is empty now."},
    {"counts", NULL, "It shows how many there are now.", "It no longer shows how many there are."},
    {"card", NULL, "It has a frame around it now.", "It has no frame around it now."},
    {"beside", NULL, "On a wide screen it stands beside another block now.", "On a wide screen it no longer stands beside another block."},
    {"aside", NULL, "On a wide screen it stands in the narrow column now.", "On a wide screen it no longer stands in the narrow column."},
    {"broad", NULL, "It makes its page broader now.", "It no longer makes its page broader."}};

static const diff_row block_joined = {"join", NULL, block_join, block_join};

static const diff_row block_first = {"first", "\"~a\" is ~n when a page says nothing, before ~w.", NULL, NULL};
static const diff_rows block_setting_rows = {.rows = &block_first, .count = 1, .told = "key", .other = "What a page may set for \"~a\" changed: ~k."};

static void setting_about(diff_work *work, const json_value_t *setting) {
    core_str_t title = diff_text(setting, "title");
    work->about = title.len > 0 ? title : diff_spaced(work, diff_text(setting, "key"));
}

static void block_settings(diff_work *work, const diff_pair *lists) {
    for (size_t index = 0; index < json_len(lists->after); index++) {
        const json_value_t *after = json_at(lists->after, index);
        const diff_pair one = {.before = diff_named(lists->before, "key", diff_text(after, "key")), .after = after};
        setting_about(work, after);
        if (one.before == NULL) diff_say(work, "A page may set \"~a\" for it now.", &(diff_said){0});
        else diff_fields(work, &block_setting_rows, &one);
    }
    for (size_t index = 0; index < json_len(lists->before); index++) {
        const json_value_t *before = json_at(lists->before, index);
        if (diff_named(lists->after, "key", diff_text(before, "key")) != NULL) continue;
        setting_about(work, before);
        diff_say(work, "A page may no longer set \"~a\" for it.", &(diff_said){0});
    }
    diff_order(work, "What a page may set for it stands in another order now.", "key", lists);
}

static void block_weighty(diff_work *work, const diff_pair *pair) {
    const diff_pair join = diff_member(pair, block_joined.key);
    diff_deeds(work, pair);
    diff_sources(work, pair);
    diff_tell(work, &block_joined, &join);
    work->found->weighty = work->found->count;
}

void diff_block(diff_work *work, const diff_pair *pair) {
    static const diff_rows rows = {.rows = block_rows, .count = sizeof block_rows / sizeof block_rows[0],
                                   .told = "need any settings sources join document narrow pressed",
                                   .other = "Something changed that has no words here yet: ~k."};
    const diff_pair settings = diff_member(pair, "settings");
    if (pair->before == NULL) {
        diff_say(work, "A new block, \"~n\".", &(diff_said){.now = diff_text(pair->after, "title")});
        diff_say(work, "It is for ~n.", &(diff_said){.now = diff_who(work, pair->after)});
        block_weighty(work, pair);
        return;
    }
    diff_people(work, "This block is now for ~n, before for ~w.", pair);
    block_weighty(work, pair);
    diff_fields(work, &rows, pair);
    block_settings(work, &settings);
    diff_parts(work, pair);
}
