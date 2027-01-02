#include "lib/view/screendoc/src/screendoc_internal.h"
#include "lib/view/screentext/screentext.h"

static bool button_words(const json_value_t *words) {
    screendoc_piece piece;
    core_str_t left = screendoc_pattern(words);
    if (screendoc_get(words, "@path") != NULL || !screentext_blank(screendoc_text(words))) return true;
    if (left.ptr == NULL && screendoc_get(words, "@call") != NULL) return true;
    while (screendoc_piece_next(&left, &piece)) {
        if (piece.bound || !screentext_blank(piece.words)) return true;
    }
    return false;
}

static bool button_says(const screendoc_part *part) {
    return screendoc_is(part->value, "Icon") || button_words(screendoc_get(part->value, "text"));
}

static const char *button_word(const screendoc_part *button, const screendoc_press *press) {
    const json_value_t *context = screendoc_get(screendoc_get(screendoc_get(button->value, "action"), "event"), "context");
    bool flag = false;
    if (press->answer == NULL || !json_get_bool(screendoc_get(context, press->answer->flag), &flag)) return press->word;
    return flag ? press->answer->when_true : press->answer->when_false;
}

static bool button_owns(const screendoc_part *button, const screendoc_part *part, const screendoc_press *press) {
    const json_value_t *words = screendoc_get(part->value, "text");
    if (core_str_eq(screendoc_text(words), core_str_from_cstr(button_word(button, press)))) return true;
    if (press->says == NULL || part->shape != button->shape) return false;
    return core_str_eq(screendoc_text(screendoc_get(words, "@path")), core_str_from_cstr(press->says));
}

static const screendoc_press *button_press(const screendoc_judge *judge, const screendoc_part *button) {
    const json_value_t *event = screendoc_get(screendoc_get(button->value, "action"), "event");
    return screendoc_press_named(judge->rules, screendoc_text(screendoc_get(event, "name")));
}

static void button_judge(screendoc_judge *judge, uint32_t place) {
    const screendoc *doc = judge->doc;
    const screendoc_part *button = &doc->parts[place];
    const screendoc_press *press = button_press(judge, button);
    screendoc_where where = {.what = "part", .name = button->name};
    bool says = false;
    bool owns = press == NULL || press->word == NULL;
    for (uint32_t index = 0; index < doc->part_count; index++) {
        const screendoc_part *part = &doc->parts[index];
        if (part->button != place + 1) continue;
        says = says || button_says(part);
        owns = owns || button_owns(button, part, press);
    }
    if (!says) screendoc_say(judge, where, "is a button without words. Put a Text or an Icon into it.");
    if (!says || owns) return;
    screendoc_reason reason = {.before = "needs a Text of its own that says only ", .given = core_str_from_cstr(button_word(button, press))};
    reason.after = ", because the button does that. Other words can stand beside it.";
    screendoc_refuse(judge, where, &reason);
}

static void button_words_judge(screendoc_judge *judge, uint32_t place) {
    const screendoc_press *press = screendoc_at_once_of(judge, &judge->doc->parts[place]);
    if (press != NULL) screendoc_at_once_judge(judge, place, press);
    else button_judge(judge, place);
}

static void button_row(screendoc_judge *judge, const screendoc_part *button) {
    if (button->scope != SCREENDOC_ROW || rows_table_ids(button->table, button->shape)) return;
    screendoc_say(judge, (screendoc_where){.what = "part", .name = button->name},
                  "is a button in rows without an \"id\", so a press could reach the row beside it. Each of these rows, and each row around them, "
                  "needs a column \"id\" from its read. Until then put the button outside the list.");
}

static bool button_filled(const screendoc_part *part) {
    return screendoc_is(part->value, "Button") && core_str_eq(screendoc_text(screendoc_get(part->value, "variant")), core_str_from_cstr("primary"));
}

static void button_one_filled(screendoc_judge *judge) {
    const screendoc_part *first = NULL;
    for (uint32_t index = 0; index < judge->doc->part_count; index++) {
        const screendoc_part *part = &judge->doc->parts[index];
        if (!button_filled(part)) continue;
        if (first == NULL) {
            first = part;
            continue;
        }
        screendoc_reason reason = {.before = "is a second \"primary\" button beside ", .given = first->name};
        reason.after = ". A screen has at most 1. Give it another variant, or none.";
        screendoc_refuse(judge, (screendoc_where){.what = "part", .name = part->name}, &reason);
    }
}

void screendoc_buttons(screendoc_judge *judge) {
    const screendoc *doc = judge->doc;
    button_one_filled(judge);
    screendoc_row_forms_judge(judge);
    for (uint32_t index = 0; index < doc->part_count; index++) {
        const screendoc_part *part = &doc->parts[index];
        if (!screendoc_is(part->value, "Button")) continue;
        if (part->button == 0) {
            button_words_judge(judge, index);
            button_row(judge, part);
            continue;
        }
        screendoc_reason reason = {.before = "stands inside the button ", .given = doc->parts[part->button - 1].name};
        reason.after = ". A button holds no other button.";
        screendoc_refuse(judge, (screendoc_where){.what = "part", .name = part->name}, &reason);
    }
}
