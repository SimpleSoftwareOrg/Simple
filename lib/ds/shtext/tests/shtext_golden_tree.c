/* Kept by hand (generator removed on 31 December 2026, last in 63113b7d2). */
#include "lib/ds/shtext/tests/shtext_golden.h"

const shtext_golden_file shtext_golden_files[] = {
    {"abc",
     "a\nb\nc\n"},
    {"code.c",
     "#include <x.h>\n\nint one(void) {\n    return 1;\n}\n\nint two(void) {\n    return 2;\n}\n"},
    {"empty",
     ""},
    {"letters",
     "Abc def\nXYZ-12\n\tin\n"},
    {"lib/one.txt",
     "red\ngreen\nblue\n"},
    {"lib/two.txt",
     "red\nblack\n"},
    {"no_end",
     "first\nlast"},
    {"numbers",
     "10\n9\n-3\n2.5\n2.45\n\n007\n 8\n+4\nx\n-0\n.5\n10 a\n"},
    {"rows",
     "b:2:x\na:10:y\nc::z\na:2:x\nno\n"},
    {"sizes",
     "1K\n1023\n2M\n1.5K\n3G\n0\n-1K\n12k\n500\n"},
    {"table",
     "pear  3 red\napple 12 green\nfig 3 blue\n  lime 1 green\n"},
    {"ten",
     "1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n"},
    {"twice",
     "a\na\nb\na\nc\nc\nc\nB\n"},
    {"words",
     "\320\266a\320\266\n\320\277\320\273\320\276\320\264 one\n"},
};

const size_t shtext_golden_file_count = sizeof shtext_golden_files / sizeof shtext_golden_files[0];
