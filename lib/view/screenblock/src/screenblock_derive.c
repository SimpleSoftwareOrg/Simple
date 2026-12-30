#include <stddef.h>

#include "lib/view/screenblock/src/screenblock_internal.h"

typedef struct derive_work {
    const screenblock_drawn *drawn;
    const screendoc *doc;
    const screenblock_rights *rights;
    screenblock_need need;
    uint32_t classes;
    uint8_t reserved[4];
} derive_work;

static void derive_class(derive_work *work, const rows_field *column) {
    if (column != NULL) work->classes |= 1u << column->class;
}

static void derive_every_column(derive_work *work, const rows_table *thing) {
    for (uint32_t index = 0; index < thing->column_count; index++) derive_class(work, &thing->columns[index]);
}

static void derive_shown(derive_work *work, const screendoc_source *source, const rows_table *thing) {
    for (uint32_t index = 0; index < thing->column_count; index++) {
        if (screendoc_shows_column(source, index)) derive_class(work, &thing->columns[index]);
    }
}

static const screendoc_source *derive_named(const screendoc *doc, const char *name) {
    for (uint32_t index = 0; index < doc->source_count; index++) {
        if (core_str_eq(doc->sources[index].name, core_str_from_cstr(name))) return &doc->sources[index];
    }
    return NULL;
}

static bool derive_reads(const screendoc_source *source, const rows_table *thing) {
    return source != NULL && source->read != NULL && source->read->table == thing;
}

static bool derive_source(derive_work *work, const face_source *source) {
    const rows_table *thing = source->look->thing;
    const screendoc_source *drawn = derive_named(work->doc, source->name);
    if (!derive_reads(drawn, thing)) return false;
    derive_shown(work, drawn, thing);
    for (uint32_t index = 0; index < source->also_count; index++) {
        derive_class(work, face_column_named(thing, core_str_from_cstr(source->also[index])));
    }
    return true;
}

static bool derive_handed_on(derive_work *work, const face_source *source, const face_from *from) {
    for (const face_source *earlier = work->drawn->sources; earlier < source; earlier++) {
        if (!core_str_eq(core_str_from_cstr(earlier->name), core_str_from_cstr(from->source))) continue;
        const rows_field *column = face_column_named(earlier->look->thing, core_str_from_cstr(from->column));
        derive_class(work, column);
        return column != NULL;
    }
    return false;
}

static bool derive_arguments(derive_work *work, const face_source *source) {
    for (uint32_t index = 0; index < source->from_count; index++) {
        if (!derive_handed_on(work, source, &source->from[index])) return false;
    }
    return true;
}

static bool derive_columns(derive_work *work) {
    const screenblock_drawn *drawn = work->drawn;
    if (drawn->join != NULL) {
        for (uint32_t index = 0; index < drawn->source_count; index++) {
            if (!drawn->sources[index].extra) derive_every_column(work, drawn->sources[index].look->thing);
        }
        derive_every_column(work, drawn->joined);
        return work->doc->source_count == 1 && derive_reads(&work->doc->sources[0], drawn->joined);
    }
    for (uint32_t index = 0; index < drawn->source_count; index++) {
        if (!derive_source(work, &drawn->sources[index]) || !derive_arguments(work, &drawn->sources[index])) return false;
    }
    return work->doc->source_count == drawn->source_count;
}

static const screenblock_need *derive_need_of(const screenblock_rights *rights, const char *read) {
    for (uint32_t index = 0; index < rights->read_count; index++) {
        if (core_str_eq(core_str_from_cstr(rights->reads[index].read), core_str_from_cstr(read))) return &rights->reads[index].need;
    }
    return NULL;
}

static screenblock_fault derive_add(derive_work *work, const screenblock_need *need, bool either) {
    if (!screenblock_need_sound(need)) return SCREENBLOCK_NEED_MISSING;
    if (screenblock_need_either(need) != either) return SCREENBLOCK_SOUND;
    return screenblock_need_add(&work->need, need) ? SCREENBLOCK_SOUND : SCREENBLOCK_NEED_UNSAYABLE;
}

static screenblock_fault derive_all(derive_work *work, bool either) {
    for (uint32_t index = 0; index < work->drawn->source_count; index++) {
        if (work->drawn->sources[index].extra) continue;
        screenblock_fault fault = derive_add(work, derive_need_of(work->rights, work->drawn->sources[index].look->read), either);
        if (fault != SCREENBLOCK_SOUND) return fault;
    }
    for (uint32_t class = 1; class <= SCREENBLOCK_CLASSES; class++) {
        if ((work->classes >> class & 1u) == 0) continue;
        screenblock_fault fault = derive_add(work, &work->rights->classes[class - 1], either);
        if (fault != SCREENBLOCK_SOUND) return fault;
    }
    return SCREENBLOCK_SOUND;
}

static bool derive_rights_there(const screenblock_rights *rights) {
    if (rights == NULL || (rights->reads == NULL && rights->read_count > 0)) return false;
    return rights->classes != NULL && rights->class_count == SCREENBLOCK_CLASSES;
}

screenblock_fault screenblock_need_derive(const screenblock_drawn *drawn, const screendoc *doc, const screenblock_rights *rights,
                                          screenblock_need *need) {
    derive_work work = {.drawn = drawn, .doc = doc, .rights = rights, .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL}};
    if (drawn == NULL || doc == NULL || need == NULL || !derive_rights_there(rights)) return SCREENBLOCK_NEED_MISSING;
    if (!derive_columns(&work)) return SCREENBLOCK_DOCUMENT_DIFFERS;
    screenblock_fault fault = derive_all(&work, false);
    if (fault == SCREENBLOCK_SOUND) fault = derive_all(&work, true);
    if (fault == SCREENBLOCK_SOUND) *need = work.need;
    return fault;
}

screenblock_fault screenblock_need_check(const screenblock_row *row, const screenblock_drawn *drawn, const screendoc *doc,
                                         const screenblock_rights *rights) {
    screenblock_need need = {0};
    screenblock_fault fault = screenblock_halves_check(row, drawn);
    if (fault == SCREENBLOCK_SOUND) fault = screenblock_need_derive(drawn, doc, rights, &need);
    if (fault != SCREENBLOCK_SOUND) return fault;
    return screenblock_need_same(&row->need, &need) ? SCREENBLOCK_SOUND : SCREENBLOCK_NEED_DIFFERS;
}
