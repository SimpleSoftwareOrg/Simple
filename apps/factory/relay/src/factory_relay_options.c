#include <string.h>

#include "apps/factory/relay/factory_relay.h"

static bool factory_relay_is_digit(unsigned char symbol) {
    return symbol >= (unsigned char)'0' && symbol <= (unsigned char)'9';
}

static bool factory_relay_parse_port(const char *text, uint16_t *out_port) {
    const unsigned char *bytes = (const unsigned char *)text;
    if (bytes == NULL || bytes[0] < (unsigned char)'1' || bytes[0] > (unsigned char)'9') {
        return false;
    }
    uint32_t value = 0u;
    for (size_t index = 0u; bytes[index] != 0u; index++) {
        if (index >= 5u || !factory_relay_is_digit(bytes[index])) {
            return false;
        }
        value = value * 10u + ((uint32_t)bytes[index] - (uint32_t)'0');
    }
    if (value == 0u || value > FACTORY_RELAY_PORT_MAX) {
        return false;
    }
    *out_port = value & UINT16_MAX;
    return true;
}

static bool factory_relay_parse_path(const char *text) {
    if (text == NULL || text[0] != '/') {
        return false;
    }
    size_t length = 0u;
    while (text[length] != '\0') {
        length++;
        if (length > FACTORY_RELAY_PATH_MAX) {
            return false;
        }
    }
    return length > 0u;
}

bool factory_relay_parse(int32_t count, char **arguments, factory_relay_options *out) {
    if (count != 5 || arguments == NULL || out == NULL) {
        return false;
    }
    if (arguments[1] == NULL || arguments[3] == NULL) {
        return false;
    }
    if (strcmp(arguments[1], "--port") != 0 || strcmp(arguments[3], "--socket") != 0) {
        return false;
    }
    uint16_t port = 0u;
    if (!factory_relay_parse_port(arguments[2], &port) || !factory_relay_parse_path(arguments[4])) {
        return false;
    }
    out->port = port;
    out->socket_path = arguments[4];
    return true;
}
