#ifndef LIB_VIEW_FACE_SRC_FACE_DEED_INTERNAL_H
#define LIB_VIEW_FACE_SRC_FACE_DEED_INTERNAL_H

#include "lib/view/face/face_deed.h"

typedef struct deed_work {
    const face_deeds *deeds;
    const face_deed_facts *facts;
    const face_deed *deed;
} deed_work;

__attribute__((warn_unused_result)) bool deed_same(const char *left, const char *right);
__attribute__((warn_unused_result)) size_t deed_letters(const char *text);
__attribute__((warn_unused_result)) const face_field *deed_field_named(const face_deed *deed, const char *argument);
__attribute__((warn_unused_result)) bool deed_fixes(const face_deed *deed, const char *argument);

__attribute__((warn_unused_result)) bool deed_fields_shaped(const deed_work *work);
__attribute__((warn_unused_result)) bool deed_old_values_seen(const deed_work *work);
__attribute__((warn_unused_result)) bool deed_agrees_with_schema(const deed_work *work);
__attribute__((warn_unused_result)) bool deed_fields_fit(const deed_work *work);
__attribute__((warn_unused_result)) bool deed_fields_for_people(const deed_work *work);
__attribute__((warn_unused_result)) bool deed_money_has_unit(const deed_work *work);
__attribute__((warn_unused_result)) bool deed_text_stands(const deed_work *work);

#endif
