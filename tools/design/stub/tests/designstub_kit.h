#ifndef TOOLS_DESIGN_STUB_TESTS_DESIGNSTUB_KIT_H
#define TOOLS_DESIGN_STUB_TESTS_DESIGNSTUB_KIT_H

#include "tools/design/stub/designstub.h"

enum { DESIGNSTUB_KIT_TEXT_BYTES = 32768 };

typedef struct designstub_kit_part {
    const char *file;
    const char *name;
    const char *sender;
    const char *below;
    const char *takes;
    const char *gives;
    const char *receiver;
} designstub_kit_part;

extern designstub_state designstub_kit_state;
extern designstub_state designstub_kit_other;

core_str_t designstub_kit_root_design(void);
core_str_t designstub_kit_mid_design(void);
core_str_t designstub_kit_leaf_design(void);
core_str_t designstub_kit_analysis(void);
int designstub_kit_run_example(void);

void designstub_kit_open(void);
void designstub_kit_design(const designstub_kit_part *part);
void designstub_kit_leaf(const char *name, const char *folder, const char *takes, const char *gives);
void designstub_kit_add(const char *text);
int designstub_kit_build(void);
int designstub_kit_build_backwards(void);
bool designstub_kit_same_files(void);
bool designstub_kit_refused(const char *file, uint32_t line, const char *rule);

bool designstub_kit_file_contains(const char *path, const char *needle);
bool designstub_kit_make_temp(char *dest, size_t cap, const char *tag);
void designstub_kit_clean(const char *root_dir);

#endif
