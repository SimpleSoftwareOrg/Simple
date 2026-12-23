#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_ARGS_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_ARGS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

const char *posting_args_kit_schema(uint16_t slot, uint16_t tool);
void posting_args_kit_hex(const uint8_t *bytes, size_t len, char *out);
bool posting_args_kit_served(uint16_t slot, uint16_t tool, const char *args);

#endif
