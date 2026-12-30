#ifndef APPS_FACTORY_RELEASER_TESTS_TRIALKIT_H
#define APPS_FACTORY_RELEASER_TESTS_TRIALKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct trialkit_script {
    const char *name;
    const unsigned char *bytes;
    const size_t *length;
} trialkit_script;

typedef struct trialkit_trial {
    trialkit_script program;
    trialkit_script trial;
} trialkit_trial;

typedef struct trialkit_part {
    const char *words[3];
} trialkit_part;

__attribute__((warn_unused_result)) const char *trialkit_run(const trialkit_trial *trial, const trialkit_part *part);
__attribute__((warn_unused_result)) bool trialkit_is_starter(char *const *words);
__attribute__((warn_unused_result)) int32_t trialkit_starter(int32_t count, char **words);

#endif
