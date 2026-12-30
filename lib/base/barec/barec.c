#define _GNU_SOURCE
#include <limits.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>

size_t strlen(const char *text) {
    size_t length = 0;
    while (text[length] != '\0') length++;
    return length;
}

int bcmp(const void *left, const void *right, size_t length) {
    const unsigned char *one = left;
    const unsigned char *other = right;
    unsigned char differs = 0;
    for (size_t index = 0; index < length; index++) differs |= one[index] ^ other[index];
    return differs;
}

void *memchr(const void *bytes, int wanted, size_t length) {
    const unsigned char *each = bytes;
    unsigned byte = (unsigned)wanted & UCHAR_MAX;
    void *found = NULL;
    for (size_t index = 0; index < length; index++) {
        if (each[index] != byte) continue;
        each += index;
        memcpy(&found, &each, sizeof found);
        return found;
    }
    return NULL;
}

void explicit_bzero(void *bytes, size_t length) {
    volatile unsigned char *each = bytes;
    for (size_t index = 0; index < length; index++) each[index] = 0;
}
