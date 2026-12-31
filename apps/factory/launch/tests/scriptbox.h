#ifndef APPS_FACTORY_LAUNCH_TESTS_SCRIPTBOX_H
#define APPS_FACTORY_LAUNCH_TESTS_SCRIPTBOX_H

#include <stddef.h>

typedef enum scriptbox_end { SCRIPTBOX_PASSED, SCRIPTBOX_SAID_NO, SCRIPTBOX_NOT_RUN } scriptbox_end;

typedef struct scriptbox_file {
    const char *name;
    const unsigned char *bytes;
    size_t len;
} scriptbox_file;

typedef struct scriptbox {
    const char *const *folders;
    size_t folder_count;
    const scriptbox_file *files;
    size_t file_count;
    const char *script;
    const char *socket_folder;
} scriptbox;

__attribute__((warn_unused_result)) scriptbox_end scriptbox_run(const scriptbox *box, const char *part);

#endif
