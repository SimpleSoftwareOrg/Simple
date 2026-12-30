#include "lib/fmt/talkform/src/talkform_internal.h"

static bool can_be_put(const talkform *form) {
    if (form->kind <= TALKFORM_NO_KIND || form->kind >= TALKFORM_KINDS) return false;
    if (form->choice_count > TALKFORM_CHOICES_MOST || form->default_choice > form->choice_count) return false;
    return form->kind != TALKFORM_QUESTION || form->default_choice > 0;
}

static void put_word(core_buf_t *into, const char *word) {
    core_buf_put_str(into, core_str_from_cstr(word));
}

static void put_meta_value(core_buf_t *into, const talkform *form, talkform_field field) {
    if (field == TALKFORM_MINUTES) {
        core_buf_put_u64(into, form->minutes);
    } else if (field == TALKFORM_ASKED) {
        core_buf_put_u64(into, form->question);
    } else if (field == TALKFORM_UNDO) {
        put_word(into, form->undo == TALKFORM_UNDO_YES ? "yes" : "no");
    } else {
        core_buf_put_str(into, form->values[field]);
    }
}

static void put_value(core_buf_t *into, const talkform *form, talkform_field field, uint32_t place) {
    switch (field) {
    case TALKFORM_KIND: put_word(into, talkform_kind_words[form->kind]); break;
    case TALKFORM_CHOICE: core_buf_put_str(into, form->choices[place]); break;
    case TALKFORM_DEFAULT: core_buf_put_str(into, form->choices[form->default_choice - 1u]); break;
    default: put_meta_value(into, form, field); break;
    }
}

static void put_slot(core_buf_t *into, const talkform *form, talkform_field field) {
    uint32_t times = field == TALKFORM_CHOICE ? form->choice_count : 1u;
    for (uint32_t place = 0; place < times; place++) {
        put_word(into, talkform_words[field]);
        put_word(into, ": ");
        put_value(into, form, field, place);
        core_buf_put_char(into, '\n');
    }
}

static void put_slots(core_buf_t *into, const talkform *form, talkform_kind kind) {
    for (uint32_t place = 0; place < TALKFORM_SLOTS && talkform_slots[kind][place].most > 0; place++) {
        put_slot(into, form, talkform_slots[kind][place].field);
    }
}

static bool same_numbers(const talkform *left, const talkform *right) {
    return left->kind == right->kind && left->question == right->question && left->choice_count == right->choice_count &&
           left->default_choice == right->default_choice && left->minutes == right->minutes && left->undo == right->undo;
}

static bool same(const talkform *left, const talkform *right) {
    if (!same_numbers(left, right) || !core_str_eq(left->text, right->text)) return false;
    for (uint32_t place = 0; place < TALKFORM_FIELDS; place++) {
        if (!core_str_eq(left->values[place], right->values[place])) return false;
    }
    for (uint32_t place = 0; place < left->choice_count; place++) {
        if (!core_str_eq(left->choices[place], right->choices[place])) return false;
    }
    return true;
}

static bool reads_back(const talkform *form, core_str_t written) {
    talkform back;
    talkform_refusal why;
    return talkform_read(written, &back, &why) && same(form, &back);
}

bool talkform_write(const talkform *form, core_buf_t *into) {
    if (!can_be_put(form)) return false;
    core_buf_t kept = *into;
    size_t before = core_buf_len(into);
    put_slots(into, form, TALKFORM_NO_KIND);
    put_slots(into, form, form->kind);
    if (form->text.len > 0) core_buf_put_char(into, '\n');
    core_buf_put_str(into, form->text);
    if (!core_buf_overflow(into)) {
        core_str_t written = {core_buf_str(into).ptr + before, core_buf_len(into) - before};
        if (reads_back(form, written)) return true;
    }
    core_buf_truncate(into, before);
    *into = kept;
    return false;
}
