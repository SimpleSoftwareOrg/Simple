/* Kept by hand (generator removed on 31 December 2026, last in 63113b7d2). */
#include "lib/ds/shread/tests/shread_golden.h"

const shread_golden_file shread_golden_files[] = {
    {"+plus", TREEROWS_PLAIN,
     "plus\n"},
    {"-x", TREEROWS_PLAIN,
     "dash\n"},
    {".config/set", TREEROWS_PLAIN,
     "set\n"},
    {".profile", TREEROWS_PLAIN,
     "hidden\n"},
    {"Read.md", TREEROWS_PLAIN,
     "# Read\n\nSome words here.\n"},
    {"a.txt", TREEROWS_PLAIN,
     "one\ntwo\nthree\n"},
    {"again", TREEROWS_LINK,
     "a.txt"},
    {"bin/run.sh", TREEROWS_EXECUTABLE,
     "#!/bin/sh\necho run\n"},
    {"blank", TREEROWS_PLAIN,
     "\n\nfirst\n\n  second\n\n"},
    {"bytes", TREEROWS_PLAIN,
     "a\001b \200 \240 c\205d\te\013f\014g\015h\n"},
    {"empty", TREEROWS_PLAIN,
     ""},
    {"lib-a/one.c", TREEROWS_PLAIN,
     "int one;\n"},
    {"lib.c", TREEROWS_PLAIN,
     "int lib;\n"},
    {"lib/.hidden/file", TREEROWS_PLAIN,
     "x\n"},
    {"lib/deep/er/last.h", TREEROWS_PLAIN,
     "#define LAST 1\n"},
    {"lib/deep/two.c", TREEROWS_PLAIN,
     "int two;\nint three;\n"},
    {"lib/one.c", TREEROWS_PLAIN,
     "int one;\n"},
    {"lib/way", TREEROWS_LINK,
     "deep/er"},
    {"lines", TREEROWS_PLAIN,
     "line 1\nline 2\nline 3\nline 4\nline 5\nline 6\nline 7\nline 8\nline 9\nline 10\nline 11\nline 12\nline 13\nline 14\nline 15\nline 16\nline 17\nline 1"
     "8\nline 19\nline 20\nline 21\nline 22\nline 23\nline 24\nline 25\n"},
    {"lost", TREEROWS_LINK,
     "nowhere"},
    {"name with space", TREEROWS_PLAIN,
     "space\n"},
    {"no_end", TREEROWS_PLAIN,
     "first\nlast without end"},
    {"way", TREEROWS_LINK,
     "lib/deep"},
    {"wide", TREEROWS_PLAIN,
     "0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcd"
     "e\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789a"
     "bcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n01234567"
     "89abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n01234"
     "56789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n01"
     "23456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde"
     "\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789abcde\n0123456789ab"
     "cde\n0123456789abcde\n0123456789abcde\n"},
};

const size_t shread_golden_file_count = sizeof shread_golden_files / sizeof shread_golden_files[0];
