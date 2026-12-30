#include "lib/fmt/jpegwrite/src/jpegwrite_internal.h"

static const uint8_t JPEGWRITE_ZIGZAG[JPEGWRITE_BLOCK_VALUES] = {
     0u,  1u,  8u, 16u,  9u,  2u,  3u, 10u,
    17u, 24u, 32u, 25u, 18u, 11u,  4u,  5u,
    12u, 19u, 26u, 33u, 40u, 48u, 41u, 34u,
    27u, 20u, 13u,  6u,  7u, 14u, 21u, 28u,
    35u, 42u, 49u, 56u, 57u, 50u, 43u, 36u,
    29u, 22u, 15u, 23u, 30u, 37u, 44u, 51u,
    58u, 59u, 52u, 45u, 38u, 31u, 39u, 46u,
    53u, 60u, 61u, 54u, 47u, 55u, 62u, 63u
};

static const uint8_t JPEGWRITE_BASE_LUMA[JPEGWRITE_QUANT_VALUES] = {
    16u, 11u, 10u, 16u, 24u, 40u, 51u, 61u,
    12u, 12u, 14u, 19u, 26u, 58u, 60u, 55u,
    14u, 13u, 16u, 24u, 40u, 57u, 69u, 56u,
    14u, 17u, 22u, 29u, 51u, 87u, 80u, 62u,
    18u, 22u, 37u, 56u, 68u, 109u, 103u, 77u,
    24u, 35u, 55u, 64u, 81u, 104u, 113u, 92u,
    49u, 64u, 78u, 87u, 103u, 121u, 120u, 101u,
    72u, 92u, 95u, 98u, 112u, 100u, 103u, 99u
};

static const uint8_t JPEGWRITE_BASE_CHROMA[JPEGWRITE_QUANT_VALUES] = {
    17u, 18u, 24u, 47u, 99u, 99u, 99u, 99u,
    18u, 21u, 26u, 66u, 99u, 99u, 99u, 99u,
    24u, 26u, 56u, 99u, 99u, 99u, 99u, 99u,
    47u, 66u, 99u, 99u, 99u, 99u, 99u, 99u,
    99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u,
    99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u,
    99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u,
    99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u
};

static const uint8_t JPEGWRITE_DC_LUMA_COUNTS[JPEGWRITE_DHT_COUNTS] = {
    0u, 1u, 5u, 1u, 1u, 1u, 1u, 1u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u
};

static const uint8_t JPEGWRITE_DC_LUMA_SYMBOLS[JPEGWRITE_DC_SYMBOLS] = {
    0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u
};

static const uint8_t JPEGWRITE_DC_CHROMA_COUNTS[JPEGWRITE_DHT_COUNTS] = {
    0u, 3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 0u, 0u, 0u, 0u, 0u
};

static const uint8_t JPEGWRITE_DC_CHROMA_SYMBOLS[JPEGWRITE_DC_SYMBOLS] = {
    0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u
};

static const uint8_t JPEGWRITE_AC_LUMA_COUNTS[JPEGWRITE_DHT_COUNTS] = {
    0u, 2u, 1u, 3u, 3u, 2u, 4u, 3u, 5u, 5u, 4u, 4u, 0u, 0u, 1u, 0x7du
};

static const uint8_t JPEGWRITE_AC_LUMA_SYMBOLS[JPEGWRITE_AC_SYMBOLS] = {
    0x01u, 0x02u, 0x03u, 0x00u, 0x04u, 0x11u, 0x05u, 0x12u,
    0x21u, 0x31u, 0x41u, 0x06u, 0x13u, 0x51u, 0x61u, 0x07u,
    0x22u, 0x71u, 0x14u, 0x32u, 0x81u, 0x91u, 0xa1u, 0x08u,
    0x23u, 0x42u, 0xb1u, 0xc1u, 0x15u, 0x52u, 0xd1u, 0xf0u,
    0x24u, 0x33u, 0x62u, 0x72u, 0x82u, 0x09u, 0x0au, 0x16u,
    0x17u, 0x18u, 0x19u, 0x1au, 0x25u, 0x26u, 0x27u, 0x28u,
    0x29u, 0x2au, 0x34u, 0x35u, 0x36u, 0x37u, 0x38u, 0x39u,
    0x3au, 0x43u, 0x44u, 0x45u, 0x46u, 0x47u, 0x48u, 0x49u,
    0x4au, 0x53u, 0x54u, 0x55u, 0x56u, 0x57u, 0x58u, 0x59u,
    0x5au, 0x63u, 0x64u, 0x65u, 0x66u, 0x67u, 0x68u, 0x69u,
    0x6au, 0x73u, 0x74u, 0x75u, 0x76u, 0x77u, 0x78u, 0x79u,
    0x7au, 0x83u, 0x84u, 0x85u, 0x86u, 0x87u, 0x88u, 0x89u,
    0x8au, 0x92u, 0x93u, 0x94u, 0x95u, 0x96u, 0x97u, 0x98u,
    0x99u, 0x9au, 0xa2u, 0xa3u, 0xa4u, 0xa5u, 0xa6u, 0xa7u,
    0xa8u, 0xa9u, 0xaau, 0xb2u, 0xb3u, 0xb4u, 0xb5u, 0xb6u,
    0xb7u, 0xb8u, 0xb9u, 0xbau, 0xc2u, 0xc3u, 0xc4u, 0xc5u,
    0xc6u, 0xc7u, 0xc8u, 0xc9u, 0xcau, 0xd2u, 0xd3u, 0xd4u,
    0xd5u, 0xd6u, 0xd7u, 0xd8u, 0xd9u, 0xdau, 0xe1u, 0xe2u,
    0xe3u, 0xe4u, 0xe5u, 0xe6u, 0xe7u, 0xe8u, 0xe9u, 0xeau,
    0xf1u, 0xf2u, 0xf3u, 0xf4u, 0xf5u, 0xf6u, 0xf7u, 0xf8u,
    0xf9u, 0xfau
};

static const uint8_t JPEGWRITE_AC_CHROMA_COUNTS[JPEGWRITE_DHT_COUNTS] = {
    0u, 2u, 1u, 2u, 4u, 4u, 3u, 4u, 7u, 5u, 4u, 4u, 0u, 1u, 2u, 0x77u
};

static const uint8_t JPEGWRITE_AC_CHROMA_SYMBOLS[JPEGWRITE_AC_SYMBOLS] = {
    0x00u, 0x01u, 0x02u, 0x03u, 0x11u, 0x04u, 0x05u, 0x21u,
    0x31u, 0x06u, 0x12u, 0x41u, 0x51u, 0x07u, 0x61u, 0x71u,
    0x13u, 0x22u, 0x32u, 0x81u, 0x08u, 0x14u, 0x42u, 0x91u,
    0xa1u, 0xb1u, 0xc1u, 0x09u, 0x23u, 0x33u, 0x52u, 0xf0u,
    0x15u, 0x62u, 0x72u, 0xd1u, 0x0au, 0x16u, 0x24u, 0x34u,
    0xe1u, 0x25u, 0xf1u, 0x17u, 0x18u, 0x19u, 0x1au, 0x26u,
    0x27u, 0x28u, 0x29u, 0x2au, 0x35u, 0x36u, 0x37u, 0x38u,
    0x39u, 0x3au, 0x43u, 0x44u, 0x45u, 0x46u, 0x47u, 0x48u,
    0x49u, 0x4au, 0x53u, 0x54u, 0x55u, 0x56u, 0x57u, 0x58u,
    0x59u, 0x5au, 0x63u, 0x64u, 0x65u, 0x66u, 0x67u, 0x68u,
    0x69u, 0x6au, 0x73u, 0x74u, 0x75u, 0x76u, 0x77u, 0x78u,
    0x79u, 0x7au, 0x82u, 0x83u, 0x84u, 0x85u, 0x86u, 0x87u,
    0x88u, 0x89u, 0x8au, 0x92u, 0x93u, 0x94u, 0x95u, 0x96u,
    0x97u, 0x98u, 0x99u, 0x9au, 0xa2u, 0xa3u, 0xa4u, 0xa5u,
    0xa6u, 0xa7u, 0xa8u, 0xa9u, 0xaau, 0xb2u, 0xb3u, 0xb4u,
    0xb5u, 0xb6u, 0xb7u, 0xb8u, 0xb9u, 0xbau, 0xc2u, 0xc3u,
    0xc4u, 0xc5u, 0xc6u, 0xc7u, 0xc8u, 0xc9u, 0xcau, 0xd2u,
    0xd3u, 0xd4u, 0xd5u, 0xd6u, 0xd7u, 0xd8u, 0xd9u, 0xdau,
    0xe2u, 0xe3u, 0xe4u, 0xe5u, 0xe6u, 0xe7u, 0xe8u, 0xe9u,
    0xeau, 0xf2u, 0xf3u, 0xf4u, 0xf5u, 0xf6u, 0xf7u, 0xf8u,
    0xf9u, 0xfau
};

static const uint16_t JPEGWRITE_DC_LUMA_CODE[JPEGWRITE_DC_SYMBOLS] = {
    0x0000u, 0x0002u, 0x0003u, 0x0004u, 0x0005u, 0x0006u,
    0x000eu, 0x001eu, 0x003eu, 0x007eu, 0x00feu, 0x01feu
};

static const uint8_t JPEGWRITE_DC_LUMA_LEN[JPEGWRITE_DC_SYMBOLS] = {
    2u, 3u, 3u, 3u, 3u, 3u, 4u, 5u, 6u, 7u, 8u, 9u
};

static const uint16_t JPEGWRITE_DC_CHROMA_CODE[JPEGWRITE_DC_SYMBOLS] = {
    0x0000u, 0x0001u, 0x0002u, 0x0006u, 0x000eu, 0x001eu,
    0x003eu, 0x007eu, 0x00feu, 0x01feu, 0x03feu, 0x07feu
};

static const uint8_t JPEGWRITE_DC_CHROMA_LEN[JPEGWRITE_DC_SYMBOLS] = {
    2u, 2u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u
};

static const uint16_t JPEGWRITE_AC_LUMA_CODE[JPEGWRITE_AC_LOOKUP] = {
    0x000au, 0x0000u, 0x0001u, 0x0004u, 0x000bu, 0x001au, 0x0078u, 0x00f8u,
    0x03f6u, 0xff82u, 0xff83u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x000cu, 0x001bu, 0x0079u, 0x01f6u, 0x07f6u, 0xff84u, 0xff85u,
    0xff86u, 0xff87u, 0xff88u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x001cu, 0x00f9u, 0x03f7u, 0x0ff4u, 0xff89u, 0xff8au, 0xff8bu,
    0xff8cu, 0xff8du, 0xff8eu, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x003au, 0x01f7u, 0x0ff5u, 0xff8fu, 0xff90u, 0xff91u, 0xff92u,
    0xff93u, 0xff94u, 0xff95u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x003bu, 0x03f8u, 0xff96u, 0xff97u, 0xff98u, 0xff99u, 0xff9au,
    0xff9bu, 0xff9cu, 0xff9du, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x007au, 0x07f7u, 0xff9eu, 0xff9fu, 0xffa0u, 0xffa1u, 0xffa2u,
    0xffa3u, 0xffa4u, 0xffa5u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x007bu, 0x0ff6u, 0xffa6u, 0xffa7u, 0xffa8u, 0xffa9u, 0xffaau,
    0xffabu, 0xffacu, 0xffadu, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x00fau, 0x0ff7u, 0xffaeu, 0xffafu, 0xffb0u, 0xffb1u, 0xffb2u,
    0xffb3u, 0xffb4u, 0xffb5u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x01f8u, 0x7fc0u, 0xffb6u, 0xffb7u, 0xffb8u, 0xffb9u, 0xffbau,
    0xffbbu, 0xffbcu, 0xffbdu, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x01f9u, 0xffbeu, 0xffbfu, 0xffc0u, 0xffc1u, 0xffc2u, 0xffc3u,
    0xffc4u, 0xffc5u, 0xffc6u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x01fau, 0xffc7u, 0xffc8u, 0xffc9u, 0xffcau, 0xffcbu, 0xffccu,
    0xffcdu, 0xffceu, 0xffcfu, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x03f9u, 0xffd0u, 0xffd1u, 0xffd2u, 0xffd3u, 0xffd4u, 0xffd5u,
    0xffd6u, 0xffd7u, 0xffd8u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x03fau, 0xffd9u, 0xffdau, 0xffdbu, 0xffdcu, 0xffddu, 0xffdeu,
    0xffdfu, 0xffe0u, 0xffe1u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x07f8u, 0xffe2u, 0xffe3u, 0xffe4u, 0xffe5u, 0xffe6u, 0xffe7u,
    0xffe8u, 0xffe9u, 0xffeau, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0xffebu, 0xffecu, 0xffedu, 0xffeeu, 0xffefu, 0xfff0u, 0xfff1u,
    0xfff2u, 0xfff3u, 0xfff4u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x07f9u, 0xfff5u, 0xfff6u, 0xfff7u, 0xfff8u, 0xfff9u, 0xfffau, 0xfffbu,
    0xfffcu, 0xfffdu, 0xfffeu, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u
};

static const uint8_t JPEGWRITE_AC_LUMA_LEN[JPEGWRITE_AC_LOOKUP] = {
     4u,  2u,  2u,  3u,  4u,  5u,  7u,  8u, 10u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  4u,  5u,  7u,  9u, 11u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  5u,  8u, 10u, 12u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  6u,  9u, 12u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  6u, 10u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  7u, 11u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  7u, 12u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  8u, 12u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  9u, 15u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  9u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  9u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u, 10u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u, 10u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u, 11u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
    11u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u
};

static const uint16_t JPEGWRITE_AC_CHROMA_CODE[JPEGWRITE_AC_LOOKUP] = {
    0x0000u, 0x0001u, 0x0004u, 0x000au, 0x0018u, 0x0019u, 0x0038u, 0x0078u,
    0x01f4u, 0x03f6u, 0x0ff4u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x000bu, 0x0039u, 0x00f6u, 0x01f5u, 0x07f6u, 0x0ff5u, 0xff88u,
    0xff89u, 0xff8au, 0xff8bu, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x001au, 0x00f7u, 0x03f7u, 0x0ff6u, 0x7fc2u, 0xff8cu, 0xff8du,
    0xff8eu, 0xff8fu, 0xff90u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x001bu, 0x00f8u, 0x03f8u, 0x0ff7u, 0xff91u, 0xff92u, 0xff93u,
    0xff94u, 0xff95u, 0xff96u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x003au, 0x01f6u, 0xff97u, 0xff98u, 0xff99u, 0xff9au, 0xff9bu,
    0xff9cu, 0xff9du, 0xff9eu, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x003bu, 0x03f9u, 0xff9fu, 0xffa0u, 0xffa1u, 0xffa2u, 0xffa3u,
    0xffa4u, 0xffa5u, 0xffa6u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x0079u, 0x07f7u, 0xffa7u, 0xffa8u, 0xffa9u, 0xffaau, 0xffabu,
    0xffacu, 0xffadu, 0xffaeu, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x007au, 0x07f8u, 0xffafu, 0xffb0u, 0xffb1u, 0xffb2u, 0xffb3u,
    0xffb4u, 0xffb5u, 0xffb6u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x00f9u, 0xffb7u, 0xffb8u, 0xffb9u, 0xffbau, 0xffbbu, 0xffbcu,
    0xffbdu, 0xffbeu, 0xffbfu, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x01f7u, 0xffc0u, 0xffc1u, 0xffc2u, 0xffc3u, 0xffc4u, 0xffc5u,
    0xffc6u, 0xffc7u, 0xffc8u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x01f8u, 0xffc9u, 0xffcau, 0xffcbu, 0xffccu, 0xffcdu, 0xffceu,
    0xffcfu, 0xffd0u, 0xffd1u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x01f9u, 0xffd2u, 0xffd3u, 0xffd4u, 0xffd5u, 0xffd6u, 0xffd7u,
    0xffd8u, 0xffd9u, 0xffdau, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x01fau, 0xffdbu, 0xffdcu, 0xffddu, 0xffdeu, 0xffdfu, 0xffe0u,
    0xffe1u, 0xffe2u, 0xffe3u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x07f9u, 0xffe4u, 0xffe5u, 0xffe6u, 0xffe7u, 0xffe8u, 0xffe9u,
    0xffeau, 0xffebu, 0xffecu, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x0000u, 0x3fe0u, 0xffedu, 0xffeeu, 0xffefu, 0xfff0u, 0xfff1u, 0xfff2u,
    0xfff3u, 0xfff4u, 0xfff5u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u,
    0x03fau, 0x7fc3u, 0xfff6u, 0xfff7u, 0xfff8u, 0xfff9u, 0xfffau, 0xfffbu,
    0xfffcu, 0xfffdu, 0xfffeu, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u
};

static const uint8_t JPEGWRITE_AC_CHROMA_LEN[JPEGWRITE_AC_LOOKUP] = {
     2u,  2u,  3u,  4u,  5u,  5u,  6u,  7u,  9u, 10u, 12u,  0u,  0u,  0u,  0u,  0u,
     0u,  4u,  6u,  8u,  9u, 11u, 12u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  5u,  8u, 10u, 12u, 15u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  5u,  8u, 10u, 12u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  6u,  9u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  6u, 10u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  7u, 11u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  7u, 11u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  8u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  9u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  9u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  9u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u,  9u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u, 11u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
     0u, 14u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u,
    10u, 15u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u, 16u,  0u,  0u,  0u,  0u,  0u
};

static const jpegwrite_huff_table_t JPEGWRITE_DHT_ENTRIES[4] = {
    {0x00u, JPEGWRITE_DC_LUMA_COUNTS, JPEGWRITE_DC_LUMA_SYMBOLS, JPEGWRITE_DC_SYMBOLS},
    {0x10u, JPEGWRITE_AC_LUMA_COUNTS, JPEGWRITE_AC_LUMA_SYMBOLS, JPEGWRITE_AC_SYMBOLS},
    {0x01u, JPEGWRITE_DC_CHROMA_COUNTS, JPEGWRITE_DC_CHROMA_SYMBOLS, JPEGWRITE_DC_SYMBOLS},
    {0x11u, JPEGWRITE_AC_CHROMA_COUNTS, JPEGWRITE_AC_CHROMA_SYMBOLS, JPEGWRITE_AC_SYMBOLS}
};

static const uint8_t JPEGWRITE_BYTES[256] = {
      0u,   1u,   2u,   3u,   4u,   5u,   6u,   7u,   8u,   9u,  10u,  11u,  12u,  13u,  14u,  15u,
     16u,  17u,  18u,  19u,  20u,  21u,  22u,  23u,  24u,  25u,  26u,  27u,  28u,  29u,  30u,  31u,
     32u,  33u,  34u,  35u,  36u,  37u,  38u,  39u,  40u,  41u,  42u,  43u,  44u,  45u,  46u,  47u,
     48u,  49u,  50u,  51u,  52u,  53u,  54u,  55u,  56u,  57u,  58u,  59u,  60u,  61u,  62u,  63u,
     64u,  65u,  66u,  67u,  68u,  69u,  70u,  71u,  72u,  73u,  74u,  75u,  76u,  77u,  78u,  79u,
     80u,  81u,  82u,  83u,  84u,  85u,  86u,  87u,  88u,  89u,  90u,  91u,  92u,  93u,  94u,  95u,
     96u,  97u,  98u,  99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u,
    112u, 113u, 114u, 115u, 116u, 117u, 118u, 119u, 120u, 121u, 122u, 123u, 124u, 125u, 126u, 127u,
    128u, 129u, 130u, 131u, 132u, 133u, 134u, 135u, 136u, 137u, 138u, 139u, 140u, 141u, 142u, 143u,
    144u, 145u, 146u, 147u, 148u, 149u, 150u, 151u, 152u, 153u, 154u, 155u, 156u, 157u, 158u, 159u,
    160u, 161u, 162u, 163u, 164u, 165u, 166u, 167u, 168u, 169u, 170u, 171u, 172u, 173u, 174u, 175u,
    176u, 177u, 178u, 179u, 180u, 181u, 182u, 183u, 184u, 185u, 186u, 187u, 188u, 189u, 190u, 191u,
    192u, 193u, 194u, 195u, 196u, 197u, 198u, 199u, 200u, 201u, 202u, 203u, 204u, 205u, 206u, 207u,
    208u, 209u, 210u, 211u, 212u, 213u, 214u, 215u, 216u, 217u, 218u, 219u, 220u, 221u, 222u, 223u,
    224u, 225u, 226u, 227u, 228u, 229u, 230u, 231u, 232u, 233u, 234u, 235u, 236u, 237u, 238u, 239u,
    240u, 241u, 242u, 243u, 244u, 245u, 246u, 247u, 248u, 249u, 250u, 251u, 252u, 253u, 254u, 255u
};

uint8_t jpegwrite_byte(uint32_t value) {
    return JPEGWRITE_BYTES[value & UINT8_MAX];
}

const uint8_t *jpegwrite_zigzag_table(void) {
    return JPEGWRITE_ZIGZAG;
}

/* A quality of 50 takes the tables as they stand, 100 percent of them; a lower one takes more, a higher one less. */
enum {
    JPEGWRITE_PERCENT = 100,
    JPEGWRITE_HALF_PERCENT = 50,
    JPEGWRITE_QUALITY_PLAIN = 50,
    JPEGWRITE_SCALE_PER_QUALITY = 2
};

static uint32_t jpegwrite_quality_scale(uint32_t quality) {
    if (quality < JPEGWRITE_QUALITY_PLAIN) {
        return (uint32_t)(JPEGWRITE_PERCENT * JPEGWRITE_QUALITY_PLAIN) / quality;
    }
    return (uint32_t)(JPEGWRITE_PERCENT * JPEGWRITE_SCALE_PER_QUALITY) - (JPEGWRITE_SCALE_PER_QUALITY * quality);
}

static uint8_t jpegwrite_scale_value(uint8_t base_value, uint32_t scale) {
    uint32_t scaled = (((uint32_t)base_value * scale) + JPEGWRITE_HALF_PERCENT) / JPEGWRITE_PERCENT;
    if (scaled < 1u) {
        return 1u;
    }
    if (scaled > UINT8_MAX) {
        return UINT8_MAX;
    }
    return jpegwrite_byte(scaled);
}

void jpegwrite_build_quant(uint32_t quality, uint8_t luma[JPEGWRITE_QUANT_VALUES],
                           uint8_t chroma[JPEGWRITE_QUANT_VALUES]) {
    uint32_t scale = jpegwrite_quality_scale(quality);
    for (uint32_t index = 0u; index < JPEGWRITE_QUANT_VALUES; index++) {
        luma[index] = jpegwrite_scale_value(JPEGWRITE_BASE_LUMA[index], scale);
        chroma[index] = jpegwrite_scale_value(JPEGWRITE_BASE_CHROMA[index], scale);
    }
}

jpegwrite_huff_table_t jpegwrite_dht_entry(uint32_t index) {
    return JPEGWRITE_DHT_ENTRIES[index];
}

jpegwrite_huff_code_t jpegwrite_dc_code(bool is_chroma, uint32_t category) {
    jpegwrite_huff_code_t code = {0u, 0u};
    if (category >= JPEGWRITE_DC_SYMBOLS) {
        return code;
    }
    if (is_chroma) {
        code.bits = JPEGWRITE_DC_CHROMA_CODE[category];
        code.length = JPEGWRITE_DC_CHROMA_LEN[category];
        return code;
    }
    code.bits = JPEGWRITE_DC_LUMA_CODE[category];
    code.length = JPEGWRITE_DC_LUMA_LEN[category];
    return code;
}

jpegwrite_huff_code_t jpegwrite_ac_code(bool is_chroma, uint32_t symbol) {
    jpegwrite_huff_code_t code = {0u, 0u};
    if (symbol >= JPEGWRITE_AC_LOOKUP) {
        return code;
    }
    if (is_chroma) {
        code.bits = JPEGWRITE_AC_CHROMA_CODE[symbol];
        code.length = JPEGWRITE_AC_CHROMA_LEN[symbol];
        return code;
    }
    code.bits = JPEGWRITE_AC_LUMA_CODE[symbol];
    code.length = JPEGWRITE_AC_LUMA_LEN[symbol];
    return code;
}
