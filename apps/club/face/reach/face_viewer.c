#include "apps/club/face/reach/face_viewer.h"

#include <stddef.h>

#include "systems/front/system/front_needs.h"

bool face_viewer_reads(const face_look *look) {
    if (look == NULL || look->read == NULL) return false;
    for (size_t index = 0; index < front_needs.viewer_count; index++) {
        if (core_str_eq(core_str_from_cstr(front_needs.viewer[index]), core_str_from_cstr(look->read))) return true;
    }
    return false;
}

bool face_viewer_gets_drawn(const screenblock_drawn *drawn) {
    if (drawn == NULL) return false;
    for (uint32_t index = 0; index < drawn->source_count; index++) {
        if (!drawn->sources[index].extra && !face_viewer_reads(drawn->sources[index].look)) return false;
    }
    return true;
}
