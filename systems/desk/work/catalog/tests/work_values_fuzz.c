#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/tests/model_rows.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum { OWN_ENTRIES = 103, PAYLOAD_CAP = 7800, HEADER_BYTES = 2, RANGE_ROWS = 85, REC_RANGE_ROWS = 27, MODEL_ROWS_MAX = 128 };

_Static_assert(OWN_ENTRIES == WORK_ENTRIES, "work_values_fuzz covers every entry");

typedef struct span {
    uint8_t offset;
    uint8_t bytes;
} span;

typedef struct shape {
    uint16_t fixed;
    uint16_t tail_max;
    uint16_t record_bytes;
    span reserved;
    span count;
    span part;
    span rec_reserved;
} shape;

typedef struct range_row {
    uint8_t entry;
    uint8_t offset;
    uint8_t bytes;
    int64_t low;
    int64_t high;
} range_row;

static const shape shapes[OWN_ENTRIES] = {
    {48, 7680, 120, {44, 4}, {40, 2}, {0, 0}, {21, 3}},   {104, 0, 0, {99, 5}, {0, 0}, {0, 0}, {0, 0}},
    {112, 0, 0, {105, 7}, {0, 0}, {0, 0}, {0, 0}},        {16, 0, 0, {12, 4}, {0, 0}, {0, 0}, {0, 0}},
    {16, 0, 0, {8, 8}, {0, 0}, {0, 0}, {0, 0}},           {48, 0, 0, {39, 9}, {0, 0}, {0, 0}, {0, 0}},
    {48, 0, 0, {44, 4}, {0, 0}, {0, 0}, {0, 0}},          {40, 0, 0, {38, 2}, {0, 0}, {0, 0}, {0, 0}},
    {40, 0, 0, {39, 1}, {0, 0}, {0, 0}, {0, 0}},          {48, 0, 0, {41, 7}, {0, 0}, {0, 0}, {0, 0}},
    {16, 0, 0, {8, 8}, {0, 0}, {0, 0}, {0, 0}},           {8, 0, 0, {4, 4}, {0, 0}, {0, 0}, {0, 0}},
    {40, 0, 0, {38, 2}, {0, 0}, {0, 0}, {0, 0}},          {48, 480, 40, {40, 8}, {38, 2}, {0, 0}, {33, 7}},
    {80, 0, 0, {72, 8}, {0, 0}, {0, 0}, {0, 0}},          {48, 0, 0, {42, 6}, {0, 0}, {0, 0}, {0, 0}},
    {80, 0, 0, {73, 7}, {0, 0}, {0, 0}, {0, 0}},          {48, 1920, 120, {40, 8}, {36, 2}, {0, 0}, {21, 3}},
    {48, 0, 0, {41, 7}, {0, 0}, {0, 0}, {0, 0}},          {16, 512, 0, {8, 8}, {0, 0}, {6, 2}, {0, 0}},
    {80, 512, 0, {75, 5}, {0, 0}, {70, 2}, {0, 0}},       {40, 64, 1, {34, 6}, {32, 2}, {0, 0}, {0, 0}},
    {16, 0, 0, {8, 8}, {0, 0}, {0, 0}, {0, 0}},           {56, 0, 0, {47, 9}, {0, 0}, {0, 0}, {0, 0}},
    {48, 0, 0, {0, 0}, {0, 0}, {0, 0}, {0, 0}},           {24, 0, 0, {12, 12}, {0, 0}, {0, 0}, {0, 0}},
    {16, 0, 0, {5, 11}, {0, 0}, {0, 0}, {0, 0}},          {48, 0, 0, {45, 3}, {0, 0}, {0, 0}, {0, 0}},
    {48, 0, 0, {38, 10}, {0, 0}, {0, 0}, {0, 0}},         {48, 0, 0, {45, 3}, {0, 0}, {0, 0}, {0, 0}},
    {56, 0, 0, {46, 10}, {0, 0}, {0, 0}, {0, 0}},         {16, 0, 0, {12, 4}, {0, 0}, {0, 0}, {0, 0}},
    {8, 2048, 0, {2, 6}, {0, 0}, {0, 2}, {0, 0}},         {8, 0, 0, {6, 2}, {0, 0}, {0, 0}, {0, 0}},
    {8, 0, 0, {5, 3}, {0, 0}, {0, 0}, {0, 0}},            {8, 0, 0, {4, 4}, {0, 0}, {0, 0}, {0, 0}},
    {64, 0, 0, {57, 7}, {0, 0}, {0, 0}, {0, 0}},          {8, 0, 0, {4, 4}, {0, 0}, {0, 0}, {0, 0}},
    {8, 0, 0, {0, 8}, {0, 0}, {0, 0}, {0, 0}},            {104, 0, 0, {99, 5}, {0, 0}, {0, 0}, {0, 0}},
    {48, 480, 40, {40, 8}, {38, 2}, {0, 0}, {35, 5}},     {16, 0, 0, {9, 7}, {0, 0}, {0, 0}, {0, 0}},
    {48, 0, 0, {45, 3}, {0, 0}, {0, 0}, {0, 0}},
    {16, 0, 0, {12, 4}, {0, 0}, {0, 0}, {0, 0}},
    {8, 0, 0, {0, 0}, {0, 0}, {0, 0}, {0, 0}},
    {56, 0, 0, {20, 4}, {0, 0}, {0, 0}, {0, 0}},
    {72, 0, 0, {13, 3}, {0, 0}, {0, 0}, {0, 0}},
    {96, 0, 0, {37, 3}, {0, 0}, {0, 0}, {0, 0}},
    {72, 0, 0, {20, 4}, {0, 0}, {0, 0}, {0, 0}},
    {72, 0, 0, {20, 4}, {0, 0}, {0, 0}, {0, 0}},
    {64, 65440, 0, {57, 7}, {0, 0}, {40, 2}, {0, 0}},
    {104, 65400, 0, {38, 2}, {0, 0}, {30, 2}, {0, 0}},
    {8, 0, 0, {4, 4}, {0, 0}, {0, 0}, {0, 0}},
    {48, 0, 0, {45, 3}, {0, 0}, {0, 0}, {0, 0}},
    {24, 384, 0, {20, 4}, {0, 0}, {12, 2}, {0, 0}},
    {152, 160, 40, {0, 0}, {151, 1}, {0, 0}, {36, 4}},
    {56, 768, 0, {54, 2}, {0, 0}, {44, 2}, {0, 0}},
    {48, 0, 0, {42, 6}, {0, 0}, {0, 0}, {0, 0}},
    {16, 0, 0, {14, 2}, {0, 0}, {0, 0}, {0, 0}},
    {16, 0, 0, {10, 6}, {0, 0}, {0, 0}, {0, 0}},
    {8, 0, 0, {0, 0}, {0, 0}, {0, 0}, {0, 0}},
    {16, 0, 0, {9, 7}, {0, 0}, {0, 0}, {0, 0}},
    {16, 0, 0, {9, 7}, {0, 0}, {0, 0}, {0, 0}},
    {8, 0, 0, {4, 4}, {0, 0}, {0, 0}, {0, 0}},
    {152, 160, 40, {146, 6}, {144, 1}, {0, 0}, {36, 4}},
    {40, 0, 0, {30, 10}, {0, 0}, {0, 0}, {0, 0}},
    {48, 0, 0, {42, 6}, {0, 0}, {0, 0}, {0, 0}},
    {240, 504, 56, {228, 12}, {224, 2}, {0, 0}, {45, 11}},
    {48, 160, 40, {41, 7}, {40, 1}, {0, 0}, {36, 4}},
    {48, 0, 0, {43, 5}, {0, 0}, {0, 0}, {0, 0}},
    {8, 128, 0, {2, 6}, {0, 0}, {0, 2}, {0, 0}},
    {48, 0, 0, {47, 1}, {0, 0}, {0, 0}, {0, 0}},
    {40, 64, 1, {34, 6}, {32, 2}, {0, 0}, {0, 0}},
    {48, 0, 0, {45, 3}, {0, 0}, {0, 0}, {0, 0}},
    {56, 0, 0, {52, 4}, {0, 0}, {0, 0}, {0, 0}},
    {80, 65424, 0, {74, 6}, {0, 0}, {40, 2}, {0, 0}},
    {104, 65400, 0, {38, 2}, {0, 0}, {30, 2}, {0, 0}},
    {48, 0, 0, {46, 2}, {0, 0}, {0, 0}, {0, 0}},
    {16, 0, 0, {11, 5}, {0, 0}, {0, 0}, {0, 0}},
    {224, 65280, 0, {62, 2}, {0, 0}, {40, 2}, {0, 0}},
    {104, 65400, 0, {38, 2}, {0, 0}, {30, 2}, {0, 0}},
    {88, 0, 0, {83, 5}, {0, 0}, {0, 0}, {0, 0}},
    {48, 0, 0, {9, 3}, {0, 0}, {0, 0}, {0, 0}},
    {40, 6144, 48, {34, 6}, {32, 2}, {0, 0}, {5, 3}},
    {40, 7168, 112, {34, 6}, {32, 2}, {0, 0}, {7, 1}},
    {88, 512, 8, {85, 3}, {80, 2}, {0, 0}, {0, 0}},
    {72, 0, 0, {0, 0}, {0, 0}, {0, 0}, {0, 0}},
    {8, 0, 0, {0, 0}, {0, 0}, {0, 0}, {0, 0}},
    {88, 0, 0, {83, 1}, {0, 0}, {0, 0}, {0, 0}},
    {40, 0, 0, {17, 7}, {0, 0}, {0, 0}, {0, 0}},
    {24, 0, 0, {0, 0}, {0, 0}, {0, 0}, {0, 0}},
    {80, 0, 0, {78, 2}, {0, 0}, {0, 0}, {0, 0}},
    {16, 0, 0, {13, 3}, {0, 0}, {0, 0}, {0, 0}},
    {16, 0, 0, {12, 4}, {0, 0}, {0, 0}, {0, 0}},
    {80, 0, 0, {76, 4}, {0, 0}, {0, 0}, {0, 0}},
    {16, 0, 0, {13, 3}, {0, 0}, {0, 0}, {0, 0}},
    {152, 0, 0, {150, 2}, {0, 0}, {0, 0}, {0, 0}},
    {112, 0, 0, {111, 1}, {0, 0}, {0, 0}, {0, 0}},
    {40, 0, 0, {37, 3}, {0, 0}, {0, 0}, {0, 0}},
    {8, 0, 0, {5, 3}, {0, 0}, {0, 0}, {0, 0}},
    {88, 0, 0, {0, 0}, {0, 0}, {0, 0}, {0, 0}},
    {112, 0, 0, {111, 1}, {0, 0}, {0, 0}, {0, 0}},
    {40, 0, 0, {37, 3}, {0, 0}, {0, 0}, {0, 0}},
};

static const range_row ranges[RANGE_ROWS] = {
    {0, 40, 2, 0, 64},          {2, 100, 2, 1, 64},         {2, 104, 1, 0, 3},
    {3, 4, 2, 0, 63},           {3, 6, 1, 1, 6},            {3, 7, 1, 1, WORK_PHASE_MAX},
    {4, 4, 2, 0, 63},           {4, 6, 1, 1, 4},            {4, 7, 1, 0, WORK_STOP_MAX},
    {5, 36, 2, 0, 63},          {5, 38, 1, 1, 8},           {7, 36, 2, 0, 63},
    {8, 36, 2, 0, 63},          {8, 38, 1, 1, 4},           {9, 36, 2, 0, 63},
    {9, 38, 1, 1, 4},           {9, 39, 1, 0, WORK_STOP_MAX}, {9, 40, 1, 0, 2},
    {10, 4, 2, 1, 10},           {12, 36, 2, 0, 63},         {13, 36, 2, 0, 63},
    {13, 38, 2, 1, 12},         {14, 68, 2, 0, 63},         {14, 70, 1, 1, 8},
    {14, 71, 1, 1, 10},         {15, 36, 2, 0, 63},         {15, 38, 1, 0, 1},
    {15, 39, 1, 0, WORK_STOP_MAX}, {15, 40, 1, 0, 10},         {15, 41, 1, 0, 12},
    {16, 68, 2, 0, 63},         {16, 70, 1, 1, 4},          {16, 71, 1, 0, 6},
    {16, 72, 1, 0, 2},          {17, 32, 2, 0, 16},         {17, 34, 2, 0, 3600},
    {17, 36, 2, 1, 16},         {17, 38, 2, 0, 15},         {18, 36, 2, 1, 16},
    {18, 38, 2, 1, 16},         {18, 40, 1, 1, 2},          {19, 4, 2, 0, 15},
    {19, 6, 2, 0, 512},         {20, 68, 2, 0, 16},         {20, 70, 2, 0, 512},
    {20, 72, 1, 1, 2},          {20, 73, 1, 0, 2},          {20, 74, 1, 0, WORK_STOP_MAX},
    {21, 32, 2, 1, 64},         {22, 0, 4, 3600, 2592000},  {22, 4, 4, 604800, 63072000},
    {23, 44, 2, 0, 63},         {23, 46, 1, 1, 2},          {24, 44, 2, 0, 63},
    {24, 46, 1, 1, 8},          {24, 47, 1, 1, 9},          {25, 0, 4, 3600, 2592000},
    {25, 4, 4, 0, 2592000},     {25, 8, 4, 0, 86400},       {26, 0, 2, 0, 1439},
    {26, 2, 2, 0, 1439},        {26, 4, 1, 0, 1},           {27, 40, 4, 1, 4294967295},
    {27, 44, 1, 0, WORK_STOP_MAX}, {28, 36, 1, 1, 4},          {28, 37, 1, 0, WORK_STOP_MAX},
    {29, 44, 1, 0, WORK_STOP_MAX}, {30, 44, 1, 1, 6},          {30, 45, 1, 0, WORK_STOP_MAX},
    {32, 0, 2, 0, 2048},        {35, 0, 2, 1, 12},          {36, 12, 4, 1, 16777216},
    {36, 16, 4, 1, 16384},      {36, 20, 4, 1, 16384},      {36, 56, 1, 0, 1},
    {73, 40, 4, 1, 4294967295}, {73, 44, 1, 0, 1},
    {74, 48, 4, 1, 4294967295},
    {81, 80, 1, 1, 2}, {81, 81, 1, 0, 100}, {82, 8, 1, 1, 7},
    {83, 32, 2, 1, 128},
    {84, 32, 2, 1, 64},
    {92, 12, 1, 5, 50}, {95, 12, 1, 1, 4},
};

static const range_row rec_ranges[REC_RANGE_ROWS] = {
    {13, 32, 1, 1, 10}, {21, 0, 1, 1, 2}, {40, 32, 2, 0, 2048}, {40, 34, 1, 1, 10},
    {55, 32, 4, 1, 16777216},
    {64, 32, 4, 1, 16777216}, {67, 44, 1, 1, 9}, {68, 32, 4, 1, 16777216},
    {83, 2, 1, 1, 2}, {83, 3, 1, 0, 100},
    {83, 8, 2, 0, 1279}, {83, 10, 2, 0, 799},
    {83, 12, 2, 1, 1280}, {83, 14, 2, 1, 800},
    {84, 2, 1, 0, 1}, {84, 3, 1, 0, 100}, {84, 5, 1, 0, 4}, {84, 6, 1, 0, 64},
    {84, 8, 2, 0, 1279}, {84, 10, 2, 0, 799}, {84, 12, 2, 1, 1280}, {84, 14, 2, 1, 800},
    {85, 0, 4, 0, 30000}, {85, 4, 1, 1, 9}, {85, 5, 1, 0, 15}, {85, 6, 1, 0, 63}, {85, 7, 1, 0, 10},
};

static const range_row extra_ranges[] = {
    {37, 0, 2, 1, 9}, {40, 36, 2, 0, 63}, {40, 38, 2, 1, 12},
    {41, 4, 2, 0, 63},          {41, 8, 1, 0, WORK_STOP_MAX},
    {45, 16, 2, 1, 16}, {45, 18, 1, 1, 2}, {45, 19, 1, 0, 4},
    {46, 8, 4, 0, 15000}, {46, 12, 1, 1, 8},
    {47, 32, 4, 0, 15000}, {47, 36, 1, 1, 8},
    {48, 16, 2, 0, 599}, {48, 18, 1, 0, 10}, {48, 19, 1, 0, 1},
    {49, 8, 4, 0, 3600}, {49, 16, 2, 0, 599}, {49, 18, 1, 0, 10}, {49, 19, 1, 0, 8},
    {50, 32, 4, 0, 15000}, {50, 36, 4, 0, 1048576}, {50, 40, 2, 1, 16}, {50, 42, 2, 1, 253}, {50, 56, 1, 0, 1},
    {51, 12, 4, 0, 65400}, {51, 16, 4, 0, 4}, {51, 20, 2, 0, 599}, {51, 22, 1, 0, 9},
    {51, 23, 1, 0, 1}, {51, 24, 1, 0, 1}, {51, 25, 1, 0, 4},
    {51, 26, 1, 0, 3}, {51, 27, 1, 0, 3}, {51, 28, 1, 0, 3}, {51, 29, 1, 0, 3},
    {51, 30, 2, 0, 256}, {51, 32, 2, 0, 256}, {51, 34, 2, 0, 256}, {51, 36, 2, 0, 256},
    {52, 0, 4, 1, 86400},       {53, 44, 1, 1, WORK_STOP_REQ_MAX},
    {54, 0, 4, 0, 7200}, {54, 4, 4, 0, 600}, {54, 8, 4, 0, 3600},
    {54, 12, 2, 1, 253}, {54, 14, 2, 0, 64}, {54, 16, 2, 0, 64}, {54, 18, 2, 0, 15000},
    {55, 128, 8, 1, 9223372036854775807LL}, {55, 144, 4, 0, 8192},
    {55, 148, 2, 1, 65535}, {55, 150, 1, 0, 3}, {55, 151, 1, 0, 4},
    {56, 32, 8, 1, 9223372036854775807LL}, {56, 44, 2, 0, 256}, {56, 46, 2, 0, 512},
    {56, 48, 1, 1, 4}, {56, 49, 1, 0, 11}, {56, 50, 1, 0, 1}, {56, 51, 1, 0, 8},
    {56, 52, 1, 0, 1}, {56, 53, 1, 0, 6},
    {57, 32, 8, 1, 9223372036854775807LL}, {57, 40, 1, 1, 4}, {57, 41, 1, 1, 4},
    {58, 8, 4, 0, 599},         {58, 12, 1, 1, WORK_CLUB_CLAIM_MAX},
    {64, 128, 8, 1, 9223372036854775807LL}, {64, 136, 4, 0, 8192},
    {64, 140, 2, 1, 65535}, {64, 142, 1, 0, 3}, {64, 143, 1, 0, 1}, {64, 144, 1, 0, 4}, {64, 145, 1, 0, 1},
    {65, 16, 8, 1, 9223372036854775807LL}, {65, 28, 1, 1, 9}, {65, 29, 1, 0, 4},
    {66, 32, 8, 1, 9223372036854775807LL}, {66, 40, 1, 1, 9}, {66, 41, 1, 0, 4},
    {67, 224, 2, 0, 9}, {67, 226, 1, 0, 1}, {67, 227, 1, 0, 4},
    {68, 32, 8, 1, 9223372036854775807LL}, {68, 40, 1, 1, 4},
    {69, 32, 8, 1, 9223372036854775807LL}, {69, 40, 1, 0, 1}, {69, 41, 1, 0, 4}, {69, 42, 1, 0, 5},
    {70, 0, 2, 1, 128},
    {72, 32, 2, 1, 64},
    {75, 32, 4, 0, 15000}, {75, 36, 4, 0, 1048576}, {75, 40, 2, 1, 16}, {75, 42, 2, 1, 253},
    {75, 56, 1, 0, 1}, {75, 57, 1, 0, 4},
    {75, 58, 1, 0, 1}, {75, 59, 1, 0, 1}, {75, 60, 1, 0, 1}, {75, 61, 1, 0, 1},
    {75, 62, 1, 0, 40}, {75, 63, 1, 0, 40}, {75, 64, 1, 0, 40}, {75, 65, 1, 0, 40},
    {75, 66, 2, 0, 256}, {75, 68, 2, 0, 256}, {75, 70, 2, 0, 256}, {75, 72, 2, 0, 256},
    {76, 12, 4, 0, 65400}, {76, 16, 4, 0, 4}, {76, 20, 2, 0, 599}, {76, 22, 1, 0, 11},
    {76, 23, 1, 0, 1}, {76, 24, 1, 0, 1}, {76, 25, 1, 0, 4},
    {76, 26, 1, 0, 3}, {76, 27, 1, 0, 3}, {76, 28, 1, 0, 3}, {76, 29, 1, 0, 3},
    {76, 30, 2, 0, 256}, {76, 32, 2, 0, 256}, {76, 34, 2, 0, 256}, {76, 36, 2, 0, 256},
    {79, 32, 4, 0, 15000}, {79, 36, 4, 0, 1048576}, {79, 40, 2, 1, 16}, {79, 42, 2, 1, 253},
    {79, 56, 1, 0, 1}, {79, 57, 1, 0, 4},
    {79, 58, 1, 0, 4}, {79, 59, 1, 0, 4}, {79, 60, 1, 0, 4}, {79, 61, 1, 0, 4},
    {79, 64, 4, 0, 1048576}, {79, 68, 4, 0, 1048576}, {79, 72, 4, 0, 1048576}, {79, 76, 4, 0, 1048576},
    {79, 80, 4, 0, 65280}, {79, 84, 4, 0, 65280}, {79, 88, 4, 0, 65280}, {79, 92, 4, 0, 65280},
    {80, 12, 4, 0, 65400}, {80, 16, 4, 0, 4}, {80, 20, 2, 0, 599}, {80, 22, 1, 0, 10},
    {80, 23, 1, 0, 1}, {80, 24, 1, 0, 1}, {80, 25, 1, 0, 4},
    {80, 26, 1, 0, 3}, {80, 27, 1, 0, 3}, {80, 28, 1, 0, 3}, {80, 29, 1, 0, 3},
    {80, 30, 2, 0, 256}, {80, 32, 2, 0, 256}, {80, 34, 2, 0, 256}, {80, 36, 2, 0, 256},
    {85, 64, 1, 0, 64}, {85, 65, 1, 0, 64}, {85, 66, 1, 0, 64}, {85, 67, 1, 0, 64}, {85, 68, 1, 0, 64},
    {85, 69, 1, 0, 64}, {85, 70, 1, 0, 64}, {85, 71, 1, 0, 64}, {85, 72, 1, 0, 64}, {85, 73, 1, 0, 64},
    {85, 74, 1, 0, 64}, {85, 75, 1, 0, 64}, {85, 76, 1, 0, 64}, {85, 77, 1, 0, 64}, {85, 78, 1, 0, 64},
    {85, 79, 1, 0, 64}, {85, 80, 2, 1, 64}, {85, 82, 1, 1, 16}, {85, 83, 1, 1, 7}, {85, 84, 1, 0, 1}, {86, 70, 2, 1, 64},
    {87, 4, 2, 0, 63}, {87, 6, 1, 0, 63}, {87, 7, 1, 0, 7}, {88, 76, 2, 0, 63}, {88, 78, 1, 1, 5},
    {88, 79, 1, 0, 15}, {88, 80, 1, 0, 7}, {88, 81, 1, 1, 63}, {88, 82, 1, 0, 3}, {89, 16, 1, 1, 14}, {90, 8, 2, 0, 63},
    {90, 10, 1, 0, 63}, {90, 11, 1, 1, 63}, {90, 13, 1, 0, 5}, {90, 14, 1, 0, 15}, {90, 15, 1, 0, 7},
    {91, 72, 4, 1, 4294967295}, {91, 76, 1, 0, 1}, {91, 77, 1, 1, 2},
    {96, 148, 1, 0, 1}, {96, 149, 1, 1, 2}, {97, 110, 1, 1, 4},
    {98, 32, 1, 1, 4}, {98, 33, 1, 0, 1}, {98, 34, 1, 0, 21}, {98, 35, 1, 0, 63}, {98, 36, 1, 0, 2},
    {101, 110, 1, 1, 4}, {102, 32, 1, 1, 4}, {102, 33, 1, 0, 1}, {102, 34, 1, 0, 21}, {102, 35, 1, 0, 63}, {102, 36, 1, 0, 2},
};

static unsigned char buffer[PAYLOAD_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t load_le(const unsigned char *bytes, uint32_t offset, uint32_t width) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < width; index++) {
        value |= (uint64_t)bytes[offset + index] << (8u * index);
    }
    return value;
}

static bool reserved_nonzero(const shape *model, uint32_t length) {
    for (uint32_t byte = 0; byte < model->reserved.bytes && model->reserved.offset + byte < length; byte++) {
        if (buffer[model->reserved.offset + byte] != 0) return true;
    }
    return false;
}

static bool records_reserved_nonzero(const shape *model, uint32_t length) {
    uint32_t offset = model->fixed;
    if (model->rec_reserved.bytes == 0u) return false;
    while (offset + model->record_bytes <= length) {
        for (uint32_t byte = 0; byte < model->rec_reserved.bytes; byte++) {
            if (buffer[offset + model->rec_reserved.offset + byte] != 0) return true;
        }
        offset += model->record_bytes;
    }
    return false;
}

static evcat_validity model_layout(const shape *model, uint32_t length) {
    uint64_t remaining;
    if (length < model->fixed) return EVCAT_SHORT;
    if (length > (uint32_t)model->fixed + model->tail_max) return EVCAT_LONG;
    if (reserved_nonzero(model, length)) return EVCAT_NOT_ZERO;
    remaining = length - model->fixed;
    if (model->part.bytes != 0u && load_le(buffer, model->part.offset, model->part.bytes) != remaining) {
        return EVCAT_TAIL_MISMATCH;
    }
    if (model->count.bytes != 0u) {
        uint64_t count = load_le(buffer, model->count.offset, model->count.bytes);
        if (count * model->record_bytes != remaining) return EVCAT_TAIL_MISMATCH;
        if (records_reserved_nonzero(model, length)) return EVCAT_NOT_ZERO;
    }
    return EVCAT_VALID;
}

static bool range_row_fails(const range_row *row, uint32_t base) {
    uint64_t raw = load_le(buffer, base + row->offset, row->bytes);
    if (row->bytes == 8u && row->low >= 0) return raw < (uint64_t)row->low || raw > (uint64_t)row->high;
    int64_t value = (int64_t)raw;
    return value < row->low || value > row->high;
}

static evcat_validity model_record_values(uint8_t entry, uint32_t length) {
    const shape *model = &shapes[entry];
    uint32_t offset = model->fixed;
    if (model->record_bytes == 0u) return EVCAT_VALID;
    while (offset + model->record_bytes <= length) {
        for (size_t index = 0; index < REC_RANGE_ROWS; index++) {
            if (rec_ranges[index].entry == entry && range_row_fails(&rec_ranges[index], offset)) {
                return EVCAT_OUT_OF_RANGE;
            }
        }
        offset += model->record_bytes;
    }
    return EVCAT_VALID;
}

static evcat_validity model_values(uint8_t entry, uint32_t length) {
    size_t extra_count = sizeof extra_ranges / sizeof extra_ranges[0];
    for (size_t index = 0; index < RANGE_ROWS; index++) {
        if (ranges[index].entry == entry && range_row_fails(&ranges[index], 0u)) return EVCAT_OUT_OF_RANGE;
    }
    for (size_t index = 0; index < extra_count; index++) {
        if (extra_ranges[index].entry == entry && range_row_fails(&extra_ranges[index], 0u)) {
            return EVCAT_OUT_OF_RANGE;
        }
    }
    return model_record_values(entry, length);
}

static void shape_payload(const shape *model, uint32_t *length) {
    uint32_t tail = *length > model->fixed ? *length - model->fixed : 0u;
    uint32_t value = tail;
    if (tail > model->tail_max) tail = model->tail_max;
    if (model->record_bytes != 0u) {
        value = tail / model->record_bytes;
        tail = value * model->record_bytes;
    }
    *length = model->fixed + tail;
    if (model->reserved.bytes != 0u) memset(buffer + model->reserved.offset, 0, model->reserved.bytes);
    if (model->part.bytes == 2u) memcpy(buffer + model->part.offset, &tail, 2u);
    if (model->count.bytes == 2u) memcpy(buffer + model->count.offset, &value, 2u);
    if (model->count.bytes == 1u) {
        uint8_t byte_val = (uint8_t)value;
        memcpy(buffer + model->count.offset, &byte_val, 1u);
    }
    for (uint32_t rec = 0; model->rec_reserved.bytes != 0u && rec < value; rec++) {
        uint32_t off = model->fixed + rec * model->record_bytes + model->rec_reserved.offset;
        memset(buffer + off, 0, model->rec_reserved.bytes);
    }
}

static bool multi_part_tail_ok(uint8_t entry, uint32_t remaining) {
    uint64_t sum = 0;
    if (entry == 50 || entry == 75 || entry == 79) {
        sum = load_le(buffer, 40, 2) + load_le(buffer, 42, 2) + load_le(buffer, 44, 2) +
              load_le(buffer, 46, 2) + load_le(buffer, 48, 2) + load_le(buffer, 50, 2) + load_le(buffer, 52, 4);
        if (entry == 75) {
            sum += load_le(buffer, 62, 1) + load_le(buffer, 63, 1) + load_le(buffer, 64, 1) + load_le(buffer, 65, 1);
            sum += load_le(buffer, 66, 2) + load_le(buffer, 68, 2) + load_le(buffer, 70, 2) + load_le(buffer, 72, 2);
        }
    } else if (entry == 51 || entry == 76 || entry == 80) {
        sum = load_le(buffer, 12, 4) + load_le(buffer, 30, 2) + load_le(buffer, 32, 2) +
              load_le(buffer, 34, 2) + load_le(buffer, 36, 2);
    } else if (entry == 54) {
        sum = load_le(buffer, 12, 2) + load_le(buffer, 14, 2) + load_le(buffer, 16, 2);
    } else if (entry == 56) {
        sum = load_le(buffer, 44, 2) + load_le(buffer, 46, 2);
    } else {
        return true;
    }
    return sum == remaining;
}

static void check_multi_part_entry(uint8_t entry, uint32_t length) {
    const shape *model = &shapes[entry];
    evcat_validity expected = EVCAT_VALID;
    evcat_validity layout = evcat_layout(work_catalog.entries[entry], buffer, length);
    if (length < model->fixed) expected = EVCAT_SHORT;
    else if (length > (uint32_t)model->fixed + model->tail_max) expected = EVCAT_LONG;
    else if (reserved_nonzero(model, length)) expected = EVCAT_NOT_ZERO;
    else if (!multi_part_tail_ok(entry, length - model->fixed)) expected = EVCAT_TAIL_MISMATCH;
    require(layout == expected);
    if (layout == EVCAT_VALID) {
        require(evcat_values(work_catalog.entries[entry], buffer, length) == model_values(entry, length));
    } else {
        require((uint32_t)evcat_values(work_catalog.entries[entry], buffer, length) <= EVCAT_OUT_OF_RANGE);
    }
}

static bool multi_part_entry(uint8_t entry) {
    return entry == 50 || entry == 51 || entry == 54 || entry == 56 || entry == 75 || entry == 76 ||
           entry == 79 || entry == 80;
}

static bool work_screen_fuzz_zero(uint32_t offset, uint32_t bytes) {
    for (uint32_t index = 0u; index < bytes; index++) {
        if (buffer[offset + index] != 0u) return false;
    }
    return true;
}

static bool work_screen_fuzz_hash_ok(const work_screen_check *record) {
    if (record->kind != WORK_SCREEN_KIND_HASH) return true;
    if (record->tol_pct != 0u) return false;
    return record->delta == 0u;
}

static bool work_screen_fuzz_rect_ok(const work_screen_check *record) {
    if (record->width == 0u || record->height == 0u) return false;
    if ((uint32_t)record->left + record->width > 1280u) return false;
    return (uint32_t)record->top + record->height <= 800u;
}

static bool work_screen_fuzz_record_ok(uint32_t offset) {
    work_screen_check record;
    memcpy(&record, buffer + offset, sizeof record);
    if (record.kind < WORK_SCREEN_KIND_HASH || record.kind > WORK_SCREEN_KIND_CROP) return false;
    if (record.tol_pct > 100u) return false;
    if (!work_screen_fuzz_hash_ok(&record)) return false;
    if (!work_screen_fuzz_zero(offset + 5u, 3u)) return false;
    return work_screen_fuzz_rect_ok(&record);
}

static bool work_screen_fuzz_order_ok(uint32_t previous_offset, uint32_t current_offset) {
    work_screen_check previous;
    work_screen_check current;
    memcpy(&previous, buffer + previous_offset, sizeof previous);
    memcpy(&current, buffer + current_offset, sizeof current);
    if (previous.step_index != current.step_index) return previous.step_index < current.step_index;
    return previous.kind < current.kind;
}

static bool work_screen_fuzz_model(uint32_t length) {
    uint64_t count;
    if (length < WORK_SCREEN_CHECKS_LOADED_BYTES) return false;
    count = load_le(buffer, 32u, 2u);
    if (count < 1u || count > WORK_SCREEN_CHECKS_MAX) return false;
    if (length != WORK_SCREEN_CHECKS_LOADED_BYTES + (uint32_t)count * WORK_SCREEN_CHECK_BYTES) return false;
    if (!work_screen_fuzz_zero(34u, 6u)) return false;
    for (uint32_t index = 0u; index < count; index++) {
        uint32_t offset = WORK_SCREEN_CHECKS_LOADED_BYTES + index * WORK_SCREEN_CHECK_BYTES;
        if (!work_screen_fuzz_record_ok(offset)) return false;
        if (index > 0u && !work_screen_fuzz_order_ok(offset - WORK_SCREEN_CHECK_BYTES, offset)) return false;
    }
    return true;
}

bool work_control_fuzz_model(const unsigned char *buffer, uint32_t length);

static model_row catalog_rows[2 * MODEL_ROWS_MAX];

static size_t rows_of(uint8_t entry, const range_row *table, size_t count, model_row *rows) {
    size_t used = 0;
    for (size_t index = 0; index < count; index++) {
        if (table[index].entry != entry) continue;
        require(used < MODEL_ROWS_MAX);
        rows[used++] = (model_row){table[index].offset, table[index].bytes, 1u, table[index].low, table[index].high};
    }
    return used;
}

static void require_model_rows(uint8_t entry) {
    const ev_entry *catalog = work_catalog.entries[entry];
    size_t used = rows_of(entry, ranges, RANGE_ROWS, catalog_rows);
    used += rows_of(entry, extra_ranges, sizeof extra_ranges / sizeof extra_ranges[0], catalog_rows + used);
    require(model_rows_equal(&(model_part){catalog->name, catalog->fields, catalog->field_count, catalog_rows, used}));
    used = rows_of(entry, rec_ranges, REC_RANGE_ROWS, catalog_rows);
    require(model_rows_equal(&(model_part){catalog->name, catalog->tail_fields, catalog->tail_field_count, catalog_rows, used}));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t entry;
    uint32_t length;
    evcat_validity layout;
    if (size < HEADER_BYTES) return 0;
    entry = data[0] % OWN_ENTRIES;
    require_model_rows(entry);
    length = (uint32_t)(size - HEADER_BYTES > PAYLOAD_CAP ? PAYLOAD_CAP : size - HEADER_BYTES);
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, data + HEADER_BYTES, length);
    if ((data[1] & 1u) != 0u) shape_payload(&shapes[entry], &length);
    if (multi_part_entry(entry)) {
        check_multi_part_entry(entry, length);
        return 0;
    }
    layout = evcat_layout(work_catalog.entries[entry], buffer, length);
    require(layout == model_layout(&shapes[entry], length));
    if (layout == EVCAT_VALID) {
        require(evcat_values(work_catalog.entries[entry], buffer, length) == model_values(entry, length));
    } else {
        require((uint32_t)evcat_values(work_catalog.entries[entry], buffer, length) <= EVCAT_OUT_OF_RANGE);
    }
    if (entry == 83u) require(work_screen_checks_valid(buffer, length) == work_screen_fuzz_model(length));
    if (entry == 84u) require(work_control_checks_valid(buffer, length) == work_control_fuzz_model(buffer, length));
    return 0;
}
