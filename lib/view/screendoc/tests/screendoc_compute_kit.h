#ifndef LIB_VIEW_SCREENDOC_TESTS_SCREENDOC_COMPUTE_KIT_H
#define LIB_VIEW_SCREENDOC_TESTS_SCREENDOC_COMPUTE_KIT_H

__attribute__((warn_unused_result)) const char *screendoc_kit_compute_part(const char *setting, const char *given, const char *rest);
__attribute__((warn_unused_result)) const char *screendoc_kit_compute_text(const char *given);
__attribute__((warn_unused_result)) const char *screendoc_kit_compute_inline(const char *given);

#endif
