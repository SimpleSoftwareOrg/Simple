#ifndef TOOLS_E2E_GOLDEN_GOLDEN_SCHEMA_H
#define TOOLS_E2E_GOLDEN_GOLDEN_SCHEMA_H

enum { GOLDEN_SCHEMA_BYTES = 16384 };

__attribute__((warn_unused_result)) const char *golden_schema_whole(const char *schema);

#endif
