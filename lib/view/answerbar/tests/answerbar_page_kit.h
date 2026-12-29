#ifndef LIB_VIEW_ANSWERBAR_TESTS_ANSWERBAR_PAGE_KIT_H
#define LIB_VIEW_ANSWERBAR_TESTS_ANSWERBAR_PAGE_KIT_H

#include "lib/view/answerbar/tests/answerbar_kit.h"

enum {
    ANSWERBAR_PAGE_OWN = 2,
    ANSWERBAR_PAGE_OWN_TEXT = 512,
    ANSWERBAR_PAGE_BYTES = 32768,
    ANSWERBAR_PAGE_VALUE = 1024
};

typedef struct answerbar_page {
    a2ui_view_surface_t surface;
    a2ui_view_comp_t comps[ANSWERBAR_COMPONENTS + ANSWERBAR_PAGE_OWN];
    a2ui_view_prop_t props[ANSWERBAR_PROPS + ANSWERBAR_PAGE_OWN];
    a2ui_view_data_t data[ANSWERBAR_DATA];
    char text[ANSWERBAR_TEXT + ANSWERBAR_PAGE_OWN_TEXT];
} answerbar_page;

__attribute__((warn_unused_result)) a2ui_view_rc_t answerbar_page_draw(answerbar_page *page, const answerbar_bar *bar, const answerbar_decision *decision);
__attribute__((warn_unused_result)) bool answerbar_page_kit(answerbar_page *page, const answerbar_kit *kit);
__attribute__((warn_unused_result)) const char *answerbar_page_data(const answerbar_page *page, const char *path);
__attribute__((warn_unused_result)) bool answerbar_page_says(const answerbar_page *page, const char *path, const char *words);
__attribute__((warn_unused_result)) bool answerbar_page_anywhere(const answerbar_page *page, const char *words);
__attribute__((warn_unused_result)) const char *answerbar_page_full(const answerbar_page *page);
__attribute__((warn_unused_result)) const char *answerbar_page_change(const answerbar_page *before, const answerbar_page *after);
__attribute__((warn_unused_result)) bool answerbar_page_press(const char *line, answerbar_press *press);
__attribute__((warn_unused_result)) bool answerbar_page_hangs(const answerbar_page *page, core_str_t component);
__attribute__((warn_unused_result)) const char *answerbar_page_prop(const answerbar_page *page, const char *component, const char *key);
__attribute__((warn_unused_result)) const char *answerbar_page_value(const answerbar_page *page, const char *component, const char *key);
__attribute__((warn_unused_result)) bool answerbar_page_tap_from(const answerbar_page *page, const char *component, const char *source, answerbar_press *press);
__attribute__((warn_unused_result)) bool answerbar_page_tap(const answerbar_page *page, const char *component, answerbar_press *press);

#endif
