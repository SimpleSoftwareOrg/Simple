#include "lib/view/pagelook/src/pagelook_internal.h"

static const char plan_words_only[] =
    "{\"surfaceId\":\"page\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":"
    "{\"simple_screen\":{\"title\":\"Page\",\"icon\":\"info\",\"sources\":{}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[]}]}";

static const pagelook_words *plan_words(const pagelook *look, core_str_t source) {
    for (uint32_t index = 0; index < look->page.word_count; index++) {
        const pagelook_words *words = &look->page.words[index];
        if (core_str_eq(core_str_from_cstr(words->source), source)) return words;
    }
    return NULL;
}

static bool plan_source(pagelook *look, uint32_t index) {
    const screendoc_source *source = &look->doc->sources[index];
    const pagelook_words *words = plan_words(look, source->name);
    if (words == NULL || json_obj_get(source->value, core_str_from_cstr("hide")) != NULL) return false;
    if (json_obj_get(source->value, core_str_from_cstr("only")) != NULL) return false;
    if (core_str_from_cstr(words->many).len == 0 && pagelook_wanted(source) > 1) return false;
    look->sources[index] = (screenframe_source){
        .name = core_str_from_cstr(words->name), .area = core_str_from_cstr(words->area), .calm = core_str_from_cstr(words->calm),
        .one = core_str_from_cstr(words->one), .many = core_str_from_cstr(words->many), .state = SCREENFRAME_FAILED};
    return pagelook_columns(look, index, words);
}

static bool plan_after(const pagelook *look) {
    if (look->ask.after_source.len == 0) return look->ask.after.len == 0;
    for (uint32_t index = 0; index < look->doc->source_count; index++) {
        if (core_str_eq(look->doc->sources[index].name, look->ask.after_source)) return look->ask.after.len > 0 && look->sources[index].many.len > 0;
    }
    return false;
}

bool pagelook_plan(pagelook *look) {
    core_buf_t reasons;
    bool words_only = look->page.document.len == 0;
    screendoc_rules none = {0};
    screendoc_input input = {.text = words_only ? core_str_from_cstr(plan_words_only) : look->page.document,
                             .screen = words_only ? core_str_from_cstr("page") : look->page.screen,
                             .rules = words_only ? &none : look->page.rules, .arena = &look->arena};
    look->doc = core_arena_alloc(&look->arena, sizeof *look->doc, _Alignof(screendoc));
    if (look->doc == NULL || !core_buf_init(&reasons, look->lines, sizeof look->lines)) return false;
    if (!screendoc_check(look->doc, &input, &reasons)) return false;
    for (uint32_t index = 0; index < look->doc->source_count; index++) {
        if (!plan_source(look, index)) return false;
    }
    return plan_after(look);
}
