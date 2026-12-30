#ifndef CORE_HASH_H
#define CORE_HASH_H

#include <stddef.h>
#include <stdint.h>

__attribute__((warn_unused_result)) static inline uint64_t core_mix64(uint64_t value) {
    enum { FIRST_SHIFT = 30, SECOND_SHIFT = 27, LAST_SHIFT = 31 };
    static const uint64_t first_factor = 0xBF58476D1CE4E5B9u;
    static const uint64_t second_factor = 0x94D049BB133111EBu;
    value = (value ^ (value >> FIRST_SHIFT)) * first_factor;
    value = (value ^ (value >> SECOND_SHIFT)) * second_factor;
    return value ^ (value >> LAST_SHIFT);
}

__attribute__((warn_unused_result)) static inline uint32_t core_fnv1a32(const unsigned char *bytes, size_t count) {
    static const uint32_t offset_basis = 2166136261u;
    static const uint32_t prime = 16777619u;
    uint32_t hash = offset_basis;
    for (size_t place = 0; place < count; place++) hash = (hash ^ bytes[place]) * prime;
    return hash;
}

#endif
