#ifndef LIB_EDGE_PASSKEYCHECK_TESTS_EXAMPLES_H
#define LIB_EDGE_PASSKEYCHECK_TESTS_EXAMPLES_H

#include <stdbool.h>

enum { PASSKEYCHECK_EXAMPLES = 10 };

typedef struct passkeycheck_example {
    const char *name;
    const char *made_challenge;
    const char *made_client;
    const char *made_device;
    const char *used_challenge;
    const char *used_client;
    const char *used_device;
    const char *signature;
    bool framed;
} passkeycheck_example;

extern const passkeycheck_example passkeycheck_examples[PASSKEYCHECK_EXAMPLES];

#endif
