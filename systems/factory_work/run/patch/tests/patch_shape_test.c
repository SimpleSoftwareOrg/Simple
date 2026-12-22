#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/patch/patch.h"

typedef struct refused_shape {
    const char *text;
    uint8_t verdict;
    uint8_t reserved[7];
} refused_shape;

typedef struct good_shape {
    const char *text;
    const char *rows;
} good_shape;

static const refused_shape refused[] = {
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/.github/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/.github/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\t2026-01-01\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ \"b/x\"\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- /dev/null\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nsimilarity index 100%\nrename from x\nrename to .github/x\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\ncopy from x\ncopy to .github/x\n", PATCH_MALFORMED, {0}},
    {"From agent\n\ndiff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n\n"
     "diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n"
     "trailing text\n", PATCH_MALFORMED, {0}},
    {"--- a/.github/x\n+++ b/.github/x\n@@ -1 +1 @@\n-old\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n"
     "--- a/.github/x\n+++ b/.github/x\n@@ -1 +1 @@\n-old\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n\\ x\n"
     "--- a/.github/x\n+++ b/.github/x\n@@ -1 +1 @@\n-old\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n"
     "new mode 120000\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n"
     "rename to .github/x\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n"
     "GIT binary patch\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n"
     "\\ No newline at end of file\n\\ No newline at end of file\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n+more\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1,3 @@\n-old\n+new\n"
     "diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1,18446744073709551617 +1,18446744073709551617 @@\n-old\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1,4294967297 +1,4294967297 @@\n"
     "-old\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1,-1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@@ -1 -1 +1 @@@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nold mode 100644\nnew mode 120000\n", PATCH_LINK, {0}},
    {"diff --git a/x b/x\nold mode 100644\nnew mode 100755\nnew mode 120000\n", PATCH_LINK, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 160000\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_SUBMODULE, {0}},
    {"diff --git a/x b/x\nnew file mode 0100644\n", PATCH_BAD_MODE, {0}},
    {"diff --git a/x b/x\nnew file mode 100644 120000\n", PATCH_BAD_MODE, {0}},
    {"diff --git a/x b/x\nnew file mode 104755\n", PATCH_BAD_MODE, {0}},
    {"diff --git a/x b/x\nnew file mode 100644\r\n", PATCH_BAD_MODE, {0}},
    {"diff --git \"a/\\056github/x\" \"b/\\056github/x\"\n", PATCH_ODD_PATH, {0}},
    {"diff --git a/n b/n b/n b/n\n", PATCH_ODD_PATH, {0}},
    {"diff --git a/x\r b/x\r\n", PATCH_ODD_PATH, {0}},
    {"diff --git a/x\tn b/x\tn\n", PATCH_ODD_PATH, {0}},
    {"diff --git a/a/../.github/x b/a/../.github/x\n", PATCH_ODD_PATH, {0}},
    {"diff --git a//x b//x\n", PATCH_ODD_PATH, {0}},
    {"diff --git a b\nnew file mode 100644\n", PATCH_MALFORMED, {0}},
    {"diff --git c/x b/x\nnew file mode 100644\n", PATCH_MALFORMED, {0}},
    {"diff --git a-x b/x\nnew file mode 100644\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x-b/x\nnew file mode 100644\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x c/x\nnew file mode 100644\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b-x\nnew file mode 100644\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex ..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111. 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111.2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111.. 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 111111g..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..222222G 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..222222/ 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 111111:..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 111111`..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..222222@ 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\ntext\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nnew file mode 100644\ntext\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n@@ -1 +1 @@\n-old\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\ntext\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- b/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a-x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/xy\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ a/x\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/y\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ /dev/null\n@@ -1 +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nnew file mode 100644\n--- a/x\n+++ b/x\n@@ -0,0 +1 @@\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\ndeleted file mode 100644\n--- a/x\n+++ b/x\n@@ -1 +0,0 @@\n-old\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -x +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 -1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 -@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 + @@\n-old\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +\n-old\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +x @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@x\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1, +1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ +1 -1 @@\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -99999999999999999999 +1 @@\n-old\n"
     "+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n@@ -x +5 @@\n"
     "-old\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n@@ -5 +5 @@\n"
     "-old\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\nold\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n-old\n+new\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1,2 +1 @@\n+new\n+new\n-old\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -0,0 +1 @@\n same\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +0,0 @@\n same\n",
     PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nnew file mode 100644\ndeleted file mode 100644\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nnew file mode 100644\nold mode 100644\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nnew file mode 100644\nnew mode 100755\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\ndeleted file mode 100644\nold mode 100644\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\ndeleted file mode 100644\nnew mode 100755\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nold mode 100644\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nnew mode 100755\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\nBinary files a/x and b/x differ\n", PATCH_BINARY, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\nGIT binary patch\nliteral 0\n", PATCH_BINARY, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\ntext\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -x +1 @@\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nnew file mode 100644\n--- a/x\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nnew file mode 100644\n--- /dev/null\ntext\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nnew file mode 100644\nold mode 100644\nnew mode 100755\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\ndeleted file mode 100644\nold mode 100644\nnew mode 100755\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1 +1,3 @@\n old\n+new\n\\ No newline at end of file\n+more\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1 +1,3 @@\n old\n+new\n\\ a word that is no mark\n+more\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1,2 +1 @@\n-old\n\\ No newline at end of file\n-more\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1,2 +1,3 @@\n old\n\\ No newline at end of file\n same\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1 +1,2 @@\n old\n\\ No newline at end of file\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1 +1 @@\n\\ No newline at end of file\n-old\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1 +1 @@\n-old\n\\ No newline at end of file\n\\ No newline at end of file\n+new\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1 +1 @@\n-old\n+new\n\\ No newline at the end\n", PATCH_MALFORMED, {0}},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1 +1 @@\n-old\n+new\n\\\n", PATCH_MALFORMED, {0}},
};

static const good_shape good[] = {
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1,3 @@\n-old\n+new\n"
     "+++ b/.github/x\n+diff --git a/.github/x b/.github/x\n", "M 3 1 x\n"},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n"
     "diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n",
     "M 1 1 x\nM 1 1 x\n"},
    {"diff --git a/x b/x\ndeleted file mode 100755\ndiff --git a/x/n b/x/n\nnew file mode 100644\n",
     "D 0 0 x\nA 0 0 x/n\n"},
    {"diff --git a/tool b/tool\nnew file mode 100755\n", "A+x 0 0 tool\n"},
    {"diff --git a/x b/x\nold mode 100644\nnew mode 100755\n", "M+x 0 0 x\n"},
    {"diff --git a/x b/x\nold mode 100755\nnew mode 100644\n", "M-x 0 0 x\n"},
    {"diff --git a/x b/x\nold mode 100755\nnew mode 100755\n", "M+x 0 0 x\n"},
    {"diff --git a/x b/x\nold mode 100644\nnew mode 100755\nindex 1111111..2222222\n--- a/x\n+++ b/x\n"
     "@@ -1 +1 @@\n-old\n+new\n", "M+x 1 1 x\n"},
    {"diff --git a/x b/x\nold mode 100644\nnew mode 100644\nnew mode 100755\n", "M+x 0 0 x\n"},
    {"diff --git a/x b/x\nindex 1111111..2222222 100755\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-old\n+new\n", "M 1 1 x\n"},
    {"diff --git a/x b/x\nindex 0123456789..abcdefABCDEF 100644\n--- a/x\n+++ b/x\n@@ -1,2 +1,2 @@ text\n same\n"
     "-old\n+new\n", "M 1 1 x\n"},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1 +1 @@\n-old\n\\ No newline at end of file\n"
     "+new\n\\ No newline at end of file\n", "M 1 1 x\n"},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1 +1,2 @@\n-old\n\\ No newline at end of file\n+old\n+new\n", "M 2 1 x\n"},
    {"diff --git a/x b/x\nindex 1111111..2222222 100644\n--- a/x\n+++ b/x\n"
     "@@ -1,2 +1,2 @@\n-old\n+new\n same\n\\ No newline at end of file\n", "M 1 1 x\n"},
};

static const char zero_in_path[] = "diff --git a/x\0n b/x\0n\nnew file mode 100644\n";
static const char zero_in_body[] =
    "diff --git a/x b/x\nnew file mode 100644\n--- /dev/null\n+++ b/x\n@@ -0,0 +1 @@\n+a\0b\n";

static const char zero_after_body[] =
    "diff --git a/x b/x\nnew file mode 100644\n--- /dev/null\n+++ b/x\n@@ -0,0 +1 @@\n+a\n\\ No\0newline\n";

static patch_sum g_sum;

static uint8_t check_text(const char *text, size_t len) {
    return patch_check((const unsigned char *)text, len, &g_sum);
}

static void t_shapes_git_would_not_print_are_refused(ctest_t *test) {
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_I64(test, check_text(refused[index].text, strlen(refused[index].text)), refused[index].verdict);
        CHECK(test, g_sum.bad_file != PATCH_NO_FILE);
    }
}

static void t_good_shapes_give_their_rows(ctest_t *test) {
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        size_t size = strlen(good[index].rows);
        CHECK_EQ_I64(test, check_text(good[index].text, strlen(good[index].text)), PATCH_GOOD);
        CHECK_EQ_U64(test, g_sum.rows_bytes, size);
        CHECK(test, memcmp(g_sum.rows, good[index].rows, size) == 0);
    }
}

static void t_a_zero_byte_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, check_text(zero_in_path, sizeof zero_in_path - 1u), PATCH_ODD_PATH);
    CHECK_EQ_I64(test, check_text(zero_in_body, sizeof zero_in_body - 1u), PATCH_MALFORMED);
    CHECK_EQ_I64(test, check_text(zero_after_body, sizeof zero_after_body - 1u), PATCH_MALFORMED);
}

static void t_missing_arguments_have_a_verdict(ctest_t *test) {
    CHECK_EQ_I64(test, patch_check(NULL, 1, &g_sum), PATCH_MALFORMED);
    CHECK_EQ_I64(test, patch_check(NULL, 0, &g_sum), PATCH_EMPTY);
    CHECK_EQ_I64(test, patch_check((const unsigned char *)zero_in_body, 1, NULL), PATCH_MALFORMED);
}

CTEST_SUITE("patch_shape",
            {"shapes_git_would_not_print_are_refused", t_shapes_git_would_not_print_are_refused},
            {"good_shapes_give_their_rows", t_good_shapes_give_their_rows},
            {"a_zero_byte_is_refused", t_a_zero_byte_is_refused},
            {"missing_arguments_have_a_verdict", t_missing_arguments_have_a_verdict})
