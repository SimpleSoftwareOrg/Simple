#ifndef APPS_FACTORY_ROOT_TESTS_AGAIN_FILES_H
#define APPS_FACTORY_ROOT_TESTS_AGAIN_FILES_H

#include <stdbool.h>
#include <stdint.h>

enum { AGAIN_OPENCODE = 0, AGAIN_AGY = 1 };

enum { AGAIN_PATH_BYTES = 128 };

extern char again_scan_file[AGAIN_PATH_BYTES];

__attribute__((warn_unused_result)) bool again_files_make(void);
void again_files_remove(void);
__attribute__((warn_unused_result)) const char *again_files_settings(const char *credentials, uint8_t engine);

#endif
