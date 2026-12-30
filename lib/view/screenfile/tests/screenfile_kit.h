#ifndef LIB_VIEW_SCREENFILE_TESTS_SCREENFILE_KIT_H
#define LIB_VIEW_SCREENFILE_TESTS_SCREENFILE_KIT_H

#include "lib/view/screenfile/screenfile.h"

enum { FILE_KIT_ROOM_BYTES = 196608, FILE_KIT_AREA = 2 };

extern const char file_kit_block[];
extern const char file_kit_page[];

__attribute__((warn_unused_result)) screenfile_desk *file_kit_begin(size_t room);
__attribute__((warn_unused_result)) const char *file_kit_said(void);
__attribute__((warn_unused_result)) const char *file_kit_check(const char *name, core_str_t text);
__attribute__((warn_unused_result)) const char *file_kit_page_check(const char *name, core_str_t text);
__attribute__((warn_unused_result)) core_str_t file_kit_changed(const char *whole, const char *from, const char *into);

#endif
