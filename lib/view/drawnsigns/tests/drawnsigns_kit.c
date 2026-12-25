#include "lib/view/drawnsigns/tests/drawnsigns_kit.h"

#include <string.h>

enum { DRAWNSIGNS_KIT_ARENA = 1048576 };

static const char drawnsigns_kit_json[] =
    "{\"version\":1,\"faces\":[{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":["
    "{\"first\":32,\"advances\":[250,250,500,500,500,500,500,250,500,500,500,500,250,500,250,500,500,500,500,500,"
    "500,500,500,500,500,500,250,250,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,1000,"
    "500,500,500,500,500,500,500,500,500,1000,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,"
    "500,250,500,500,250,1000,500,500,500,500,500,500,500,500,500,1000,500,500,500,500,250,500,500]},"
    "{\"first\":768,\"advances\":[0,0,400]},"
    "{\"first\":1040,\"advances\":[600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,"
    "600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,"
    "600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600]},"
    "{\"first\":8593,\"advances\":[1000,1000,1000]},"
    "{\"first\":9633,\"advances\":[600]}],"
    "\"maxKerning\":[]}],\"drawnAsSpace\":[[8203,8203],[12288,12288]],"
    "\"drawnAsNothing\":[[0,31],[127,159],[8203,8207],[8594,8594],[65024,65039]],\"drawnOnlyAtBreaks\":[]}";

static const char drawnsigns_kit_symbols_json[] =
    "{\"version\":1,\"faces\":[{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":["
    "{\"first\":32,\"advances\":[250,250,500,500,500,500,500,250,500,500,500,500,250,500,250,500,500,500,500,500,"
    "500,500,500,500,500,500,250,250,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,1000,"
    "500,500,500,500,500,500,500,500,500,1000,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,"
    "500,250,500,500,250,1000,500,500,500,500,500,500,500,500,500,1000,500,500,500,500,250,500,500]},"
    "{\"first\":768,\"advances\":[400,400,400]},"
    "{\"first\":1040,\"advances\":[600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,"
    "600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,"
    "600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600]},"
    "{\"first\":8594,\"advances\":[1000]},"
    "{\"first\":9633,\"advances\":[600]},"
    "{\"first\":10084,\"advances\":[1000]}],"
    "\"maxKerning\":[]}],\"drawnAsSpace\":[],\"drawnAsNothing\":[[0,31],[127,159],[65024,65039]],\"drawnOnlyAtBreaks\":[]}";

static screenframe_signs drawnsigns_kit_signs;
static screenframe_letters drawnsigns_kit_face;
static screenframe_signs drawnsigns_kit_sym_signs;
static screenframe_letters drawnsigns_kit_sym_face;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char drawnsigns_kit_mem[DRAWNSIGNS_KIT_ARENA];

static bool drawnsigns_kit_load(screenframe_signs *signs, const char *json) {
    core_arena_t arena;
    if (!core_arena_init(&arena, drawnsigns_kit_mem, sizeof drawnsigns_kit_mem)) return false;
    return screenframe_signs_read(signs, core_str_from_cstr(json), &arena);
}

const screenframe_letters *drawnsigns_kit_letters(void) {
    if (drawnsigns_kit_signs.face_count == 0) {
        (void)drawnsigns_kit_load(&drawnsigns_kit_signs, drawnsigns_kit_json);
        drawnsigns_kit_face = (screenframe_letters){
            .signs = &drawnsigns_kit_signs,
            .family = core_str_from_cstr("plain"),
            .weight = core_str_from_cstr("regular"),
            .of_this_page = true,
            .as_they_stand = true,
        };
    }
    return &drawnsigns_kit_face;
}

const screenframe_letters *drawnsigns_kit_letters_with_symbols(void) {
    if (drawnsigns_kit_sym_signs.face_count == 0) {
        (void)drawnsigns_kit_load(&drawnsigns_kit_sym_signs, drawnsigns_kit_symbols_json);
        drawnsigns_kit_sym_face = (screenframe_letters){
            .signs = &drawnsigns_kit_sym_signs,
            .family = core_str_from_cstr("plain"),
            .weight = core_str_from_cstr("regular"),
            .of_this_page = true,
            .as_they_stand = true,
        };
    }
    return &drawnsigns_kit_sym_face;
}

const drawnsigns_bundle *drawnsigns_kit_bundle(void) {
    return drawnsigns_of(core_str_from_cstr("aedb2173ca53"));
}

bool drawnsigns_kit_walk_one(core_str_t text, const screenframe_letters *letters, const drawnsigns_bundle *bundle, drawnsigns_sign *sign) {
    drawnsigns_walk walk;
    drawnsigns_walk_begin(&walk, text, letters, bundle);
    return drawnsigns_walk_next(&walk, sign);
}

size_t drawnsigns_kit_walk_count(core_str_t text, const screenframe_letters *letters, const drawnsigns_bundle *bundle) {
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    size_t count = 0;
    drawnsigns_walk_begin(&walk, text, letters, bundle);
    while (drawnsigns_walk_next(&walk, &sign)) count++;
    return count;
}
