#include "lib/fmt/talkform/tests/talkform_kit.h"

const char *const talkform_kit_examples[TALKFORM_KINDS] = {
    [TALKFORM_NO_KIND] = "",
    [TALKFORM_INTERFACE] = "kind: interface\nwhere: lib/ds/bell\nname: bell_ring\nold: void bell_ring(void);\n"
                           "new: void bell_ring(uint32_t times);\n",
    [TALKFORM_FINDING] = "kind: finding\nwhat: The bell rings twice.\nwhere: lib/ds/bell/src/bell.c\nhow: buck2 test //lib/ds/bell/...\n",
    [TALKFORM_QUESTION] = "kind: question\nwhat: May the old table go?\nchoice: yes\nchoice: no\ndefault: no\nminutes: 60\nundo: no\n\n"
                          "Nobody reads it since May.\n",
    [TALKFORM_ANSWER] = "kind: answer\nquestion: 4711\nchoice: no\n",
    [TALKFORM_HANDOVER] = "kind: handover\ndone: The bell rings once.\nopen: The test for silence.\n"
                          "failed: A lock in bell_ring, it stops the caller.\n",
};

core_str_t talkform_kit_changed(talkform_kit_text *into, talkform_kit_change change) {
    core_str_t old = core_str_from_cstr(change.old);
    core_str_t head;
    core_str_t rest;
    (void)core_buf_init(&into->buf, into->room, sizeof into->room);
    bool found = core_str_split_once(core_str_from_cstr(talkform_kit_examples[change.kind]), old, &head, &rest);
    if (!found && old.len > 0) return (core_str_t){0};
    core_buf_put_str(&into->buf, head);
    core_buf_put_str(&into->buf, core_str_from_cstr(change.fresh));
    core_buf_put_str(&into->buf, rest);
    core_buf_put_str(&into->buf, core_str_from_cstr(change.tail));
    return core_buf_str(&into->buf);
}

bool talkform_kit_is_empty(const talkform *form) {
    size_t used = form->text.len + form->choice_count + form->default_choice + form->minutes;
    for (uint32_t place = 0; place < TALKFORM_FIELDS; place++) used += form->values[place].len;
    for (uint32_t place = 0; place < TALKFORM_CHOICES_MOST; place++) used += form->choices[place].len;
    return used == 0 && form->question == 0 && form->kind == TALKFORM_NO_KIND && form->undo == TALKFORM_UNDO_NOT_ASKED;
}
