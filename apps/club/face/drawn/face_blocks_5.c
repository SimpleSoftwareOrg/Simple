#include "apps/club/face/drawn/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/joins/face_joins.h"
#include "apps/club/face/looks.h"

static const char face_block_next_shift_document[] = {
    123,34,115,117,114,102,97,99,101,73,100,34,58,34,110,101,120,116,95,115,104,105,102,116,34,44,34,99,97,116,97,108,111,
    103,73,100,34,58,34,104,116,116,112,115,58,47,47,97,50,117,105,46,111,114,103,47,115,112,101,99,105,102,105,99,97,116,
    105,111,110,47,118,49,95,48,47,99,97,116,97,108,111,103,115,47,98,97,115,105,99,47,99,97,116,97,108,111,103,46,106,115,
    111,110,34,44,34,109,101,116,97,100,97,116,97,34,58,123,34,101,120,116,101,110,115,105,111,110,115,34,58,123,34,115,105,
    109,112,108,101,95,115,99,114,101,101,110,34,58,123,34,116,105,116,108,101,34,58,34,89,111,117,114,32,110,101,120,116,
    32,115,104,105,102,116,34,44,34,105,99,111,110,34,58,34,101,118,101,110,116,34,44,34,115,111,117,114,99,101,115,34,58,
    123,34,115,104,105,102,116,115,34,58,123,34,114,101,97,100,34,58,34,115,104,105,102,116,115,46,109,105,110,101,34,44,34,
    97,114,103,115,34,58,123,34,110,101,120,116,34,58,49,125,44,34,114,111,119,115,34,58,49,125,125,125,125,125,44,34,99,
    111,109,112,111,110,101,110,116,115,34,58,91,123,34,105,100,34,58,34,114,111,111,116,34,44,34,99,111,109,112,111,110,
    101,110,116,34,58,34,67,111,108,117,109,110,34,44,34,106,117,105,82,111,119,115,34,58,116,114,117,101,44,34,99,104,105,
    108,100,114,101,110,34,58,123,34,112,97,116,104,34,58,34,47,115,104,105,102,116,115,47,114,111,119,115,34,44,34,99,111,
    109,112,111,110,101,110,116,73,100,34,58,34,115,104,105,102,116,34,125,125,44,123,34,105,100,34,58,34,115,104,105,102,
    116,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,67,111,108,117,109,110,34,44,34,99,104,105,108,100,114,101,110,
    34,58,91,34,111,112,101,110,34,44,34,103,111,110,101,34,93,125,44,123,34,105,100,34,58,34,111,112,101,110,34,44,34,99,
    111,109,112,111,110,101,110,116,34,58,34,67,111,108,117,109,110,34,44,34,106,117,105,83,104,111,119,110,34,58,123,34,64,
    99,97,108,108,34,58,34,111,114,34,44,34,97,114,103,115,34,58,123,34,118,97,108,117,101,115,34,58,91,123,34,64,99,97,108,
    108,34,58,34,106,117,105,69,113,117,97,108,34,44,34,97,114,103,115,34,58,123,34,97,34,58,123,34,64,112,97,116,104,34,58,
    34,115,116,97,116,101,34,125,44,34,98,34,58,34,112,108,97,110,110,101,100,34,125,125,44,123,34,64,99,97,108,108,34,58,
    34,106,117,105,69,113,117,97,108,34,44,34,97,114,103,115,34,58,123,34,97,34,58,123,34,64,112,97,116,104,34,58,34,115,
    116,97,116,101,34,125,44,34,98,34,58,34,99,97,110,99,101,108,108,101,100,34,125,125,93,125,125,44,34,106,117,105,82,111,
    119,115,34,58,116,114,117,101,44,34,99,104,105,108,100,114,101,110,34,58,91,34,111,112,101,110,95,103,111,34,93,125,44,
    123,34,105,100,34,58,34,111,112,101,110,95,103,111,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,66,117,116,116,
    111,110,34,44,34,118,97,114,105,97,110,116,34,58,34,98,111,114,100,101,114,108,101,115,115,34,44,34,99,104,105,108,100,
    34,58,34,111,112,101,110,95,108,105,110,101,34,44,34,97,99,116,105,111,110,34,58,123,34,101,118,101,110,116,34,58,123,
    34,110,97,109,101,34,58,34,95,103,111,34,44,34,99,111,110,116,101,120,116,34,58,123,34,116,111,34,58,123,34,64,112,97,
    116,104,34,58,34,116,111,95,110,105,103,104,116,34,125,125,125,125,125,44,123,34,105,100,34,58,34,111,112,101,110,95,
    108,105,110,101,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,82,111,119,34,44,34,97,108,105,103,110,34,58,34,99,
    101,110,116,101,114,34,44,34,99,104,105,108,100,114,101,110,34,58,91,34,111,112,101,110,95,119,104,97,116,34,44,34,111,
    112,101,110,95,115,105,103,110,34,93,125,44,123,34,105,100,34,58,34,111,112,101,110,95,119,104,97,116,34,44,34,99,111,
    109,112,111,110,101,110,116,34,58,34,67,111,108,117,109,110,34,44,34,119,101,105,103,104,116,34,58,49,44,34,99,104,105,
    108,100,114,101,110,34,58,91,34,111,112,101,110,95,100,97,121,34,44,34,111,112,101,110,95,119,104,101,110,34,44,34,111,
    112,101,110,95,116,105,116,108,101,34,44,34,99,97,110,99,101,108,108,101,100,34,44,34,111,118,101,114,34,93,125,44,123,
    34,105,100,34,58,34,111,112,101,110,95,115,105,103,110,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,73,99,111,
    110,34,44,34,110,97,109,101,34,58,34,97,114,114,111,119,70,111,114,119,97,114,100,34,44,34,106,117,105,84,111,110,101,
    34,58,34,113,117,105,101,116,34,125,44,123,34,105,100,34,58,34,111,112,101,110,95,100,97,121,34,44,34,99,111,109,112,
    111,110,101,110,116,34,58,34,84,101,120,116,34,44,34,106,117,105,86,101,114,98,97,116,105,109,34,58,116,114,117,101,44,
    34,116,101,120,116,34,58,123,34,64,99,97,108,108,34,58,34,102,111,114,109,97,116,83,116,114,105,110,103,34,44,34,97,114,
    103,115,34,58,123,34,118,97,108,117,101,34,58,34,36,123,106,117,105,67,104,111,111,115,101,40,105,102,58,32,102,114,111,
    109,95,98,101,102,111,114,101,44,32,116,104,101,110,58,32,39,83,116,105,108,108,32,114,117,110,110,105,110,103,44,32,
    117,110,116,105,108,32,39,44,32,101,108,115,101,58,32,106,117,105,67,104,111,111,115,101,40,105,102,58,32,106,117,105,
    69,113,117,97,108,40,97,58,32,110,101,97,114,44,32,98,58,32,39,116,111,110,105,103,104,116,39,41,44,32,116,104,101,110,
    58,32,39,84,111,110,105,103,104,116,44,32,39,44,32,101,108,115,101,58,32,106,117,105,67,104,111,111,115,101,40,105,102,
    58,32,106,117,105,69,113,117,97,108,40,97,58,32,110,101,97,114,44,32,98,58,32,39,116,111,100,97,121,39,41,44,32,116,104,
    101,110,58,32,39,84,111,100,97,121,44,32,39,44,32,101,108,115,101,58,32,106,117,105,67,104,111,111,115,101,40,105,102,
    58,32,106,117,105,69,113,117,97,108,40,97,58,32,110,101,97,114,44,32,98,58,32,39,116,111,109,111,114,114,111,119,39,41,
    44,32,116,104,101,110,58,32,39,84,111,109,111,114,114,111,119,44,32,39,44,32,101,108,115,101,58,32,39,39,41,41,41,41,
    125,36,123,106,117,105,67,104,111,111,115,101,40,105,102,58,32,102,114,111,109,95,98,101,102,111,114,101,44,32,116,104,
    101,110,58,32,102,111,114,109,97,116,68,97,116,101,40,118,97,108,117,101,58,32,101,110,100,95,97,116,44,32,102,111,114,
    109,97,116,58,32,39,72,72,58,109,109,39,41,44,32,101,108,115,101,58,32,102,111,114,109,97,116,68,97,116,101,40,118,97,
    108,117,101,58,32,110,105,103,104,116,95,100,97,121,44,32,102,111,114,109,97,116,58,32,39,69,32,100,32,77,77,77,39,41,
    41,125,34,125,125,125,44,123,34,105,100,34,58,34,111,112,101,110,95,119,104,101,110,34,44,34,99,111,109,112,111,110,101,
    110,116,34,58,34,84,101,120,116,34,44,34,106,117,105,86,101,114,98,97,116,105,109,34,58,116,114,117,101,44,34,116,101,
    120,116,34,58,123,34,64,99,97,108,108,34,58,34,102,111,114,109,97,116,83,116,114,105,110,103,34,44,34,97,114,103,115,34,
    58,123,34,118,97,108,117,101,34,58,34,36,123,106,117,105,67,104,111,111,115,101,40,105,102,58,32,114,101,113,117,105,
    114,101,100,40,118,97,108,117,101,58,32,112,111,115,105,116,105,111,110,95,110,97,109,101,41,44,32,116,104,101,110,58,
    32,39,39,44,32,101,108,115,101,58,32,39,112,111,115,105,116,105,111,110,32,39,41,125,36,123,106,117,105,75,110,111,119,
    110,40,118,97,108,117,101,58,32,112,111,115,105,116,105,111,110,95,110,97,109,101,44,32,111,116,104,101,114,119,105,115,
    101,58,32,102,111,114,109,97,116,78,117,109,98,101,114,40,118,97,108,117,101,58,32,112,111,115,105,116,105,111,110,95,
    110,117,109,98,101,114,41,41,125,44,32,36,123,102,111,114,109,97,116,68,97,116,101,40,118,97,108,117,101,58,32,115,116,
    97,114,116,95,97,116,44,32,102,111,114,109,97,116,58,32,39,72,72,58,109,109,39,41,125,32,116,111,32,36,123,102,111,114,
    109,97,116,68,97,116,101,40,118,97,108,117,101,58,32,101,110,100,95,97,116,44,32,102,111,114,109,97,116,58,32,39,72,72,
    58,109,109,39,41,125,34,125,125,125,44,123,34,105,100,34,58,34,111,112,101,110,95,116,105,116,108,101,34,44,34,99,111,
    109,112,111,110,101,110,116,34,58,34,84,101,120,116,34,44,34,106,117,105,86,101,114,98,97,116,105,109,34,58,116,114,117,
    101,44,34,106,117,105,84,111,110,101,34,58,34,113,117,105,101,116,34,44,34,116,101,120,116,34,58,123,34,64,99,97,108,
    108,34,58,34,102,111,114,109,97,116,83,116,114,105,110,103,34,44,34,97,114,103,115,34,58,123,34,118,97,108,117,101,34,
    58,34,36,123,106,117,105,75,110,111,119,110,40,118,97,108,117,101,58,32,101,118,101,110,116,95,116,105,116,108,101,44,
    32,111,116,104,101,114,119,105,115,101,58,32,39,40,110,111,32,110,97,109,101,41,39,41,125,36,123,106,117,105,67,104,111,
    111,115,101,40,105,102,58,32,106,117,105,69,113,117,97,108,40,97,58,32,115,116,97,116,101,44,32,98,58,32,39,99,97,110,
    99,101,108,108,101,100,39,41,44,32,116,104,101,110,58,32,39,32,40,99,97,110,99,101,108,108,101,100,41,39,44,32,101,108,
    115,101,58,32,39,39,41,125,34,125,125,125,44,123,34,105,100,34,58,34,99,97,110,99,101,108,108,101,100,34,44,34,99,111,
    109,112,111,110,101,110,116,34,58,34,67,111,108,117,109,110,34,44,34,106,117,105,83,104,111,119,110,34,58,123,34,64,99,
    97,108,108,34,58,34,106,117,105,69,113,117,97,108,34,44,34,97,114,103,115,34,58,123,34,97,34,58,123,34,64,112,97,116,
    104,34,58,34,115,116,97,116,101,34,125,44,34,98,34,58,34,99,97,110,99,101,108,108,101,100,34,125,125,44,34,99,104,105,
    108,100,114,101,110,34,58,91,34,99,97,110,99,101,108,108,101,100,95,108,105,110,101,34,93,125,44,123,34,105,100,34,58,
    34,99,97,110,99,101,108,108,101,100,95,108,105,110,101,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,82,111,119,
    34,44,34,97,108,105,103,110,34,58,34,115,116,97,114,116,34,44,34,99,104,105,108,100,114,101,110,34,58,91,34,99,97,110,
    99,101,108,108,101,100,95,115,105,103,110,34,44,34,99,97,110,99,101,108,108,101,100,95,119,111,114,100,115,34,93,125,44,
    123,34,105,100,34,58,34,99,97,110,99,101,108,108,101,100,95,115,105,103,110,34,44,34,99,111,109,112,111,110,101,110,116,
    34,58,34,73,99,111,110,34,44,34,110,97,109,101,34,58,34,119,97,114,110,105,110,103,34,44,34,106,117,105,84,111,110,101,
    34,58,34,119,97,114,110,105,110,103,34,125,44,123,34,105,100,34,58,34,99,97,110,99,101,108,108,101,100,95,119,111,114,
    100,115,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,84,101,120,116,34,44,34,119,101,105,103,104,116,34,58,49,
    44,34,116,101,120,116,34,58,34,84,104,105,115,32,101,118,101,110,116,32,105,115,32,99,97,110,99,101,108,108,101,100,46,
    34,125,44,123,34,105,100,34,58,34,111,118,101,114,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,67,111,108,117,
    109,110,34,44,34,106,117,105,83,104,111,119,110,34,58,123,34,64,112,97,116,104,34,58,34,111,118,101,114,108,97,112,34,
    125,44,34,99,104,105,108,100,114,101,110,34,58,91,34,111,118,101,114,95,108,105,110,101,34,93,125,44,123,34,105,100,34,
    58,34,111,118,101,114,95,108,105,110,101,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,82,111,119,34,44,34,97,
    108,105,103,110,34,58,34,115,116,97,114,116,34,44,34,99,104,105,108,100,114,101,110,34,58,91,34,111,118,101,114,95,115,
    105,103,110,34,44,34,111,118,101,114,95,119,111,114,100,115,34,93,125,44,123,34,105,100,34,58,34,111,118,101,114,95,115,
    105,103,110,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,73,99,111,110,34,44,34,110,97,109,101,34,58,34,119,97,
    114,110,105,110,103,34,44,34,106,117,105,84,111,110,101,34,58,34,119,97,114,110,105,110,103,34,125,44,123,34,105,100,34,
    58,34,111,118,101,114,95,119,111,114,100,115,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,84,101,120,116,34,44,
    34,106,117,105,86,101,114,98,97,116,105,109,34,58,116,114,117,101,44,34,119,101,105,103,104,116,34,58,49,44,34,116,101,
    120,116,34,58,123,34,64,99,97,108,108,34,58,34,106,117,105,67,104,111,111,115,101,34,44,34,97,114,103,115,34,58,123,34,
    105,102,34,58,123,34,64,99,97,108,108,34,58,34,114,101,113,117,105,114,101,100,34,44,34,97,114,103,115,34,58,123,34,118,
    97,108,117,101,34,58,123,34,64,112,97,116,104,34,58,34,111,118,101,114,108,97,112,95,116,105,116,108,101,34,125,125,125,
    44,34,116,104,101,110,34,58,123,34,64,99,97,108,108,34,58,34,102,111,114,109,97,116,83,116,114,105,110,103,34,44,34,97,
    114,103,115,34,58,123,34,118,97,108,117,101,34,58,34,79,118,101,114,108,97,112,115,32,36,123,111,118,101,114,108,97,112,
    95,116,105,116,108,101,125,44,32,36,123,106,117,105,67,104,111,111,115,101,40,105,102,58,32,106,117,105,65,116,77,111,
    115,116,40,97,58,32,111,118,101,114,108,97,112,95,115,116,97,114,116,95,97,116,44,32,98,58,32,115,116,97,114,116,95,97,
    116,41,44,32,116,104,101,110,58,32,39,117,110,116,105,108,32,39,44,32,101,108,115,101,58,32,39,102,114,111,109,32,39,41,
    125,36,123,102,111,114,109,97,116,68,97,116,101,40,118,97,108,117,101,58,32,106,117,105,67,104,111,111,115,101,40,105,
    102,58,32,106,117,105,65,116,77,111,115,116,40,97,58,32,111,118,101,114,108,97,112,95,115,116,97,114,116,95,97,116,44,
    32,98,58,32,115,116,97,114,116,95,97,116,41,44,32,116,104,101,110,58,32,111,118,101,114,108,97,112,95,101,110,100,95,97,
    116,44,32,101,108,115,101,58,32,111,118,101,114,108,97,112,95,115,116,97,114,116,95,97,116,41,44,32,102,111,114,109,97,
    116,58,32,39,72,72,58,109,109,39,41,125,46,34,125,125,44,34,101,108,115,101,34,58,34,84,104,105,115,32,115,104,105,102,
    116,32,111,118,101,114,108,97,112,115,32,97,110,111,116,104,101,114,32,111,110,101,32,111,102,32,121,111,117,114,115,46,
    34,125,125,125,44,123,34,105,100,34,58,34,103,111,110,101,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,67,111,
    108,117,109,110,34,44,34,106,117,105,83,104,111,119,110,34,58,123,34,64,99,97,108,108,34,58,34,106,117,105,69,113,117,
    97,108,34,44,34,97,114,103,115,34,58,123,34,97,34,58,123,34,64,112,97,116,104,34,58,34,115,116,97,116,101,34,125,44,34,
    98,34,58,34,103,111,110,101,34,125,125,44,34,99,104,105,108,100,114,101,110,34,58,91,34,103,111,110,101,95,100,97,121,
    34,44,34,103,111,110,101,95,119,104,101,110,34,44,34,103,111,110,101,95,110,111,116,101,34,93,125,44,123,34,105,100,34,
    58,34,103,111,110,101,95,100,97,121,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,84,101,120,116,34,44,34,106,
    117,105,86,101,114,98,97,116,105,109,34,58,116,114,117,101,44,34,116,101,120,116,34,58,123,34,64,99,97,108,108,34,58,34,
    102,111,114,109,97,116,83,116,114,105,110,103,34,44,34,97,114,103,115,34,58,123,34,118,97,108,117,101,34,58,34,36,123,
    106,117,105,67,104,111,111,115,101,40,105,102,58,32,102,114,111,109,95,98,101,102,111,114,101,44,32,116,104,101,110,58,
    32,39,83,116,105,108,108,32,114,117,110,110,105,110,103,44,32,117,110,116,105,108,32,39,44,32,101,108,115,101,58,32,106,
    117,105,67,104,111,111,115,101,40,105,102,58,32,106,117,105,69,113,117,97,108,40,97,58,32,110,101,97,114,44,32,98,58,32,
    39,116,111,110,105,103,104,116,39,41,44,32,116,104,101,110,58,32,39,84,111,110,105,103,104,116,44,32,39,44,32,101,108,
    115,101,58,32,106,117,105,67,104,111,111,115,101,40,105,102,58,32,106,117,105,69,113,117,97,108,40,97,58,32,110,101,97,
    114,44,32,98,58,32,39,116,111,100,97,121,39,41,44,32,116,104,101,110,58,32,39,84,111,100,97,121,44,32,39,44,32,101,108,
    115,101,58,32,106,117,105,67,104,111,111,115,101,40,105,102,58,32,106,117,105,69,113,117,97,108,40,97,58,32,110,101,97,
    114,44,32,98,58,32,39,116,111,109,111,114,114,111,119,39,41,44,32,116,104,101,110,58,32,39,84,111,109,111,114,114,111,
    119,44,32,39,44,32,101,108,115,101,58,32,39,39,41,41,41,41,125,36,123,106,117,105,67,104,111,111,115,101,40,105,102,58,
    32,102,114,111,109,95,98,101,102,111,114,101,44,32,116,104,101,110,58,32,102,111,114,109,97,116,68,97,116,101,40,118,97,
    108,117,101,58,32,101,110,100,95,97,116,44,32,102,111,114,109,97,116,58,32,39,72,72,58,109,109,39,41,44,32,101,108,115,
    101,58,32,106,117,105,75,110,111,119,110,40,118,97,108,117,101,58,32,102,111,114,109,97,116,68,97,116,101,40,118,97,108,
    117,101,58,32,110,105,103,104,116,95,100,97,121,44,32,102,111,114,109,97,116,58,32,39,69,32,100,32,77,77,77,39,41,44,32,
    111,116,104,101,114,119,105,115,101,58,32,39,40,110,111,32,100,97,116,101,41,39,41,41,125,34,125,125,125,44,123,34,105,
    100,34,58,34,103,111,110,101,95,119,104,101,110,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,84,101,120,116,34,
    44,34,106,117,105,86,101,114,98,97,116,105,109,34,58,116,114,117,101,44,34,116,101,120,116,34,58,123,34,64,99,97,108,
    108,34,58,34,102,111,114,109,97,116,83,116,114,105,110,103,34,44,34,97,114,103,115,34,58,123,34,118,97,108,117,101,34,
    58,34,36,123,106,117,105,67,104,111,111,115,101,40,105,102,58,32,114,101,113,117,105,114,101,100,40,118,97,108,117,101,
    58,32,112,111,115,105,116,105,111,110,95,110,97,109,101,41,44,32,116,104,101,110,58,32,39,39,44,32,101,108,115,101,58,
    32,39,112,111,115,105,116,105,111,110,32,39,41,125,36,123,106,117,105,75,110,111,119,110,40,118,97,108,117,101,58,32,
    112,111,115,105,116,105,111,110,95,110,97,109,101,44,32,111,116,104,101,114,119,105,115,101,58,32,102,111,114,109,97,
    116,78,117,109,98,101,114,40,118,97,108,117,101,58,32,112,111,115,105,116,105,111,110,95,110,117,109,98,101,114,41,41,
    125,44,32,36,123,106,117,105,75,110,111,119,110,40,118,97,108,117,101,58,32,102,111,114,109,97,116,68,97,116,101,40,118,
    97,108,117,101,58,32,115,116,97,114,116,95,97,116,44,32,102,111,114,109,97,116,58,32,39,72,72,58,109,109,39,41,44,32,
    111,116,104,101,114,119,105,115,101,58,32,39,110,111,32,116,105,109,101,115,39,41,125,36,123,106,117,105,67,104,111,111,
    115,101,40,105,102,58,32,114,101,113,117,105,114,101,100,40,118,97,108,117,101,58,32,101,110,100,95,97,116,41,44,32,116,
    104,101,110,58,32,39,32,116,111,32,39,44,32,101,108,115,101,58,32,39,39,41,125,36,123,102,111,114,109,97,116,68,97,116,
    101,40,118,97,108,117,101,58,32,101,110,100,95,97,116,44,32,102,111,114,109,97,116,58,32,39,72,72,58,109,109,39,41,125,
    34,125,125,125,44,123,34,105,100,34,58,34,103,111,110,101,95,110,111,116,101,34,44,34,99,111,109,112,111,110,101,110,
    116,34,58,34,82,111,119,34,44,34,97,108,105,103,110,34,58,34,115,116,97,114,116,34,44,34,99,104,105,108,100,114,101,110,
    34,58,91,34,103,111,110,101,95,110,111,116,101,95,115,105,103,110,34,44,34,103,111,110,101,95,110,111,116,101,95,119,
    111,114,100,115,34,93,125,44,123,34,105,100,34,58,34,103,111,110,101,95,110,111,116,101,95,115,105,103,110,34,44,34,99,
    111,109,112,111,110,101,110,116,34,58,34,73,99,111,110,34,44,34,110,97,109,101,34,58,34,119,97,114,110,105,110,103,34,
    44,34,106,117,105,84,111,110,101,34,58,34,119,97,114,110,105,110,103,34,125,44,123,34,105,100,34,58,34,103,111,110,101,
    95,110,111,116,101,95,119,111,114,100,115,34,44,34,99,111,109,112,111,110,101,110,116,34,58,34,84,101,120,116,34,44,34,
    119,101,105,103,104,116,34,58,49,44,34,116,101,120,116,34,58,34,84,104,105,115,32,101,118,101,110,116,32,105,115,32,110,
    111,32,108,111,110,103,101,114,32,105,110,32,116,104,101,32,99,97,108,101,110,100,97,114,46,32,65,115,107,32,119,104,
    111,32,112,108,97,110,115,32,116,104,101,32,115,104,105,102,116,115,46,34,125,93,125,0,
};
static const face_source face_block_next_shift_sources[] = {
    {.name = "shifts", .look = &club_look_shifts_mine},
};

static const char face_block_waits_document[] =
    "{\"surfaceId\":\"waits\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":"
    "{\"extensions\":{\"simple_screen\":{\"title\":\"Waits for you\",\"icon\":\"warning\",\"sources\":{\"waits\":{\"read\":\""
    "club.waits\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/waits/r"
    "ows\",\"componentId\":\"card\"}},{\"id\":\"card\",\"component\":\"Card\",\"juiTone\":\"warning\",\"child\":\"list\"},{\""
    "id\":\"list\",\"component\":\"Column\",\"juiRows\":true,\"children\":[\"posts_list\",\"articles_list\"]},{\"id\":\"posts"
    "_list\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiGreater\",\"args\":{\"a\":{\"@path\":\"posts_count\"},\"b"
    "\":0}},\"children\":[\"posts_row\"]},{\"id\":\"posts_row\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\""
    ":\"posts_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_posts\"}}}}},{\"id\":\"posts"
    "_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"posts_words\",\"posts_go\"]},{\"id\":\"posts_words\","
    "\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${fo"
    "rmatNumber(value: posts_count, grouping: false)} ${pluralize(value: posts_count, one: 'post is', other: 'posts are')} wa"
    "iting\"}}},{\"id\":\"posts_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"articl"
    "es_list\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiGreater\",\"args\":{\"a\":{\"@path\":\"articles_count\"}"
    ",\"b\":0}},\"children\":[\"articles_row\"]},{\"id\":\"articles_row\",\"component\":\"Button\",\"variant\":\"borderless\""
    ",\"child\":\"articles_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_articles\"}}}}}"
    ",{\"id\":\"articles_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"articles_words\",\"articles_go\"]}"
    ",{\"id\":\"articles_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@call\":\"formatString"
    "\",\"args\":{\"value\":\"${juiChoose(if: articles_more, then: 'More than ', else: '')}${formatNumber(value: articles_cou"
    "nt)} ${pluralize(value: articles_count, one: 'article', other: 'articles')} to read\"}}},{\"id\":\"articles_go\",\"compo"
    "nent\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"}]}";
static const face_given face_block_waits_articles_given[] = {{.argument = "to_read", .fixed = "1"}};
static const face_source face_block_waits_sources[] = {
    {.name = "articles", .look = &club_look_knowhow_list, .given = face_block_waits_articles_given, .given_count = 1},
    {.name = "posts", .look = &club_look_posting_waiting_count, .extra = true},
};

static const char face_block_categories_document[] =
    "{\"surfaceId\":\"categories\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"The menu\",\"icon\":\"info\",\"sources\":{\"groups\":{\"read\":\"po"
    "s.list_categories\"}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"groups\"]},{"
    "\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/groups/none\",\"componentId\":\"calm_words\"}},{\"id"
    "\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"groups\",\"compon"
    "ent\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/groups/rows\",\"componentId\":\"group\"}},{\"id\":\"group\","
    "\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"group_line\",\"action\":{\"event\":{\"name\":\"_go\",\"c"
    "ontext\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"group_line\",\"component\":\"Row\",\"align\":\"center\",\"children\""
    ":[\"group_name\",\"group_end\",\"group_go\"]},{\"id\":\"group_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"weigh"
    "t\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"group_end\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"qui"
    "et\",\"text\":{\"@path\":\"end_words\"}},{\"id\":\"group_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone"
    "\":\"quiet\"}]}";
static const char *const face_block_categories_groups_also[] = {"id"};
static const face_source face_block_categories_sources[] = {
    {.name = "groups", .look = &club_look_pos_list_categories, .also = face_block_categories_groups_also, .also_count = 1},
};

static const char face_block_products_document[] =
    "{\"surfaceId\":\"products\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"One group of the menu\",\"icon\":\"info\",\"sources\":{\"group\":{\"r"
    "ead\":\"pos.list_categories\",\"args\":{\"group\":{\"param\":\"thing\"}},\"rows\":1},\"drinks\":{\"read\":\"pos.list_pro"
    "ducts\",\"args\":{\"category\":{\"param\":\"thing\"}}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"c"
    "hildren\":[\"lost\",\"group\",\"calm\",\"drinks\"]},{\"id\":\"lost\",\"component\":\"Column\",\"children\":{\"path\":\"/"
    "group/none\",\"componentId\":\"lost_words\"}},{\"id\":\"lost_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text"
    "\":{\"@path\":\"text\"}},{\"id\":\"group\",\"component\":\"Column\",\"children\":{\"path\":\"/group/rows\",\"componentId"
    "\":\"group_notes\"}},{\"id\":\"group_notes\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":"
    "\"group_note\"}},{\"id\":\"group_note\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@p"
    "ath\":\"words\"}},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/drinks/none\",\"componentId\":\"ca"
    "lm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":"
    "\"drinks\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/drinks/rows\",\"componentId\":\"drink\"}}"
    ",{\"id\":\"drink\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"drink_line\",\"action\":{\"event\":{"
    "\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"drink_line\",\"component\":\"Row\",\"align\":\"c"
    "enter\",\"children\":[\"drink_name\",\"drink_end\",\"drink_go\"]},{\"id\":\"drink_name\",\"component\":\"Text\",\"juiVer"
    "batim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"drink_end\",\"component\":\"Text\",\"juiVerbatim\":tr"
    "ue,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"end_words\"}},{\"id\":\"drink_go\",\"component\":\"Icon\",\"name\":\"arro"
    "wForward\",\"juiTone\":\"quiet\"}]}";
static const char *const face_block_products_drinks_also[] = {"id"};
static const face_source face_block_products_sources[] = {
    {.name = "group", .look = &club_look_pos_list_categories},
    {.name = "drinks", .look = &club_look_pos_list_products, .also = face_block_products_drinks_also, .also_count = 1},
};

static const char face_block_product_document[] =
    "{\"surfaceId\":\"product\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"One drink\",\"icon\":\"info\",\"sources\":{\"drink\":{\"read\":\"pos."
    "product\",\"args\":{\"product\":{\"param\":\"thing\"}},\"rows\":1},\"recipe\":{\"read\":\"recipes.get\",\"args\":{\"prod"
    "uct\":{\"param\":\"thing\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"l"
    "ost\",\"drink\",\"bare\",\"recipe\"]},{\"id\":\"lost\",\"component\":\"Column\",\"children\":{\"path\":\"/drink/none\","
    "\"componentId\":\"lost_words\"}},{\"id\":\"lost_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":"
    "\"text\"}},{\"id\":\"drink\",\"component\":\"Column\",\"children\":{\"path\":\"/drink/rows\",\"componentId\":\"drink_all"
    "\"}},{\"id\":\"drink_all\",\"component\":\"Column\",\"children\":[\"drink_price\",\"notes\"]},{\"id\":\"drink_price\",\""
    "component\":\"Text\",\"juiVerbatim\":true,\"juiSize\":\"title\",\"text\":{\"@path\":\"price\"}},{\"id\":\"notes\",\"comp"
    "onent\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"note\"}},{\"id\":\"note\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"words\"}},{\"id\":\"bare\",\"component\":\"Column\",\"c"
    "hildren\":{\"path\":\"/recipe/none\",\"componentId\":\"bare_words\"}},{\"id\":\"bare_words\",\"component\":\"Text\",\"ju"
    "iVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id\":\"recipe\",\"component\":\"Column\",\"children\":{\"path\":\"/re"
    "cipe/rows\",\"componentId\":\"recipe_card\"}},{\"id\":\"recipe_card\",\"component\":\"Card\",\"child\":\"recipe_box\"},{"
    "\"id\":\"recipe_box\",\"component\":\"Column\",\"children\":[\"recipe_head\",\"recipe_rows\",\"recipe_notes\"]},{\"id\":"
    "\"recipe_head\",\"component\":\"Text\",\"text\":\"### Recipe\"},{\"id\":\"recipe_rows\",\"component\":\"Column\",\"juiRo"
    "ws\":true,\"children\":[\"parts\",\"plain\"]},{\"id\":\"recipe_notes\",\"component\":\"Column\",\"children\":{\"path\":"
    "\"notes\",\"componentId\":\"recipe_note\"}},{\"id\":\"recipe_note\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTon"
    "e\":\"quiet\",\"text\":{\"@path\":\"words\"}},{\"id\":\"parts\",\"component\":\"Column\",\"juiRows\":true,\"children\":{"
    "\"path\":\"parts\",\"componentId\":\"part\"}},{\"id\":\"part\",\"component\":\"Button\",\"variant\":\"borderless\",\"chi"
    "ld\":\"part_line\",\"@accessibility\":{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${name}, ${amount}\"}"
    "}},\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"part_line\",\"componen"
    "t\":\"Row\",\"align\":\"center\",\"children\":[\"part_name\",\"part_amount\",\"part_go\"]},{\"id\":\"part_name\",\"compo"
    "nent\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"part_amount\",\"component\":"
    "\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"part_go\",\"component\":\"Icon\",\"name\":\"arr"
    "owForward\",\"juiTone\":\"quiet\"},{\"id\":\"plain\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\""
    "plain\",\"componentId\":\"plain_line\"}},{\"id\":\"plain_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":"
    "[\"plain_name\",\"plain_amount\"]},{\"id\":\"plain_name\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"tex"
    "t\":{\"@path\":\"name\"}},{\"id\":\"plain_amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amo"
    "unt\"}}]}";
static const char *const face_block_product_recipe_also[] = {"id", "parts/id", "plain/id"};
static const face_source face_block_product_sources[] = {
    {.name = "drink", .look = &club_look_pos_product},
    {.name = "recipe", .look = &club_look_recipes_get, .also = face_block_product_recipe_also, .also_count = 3},
};

static const char face_block_till_changes_document[] =
    "{\"surfaceId\":\"till_changes\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"meta"
    "data\":{\"extensions\":{\"simple_screen\":{\"title\":\"Waiting for the till\",\"icon\":\"refresh\",\"sources\":{\"groups"
    "\":{\"read\":\"pos.waiting_groups\"},\"changes\":{\"read\":\"pos.check_changes\"}}}}},\"components\":[{\"id\":\"root\","
    "\"component\":\"Column\",\"juiRows\":true,\"children\":[\"groups\",\"changes\"]},{\"id\":\"groups\",\"component\":\"Colu"
    "mn\",\"juiRows\":true,\"children\":{\"path\":\"/groups/rows\",\"componentId\":\"group\"}},{\"id\":\"group\",\"component"
    "\":\"Button\",\"variant\":\"borderless\",\"child\":\"group_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{"
    "\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"group_line\",\"component\":\"Row\",\"children\":[\"group_all\"]},{\"id\":\"gro"
    "up_all\",\"component\":\"Column\",\"weight\":1,\"children\":[\"group_name\",\"group_end\"]},{\"id\":\"group_name\",\"com"
    "ponent\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"group_end\",\"component\":\"Text\",\"jui"
    "Verbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"end_words\"}},{\"id\":\"changes\",\"component\":\"Column\","
    "\"juiRows\":true,\"children\":{\"path\":\"/changes/rows\",\"componentId\":\"change\"}},{\"id\":\"change\",\"component\":"
    "\"Button\",\"variant\":\"borderless\",\"child\":\"change_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"t"
    "o\":{\"@path\":\"open\"}}}}},{\"id\":\"change_line\",\"component\":\"Row\",\"children\":[\"change_all\"]},{\"id\":\"chan"
    "ge_all\",\"component\":\"Column\",\"weight\":1,\"children\":[\"change_name\",\"change_end\"]},{\"id\":\"change_name\",\""
    "component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"change_end\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"end_words\"}}]}";
static const char *const face_block_till_changes_groups_also[] = {"id"};
static const char *const face_block_till_changes_changes_also[] = {"id"};
static const face_source face_block_till_changes_sources[] = {
    {.name = "groups", .look = &club_look_pos_waiting_groups, .also = face_block_till_changes_groups_also, .also_count = 1},
    {.name = "changes", .look = &club_look_pos_check_changes, .also = face_block_till_changes_changes_also, .also_count = 1},
};

static const char face_block_articles_document[] =
    "{\"surfaceId\":\"articles\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata"
    "\":{\"extensions\":{\"simple_screen\":{\"title\":\"Articles\",\"icon\":\"help\",\"sources\":{\"articles\":{\"read\":\"kn"
    "owhow.list\",\"args\":{\"to_read\":2}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"cal"
    "m\",\"articles\"]},{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/articles/none\",\"componentId\":"
    "\"calm_words\"}},{\"id\":\"calm_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},{\"id"
    "\":\"articles\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/articles/rows\",\"componentId\":\"ar"
    "ticle\"}},{\"id\":\"article\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"article_line\",\"action\":"
    "{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}}},{\"id\":\"article_line\",\"component\":\"Row\""
    ",\"align\":\"center\",\"children\":[\"article_words\",\"article_go\"]},{\"id\":\"article_words\",\"component\":\"Column"
    "\",\"weight\":1,\"children\":[\"article_title\",\"article_sub\"]},{\"id\":\"article_title\",\"component\":\"Text\",\"jui"
    "Verbatim\":true,\"text\":{\"@path\":\"title\"}},{\"id\":\"article_sub\",\"component\":\"Text\",\"juiVerbatim\":true,\"ju"
    "iTone\":\"quiet\",\"text\":{\"@path\":\"line_words\"}},{\"id\":\"article_go\",\"component\":\"Icon\",\"name\":\"arrowFor"
    "ward\",\"juiTone\":\"quiet\"}]}";
static const char *const face_block_articles_articles_also[] = {"id"};
static const face_source face_block_articles_sources[] = {
    {.name = "articles", .look = &club_look_knowhow_list, .also = face_block_articles_articles_also, .also_count = 1},
};

static const char face_block_must_read_document[] =
    "{\"surfaceId\":\"must_read\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadat"
    "a\":{\"extensions\":{\"simple_screen\":{\"title\":\"Please read\",\"icon\":\"warning\",\"sources\":{\"reading\":{\"read"
    "\":\"club.reading\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/"
    "reading/rows\",\"componentId\":\"reading_all\"}},{\"id\":\"reading_all\",\"component\":\"Column\",\"children\":[\"headli"
    "ne\",\"card\"]},{\"id\":\"headline\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiSize\":\"title\",\"text\":{\"@path"
    "\":\"headline\"}},{\"id\":\"card\",\"component\":\"Card\",\"juiTone\":\"warning\",\"child\":\"card_in\"},{\"id\":\"card_"
    "in\",\"component\":\"Column\",\"children\":[\"card_head\",\"unread\",\"foot\"]},{\"id\":\"card_head\",\"component\":\"Te"
    "xt\",\"juiTone\":\"warning\",\"text\":\"### Please read\"},{\"id\":\"unread\",\"component\":\"Column\",\"juiRows\":true,"
    "\"children\":{\"path\":\"rows\",\"componentId\":\"article\"}},{\"id\":\"article\",\"component\":\"Button\",\"variant\":"
    "\"borderless\",\"child\":\"article_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open"
    "\"}}}}},{\"id\":\"article_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"article_words\",\"article_go"
    "\"]},{\"id\":\"article_words\",\"component\":\"Column\",\"weight\":1,\"children\":[\"article_title\",\"article_sub\"]},{"
    "\"id\":\"article_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"title\"}},"
    "{\"id\":\"article_sub\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"line_wor"
    "ds\"}},{\"id\":\"article_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"foot\","
    "\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"An article stays here until you have said that you read it.\"}"
    "]}";
static const char face_block_must_read_pressed[] =
    "{\"surfaceId\":\"must_read\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadat"
    "a\":{\"extensions\":{\"simple_screen\":{\"title\":\"Please read\",\"icon\":\"warning\",\"sources\":{\"reading\":{\"read"
    "\":\"club.reading\",\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/"
    "reading/rows\",\"componentId\":\"reading_all\"}},{\"id\":\"reading_all\",\"component\":\"Column\",\"children\":[\"headli"
    "ne\",\"card\"]},{\"id\":\"headline\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiSize\":\"title\",\"text\":{\"@path"
    "\":\"headline\"}},{\"id\":\"card\",\"component\":\"Card\",\"juiTone\":\"warning\",\"child\":\"card_in\"},{\"id\":\"card_"
    "in\",\"component\":\"Column\",\"children\":[\"card_head\",\"unread\",\"foot\"]},{\"id\":\"card_head\",\"component\":\"Te"
    "xt\",\"juiTone\":\"warning\",\"text\":\"### Please read\"},{\"id\":\"unread\",\"component\":\"Column\",\"juiRows\":true,"
    "\"children\":{\"path\":\"rows\",\"componentId\":\"article\"}},{\"id\":\"article\",\"component\":\"Button\",\"variant\":"
    "\"borderless\",\"child\":\"article_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open"
    "\"}}}}},{\"id\":\"article_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"article_words\",\"article_go"
    "\"]},{\"id\":\"article_words\",\"component\":\"Column\",\"weight\":1,\"children\":[\"article_title\",\"article_sub\"]},{"
    "\"id\":\"article_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{\"@path\":\"title\"}},"
    "{\"id\":\"article_sub\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"line_wor"
    "ds\"}},{\"id\":\"article_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"},{\"id\":\"foot\","
    "\"component\":\"Text\",\"variant\":\"caption\",\"text\":\"An article stays here until you press \\\"I have read this\\\""
    ".\"}]}";
static const face_given face_block_must_read_unread_given[] = {{.argument = "to_read", .fixed = "1"}};
static const char *const face_block_must_read_unread_also[] = {"id"};
static const face_source face_block_must_read_sources[] = {
    {.name = "unread", .look = &club_look_knowhow_list, .given = face_block_must_read_unread_given, .given_count = 1,
     .also = face_block_must_read_unread_also, .also_count = 1},
};

const screenblock_drawn face_blocks_5[FACE_BLOCKS_5] = {
    {.name = "next_shift", .document = face_block_next_shift_document, .sources = face_block_next_shift_sources, .number = 9, .source_count = 1},
    {.name = "waits", .document = face_block_waits_document, .sources = face_block_waits_sources, .join = face_join_waits, .joined = &waits_table,
     .number = 10, .source_count = 2},
    {.name = "categories", .document = face_block_categories_document, .sources = face_block_categories_sources, .number = 21, .source_count = 1},
    {.name = "products", .document = face_block_products_document, .sources = face_block_products_sources, .number = 22, .source_count = 2},
    {.name = "product", .document = face_block_product_document, .sources = face_block_product_sources, .number = 23, .source_count = 2},
    {.name = "till_changes", .document = face_block_till_changes_document, .sources = face_block_till_changes_sources, .number = 24, .source_count = 2},
    {.name = "articles", .document = face_block_articles_document, .sources = face_block_articles_sources, .number = 25, .source_count = 1},
    {.name = "must_read", .document = face_block_must_read_document, .pressed = face_block_must_read_pressed, .sources = face_block_must_read_sources,
     .join = face_join_reading, .joined = &reading_table, .number = 26, .source_count = 1},
};
