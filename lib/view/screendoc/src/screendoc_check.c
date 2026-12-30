#include "lib/view/screendoc/src/screendoc_internal.h"
#include "lib/view/screenweight/screenweight.h"

enum { CHECK_JSON_DEPTH = JSON_MAX_DEPTH };

static const json_value_t *check_read(screendoc_judge *judge, const screendoc_input *input) {
    json_limits_t limits = {
        .max_depth = CHECK_JSON_DEPTH, .max_input = SCREENDOC_BYTES_MAX, .max_string = SCREENDOC_BYTES_MAX, .max_elements = SCREENDOC_VALUES_MAX};
    const json_value_t *root = NULL;
    size_t place = 0;
    if (input->text.len > SCREENDOC_BYTES_MAX) {
        screendoc_say(judge, screendoc_at("screen"), "is longer than 32768 bytes. Take parts out, or make a second screen.");
        return NULL;
    }
    json_err_t error = json_parse(input->arena, input->text, &limits, (json_output_t){&root, &place});
    if (error == JSON_OK) return root;
    if (error == JSON_E_LIMIT || error == JSON_E_NOMEM || error == JSON_E_DEPTH) {
        screendoc_say(judge, screendoc_at("screen"), "holds too many values, or lists inside lists too deep. Take parts out.");
    } else {
        screendoc_refuse_byte(judge, screendoc_at("screen"), place);
    }
    return NULL;
}

static void check_words(screendoc_judge *judge) {
    if (judge->words > SCREENDOC_WORDS_MAX) {
        screendoc_say(judge, screendoc_at("text"), "all written words are more than 16384 bytes. Long text belongs in the data.");
    }
    if (judge->reason_count == 0 && screendoc_stored(judge->doc, NULL) > SCREENDOC_STORED_MAX) {
        screendoc_say(judge, screendoc_at("text"),
                      "the written words alone fill the page: 5600 bytes, where a word counts twice, on a button three times. Take words out.");
    }
}

static const char *check_part(const json_value_t *part, screenweight *weight) {
    if (screenweight_deep(part)) {
        return "goes more than 16 levels deep: its lists, its functions and what they are given stand inside each other, the part itself is the "
               "first level. Make two parts, or take functions out.";
    }
    if (screenweight_add(weight, part)) return NULL;
    return "is too much for one part: one setting has more than 768 steps or puts more than 256 values together, or all of them weigh more than "
           "16384 bytes, or a template has functions more than 16 deep. Make two parts.";
}

static bool check_each_part(screendoc_judge *judge, screenweight *weight) {
    bool good = true;
    for (uint32_t index = 0; index < judge->doc->part_count; index++) {
        const screendoc_part *part = &judge->doc->parts[index];
        const char *why = check_part(part->value, weight);
        if (why == NULL) continue;
        screendoc_say(judge, (screendoc_where){.what = "part", .name = part->name}, why);
        good = false;
    }
    return good;
}

static void check_weight(screendoc_judge *judge) {
    screenweight weight = {0};
    if (!check_each_part(judge, &weight)) return;
    if (weight.kept <= SCREENDOC_KEPT_MAX && weight.sent <= SCREENDOC_SENT_MAX) return;
    screendoc_say(judge, screendoc_at("components"),
                  "together hold more than a page can take. Each setting counts, a button's action and a date the most. Take parts out, or make a "
                  "second screen.");
}

bool screendoc_check(screendoc *doc, const screendoc_input *input, core_buf_t *reasons) {
    screendoc_judge judge = {.doc = doc, .rules = input->rules, .reasons = reasons, .screen = input->screen};
    *doc = (screendoc){0};
    const json_value_t *root = check_read(&judge, input);
    if (root == NULL) return false;
    core_arena_t *scraps = input->scraps == NULL ? input->arena : input->scraps;
    if (!screendoc_compute_begin(&judge, scraps)) return false;
    screendoc_about(&judge, root);
    if (json_type(root) != JSON_OBJECT) return false;
    screendoc_parts(&judge, screendoc_get(root, "components"));
    screendoc_charts_judge(&judge);
    screendoc_with(&judge);
    check_words(&judge);
    check_weight(&judge);
    screendoc_crowd(&judge);
    return judge.reason_count == 0 && screendoc_forms(doc, scraps);
}

bool screendoc_again(screendoc *doc, const screendoc *checked, core_arena_t *arena) {
    *doc = *checked;
    return screendoc_compute_room(doc, arena);
}
