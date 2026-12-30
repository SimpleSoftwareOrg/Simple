/* lib/base/core/bytes.h: numbers in bytes. `le` has the lowest byte first (little endian), `be` the highest (big endian).
   A load reads and a store writes as many bytes as the number has; the caller has checked that they are there.
   The bytes may stand at any address. */
#ifndef CORE_BYTES_H
#define CORE_BYTES_H

#include <stdint.h>

enum { CORE_BITS_OF_BYTE = 8, CORE_BITS_OF_16 = 16, CORE_BITS_OF_32 = 32 };

__attribute__((warn_unused_result)) static inline uint16_t core_load_le16(const unsigned char *bytes) {
    return (bytes[0] | (uint32_t)bytes[1] << CORE_BITS_OF_BYTE) & UINT16_MAX;
}

__attribute__((warn_unused_result)) static inline uint32_t core_load_le32(const unsigned char *bytes) {
    return core_load_le16(bytes) | (uint32_t)core_load_le16(bytes + sizeof(uint16_t)) << CORE_BITS_OF_16;
}

__attribute__((warn_unused_result)) static inline uint64_t core_load_le64(const unsigned char *bytes) {
    return core_load_le32(bytes) | (uint64_t)core_load_le32(bytes + sizeof(uint32_t)) << CORE_BITS_OF_32;
}

__attribute__((warn_unused_result)) static inline uint16_t core_load_be16(const unsigned char *bytes) {
    return ((uint32_t)bytes[0] << CORE_BITS_OF_BYTE | bytes[1]) & UINT16_MAX;
}

__attribute__((warn_unused_result)) static inline uint32_t core_load_be32(const unsigned char *bytes) {
    return (uint32_t)core_load_be16(bytes) << CORE_BITS_OF_16 | core_load_be16(bytes + sizeof(uint16_t));
}

__attribute__((warn_unused_result)) static inline uint64_t core_load_be64(const unsigned char *bytes) {
    return (uint64_t)core_load_be32(bytes) << CORE_BITS_OF_32 | core_load_be32(bytes + sizeof(uint32_t));
}

static inline void core_store_le16(unsigned char *bytes, uint16_t value) {
    bytes[0] = value & UINT8_MAX;
    bytes[1] = value >> CORE_BITS_OF_BYTE;
}

static inline void core_store_le32(unsigned char *bytes, uint32_t value) {
    core_store_le16(bytes, value & UINT16_MAX);
    core_store_le16(bytes + sizeof(uint16_t), value >> CORE_BITS_OF_16);
}

static inline void core_store_le64(unsigned char *bytes, uint64_t value) {
    core_store_le32(bytes, value & UINT32_MAX);
    core_store_le32(bytes + sizeof(uint32_t), value >> CORE_BITS_OF_32);
}

static inline void core_store_be16(unsigned char *bytes, uint16_t value) {
    bytes[0] = value >> CORE_BITS_OF_BYTE;
    bytes[1] = value & UINT8_MAX;
}

static inline void core_store_be32(unsigned char *bytes, uint32_t value) {
    core_store_be16(bytes, value >> CORE_BITS_OF_16);
    core_store_be16(bytes + sizeof(uint16_t), value & UINT16_MAX);
}

static inline void core_store_be64(unsigned char *bytes, uint64_t value) {
    core_store_be32(bytes, value >> CORE_BITS_OF_32);
    core_store_be32(bytes + sizeof(uint32_t), value & UINT32_MAX);
}

#endif
