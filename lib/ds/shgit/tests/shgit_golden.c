/* Kept by hand (generator removed on 31 December 2026, last in 63113b7d2). */
#include "lib/ds/shgit/tests/shgit_golden.h"

const shgit_golden_row shgit_golden_rows[] = {
    {"git|diff",
        "diff --git a/a.txt b/a.txt\n--- a/a.txt\n+++ b/a.txt\n@@ -1,3 +1,4 @@\n one\n-two\n+2\n three\n+four\ndiff --git a/bytes"
        " b/bytes\nBinary files a/bytes and b/bytes differ\ndiff --git a/empty b/empty\ndeleted file mode 100644\ndiff --git a/go"
        "ne/deep/one.c b/gone/deep/one.c\ndeleted file mode 100644\n--- a/gone/deep/one.c\n+++ /dev/null\n@@ -1 +0,0 @@\n-int one"
        ";\ndiff --git a/gone/two.c b/gone/two.c\ndeleted file mode 100644\n--- a/gone/two.c\n+++ /dev/null\n@@ -1,2 +0,0 @@\n-in"
        "t two;\n-int more;\ndiff --git a/lib-a/one.c b/lib-a/one.c\n--- a/lib-a/one.c\n+++ b/lib-a/one.c\n@@ -1 +1 @@\n-int one;"
        "\n+int first;\ndiff --git a/lib.c b/lib.c\n--- a/lib.c\n+++ b/lib.c\n@@ -1 +1 @@\n-int lib;\n+int library;\ndiff --git a"
        "/lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c b/lib/a_folder_with_a_long_name"
        "/another_folder_with_a_long_name/a_file_with_a_long_name.c\n--- a/lib/a_folder_with_a_long_name/another_folder_with_a_lo"
        "ng_name/a_file_with_a_long_name.c\n+++ b/lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_file_with_a_lon"
        "g_name.c\n@@ -1 +1 @@\n-int long_one;\n+int long_two;\ndiff --git a/lib/new.c b/lib/new.c\nnew file mode 100644\n--- /de"
        "v/null\n+++ b/lib/new.c\n@@ -0,0 +1,2 @@\n+int new_one;\n+int new_two;\ndiff --git a/lib/one.c b/lib/one.c\n--- a/lib/on"
        "e.c\n+++ b/lib/one.c\n@@ -1,2 +1 @@\n int one;\n-int two;\ndiff --git a/name with space b/name with space\n--- a/name wi"
        "th space\t\n+++ b/name with space\t\n@@ -1 +1 @@\n-space\n+more space\ndiff --git a/new_bytes b/new_bytes\nnew file mode"
        " 100644\nBinary files /dev/null and b/new_bytes differ\ndiff --git a/new_empty b/new_empty\nnew file mode 100644\ndiff -"
        "-git a/new_tool b/new_tool\nnew file mode 100755\n--- /dev/null\n+++ b/new_tool\n@@ -0,0 +1 @@\n+echo tool\ndiff --git a"
        "/no_end b/no_end\n--- a/no_end\n+++ b/no_end\n@@ -1,2 +1,2 @@\n first\n-last\n\\ No newline at end of file\n+last\ndiff "
        "--git a/rows b/rows\n--- a/rows\n+++ b/rows\n@@ -1,6 +1,6 @@\n row 1\n row 2\n-row 3\n+row three\n row 4\n row 5\n row 6"
        "\n@@ -27,7 +27,6 @@ row 26\n row 27\n row 28\n row 29\n-row 30\n row 31\n row 32\n row 33\ndiff --git a/run.sh b/run.sh"
        "\nold mode 100644\nnew mode 100755\ndiff --git \"a/tab\\there\" \"b/tab\\there\"\nnew file mode 100644\n--- /dev/null\n+"
        "++ \"b/tab\\there\"\n@@ -0,0 +1 @@\n+tab\ndiff --git a/w/big b/w/big\n--- a/w/big\n+++ b/w/big\n@@ -1,120 +0,0 @@\n-x\n-"
        "x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-"
        "x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-"
        "x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-"
        "x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\ndiff "
        "--git a/w/both b/w/both\n--- a/w/both\n+++ b/w/both\n@@ -1,60 +1,50 @@\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n"
        "-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n"
        "-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n"
        "+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n"
        "+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\ndiff --git a/w/little b/w/little\n--- a/w/little\n+++ b/w/little\n@@ -1 +1,2 @@\n y\n+y"
        "\ndiff --git a/way b/way\ndeleted file mode 120000\n--- a/way\n+++ /dev/null\n@@ -1 +0,0 @@\n-lib\n\\ No newline at end "
        "of file\ndiff --git a/way b/way\nnew file mode 100644\n--- /dev/null\n+++ b/way\n@@ -0,0 +1 @@\n+no link\ndiff --git a/"
        "\320\266.txt b/\320\266.txt\n--- a/\320\266.txt\n+++ b/\320\266.txt\n@@ -1 +1 @@\n-one\n+two\n"},
    {"git|-C|.|diff|a.txt",
        "diff --git a/a.txt b/a.txt\n--- a/a.txt\n+++ b/a.txt\n@@ -1,3 +1,4 @@\n one\n-two\n+2\n three\n+four\n"},
    {"git|-C|/tree|diff|--stat|a.txt",
        " a.txt | 3 ++-\n 1 file changed, 2 insertions(+), 1 deletion(-)\n"},
    {"git|diff|a.txt",
        "diff --git a/a.txt b/a.txt\n--- a/a.txt\n+++ b/a.txt\n@@ -1,3 +1,4 @@\n one\n-two\n+2\n three\n+four\n"},
    {"git|diff|--|a.txt",
        "diff --git a/a.txt b/a.txt\n--- a/a.txt\n+++ b/a.txt\n@@ -1,3 +1,4 @@\n one\n-two\n+2\n three\n+four\n"},
    {"git|diff|./a.txt|/tree/lib.c",
        "diff --git a/a.txt b/a.txt\n--- a/a.txt\n+++ b/a.txt\n@@ -1,3 +1,4 @@\n one\n-two\n+2\n three\n+four\ndiff --git a/lib.c"
        " b/lib.c\n--- a/lib.c\n+++ b/lib.c\n@@ -1 +1 @@\n-int lib;\n+int library;\n"},
    {"git|diff|lib",
        "diff --git a/lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c b/lib/a_folder_with"
        "_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c\n--- a/lib/a_folder_with_a_long_name/another_fold"
        "er_with_a_long_name/a_file_with_a_long_name.c\n+++ b/lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_fil"
        "e_with_a_long_name.c\n@@ -1 +1 @@\n-int long_one;\n+int long_two;\ndiff --git a/lib/new.c b/lib/new.c\nnew file mode 100"
        "644\n--- /dev/null\n+++ b/lib/new.c\n@@ -0,0 +1,2 @@\n+int new_one;\n+int new_two;\ndiff --git a/lib/one.c b/lib/one.c\n"
        "--- a/lib/one.c\n+++ b/lib/one.c\n@@ -1,2 +1 @@\n int one;\n-int two;\n"},
    {"git|diff|lib/",
        "diff --git a/lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c b/lib/a_folder_with"
        "_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c\n--- a/lib/a_folder_with_a_long_name/another_fold"
        "er_with_a_long_name/a_file_with_a_long_name.c\n+++ b/lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_fil"
        "e_with_a_long_name.c\n@@ -1 +1 @@\n-int long_one;\n+int long_two;\ndiff --git a/lib/new.c b/lib/new.c\nnew file mode 100"
        "644\n--- /dev/null\n+++ b/lib/new.c\n@@ -0,0 +1,2 @@\n+int new_one;\n+int new_two;\ndiff --git a/lib/one.c b/lib/one.c\n"
        "--- a/lib/one.c\n+++ b/lib/one.c\n@@ -1,2 +1 @@\n int one;\n-int two;\n"},
    {"git|diff|--|lib/one.c|lib.c|lib",
        "diff --git a/lib.c b/lib.c\n--- a/lib.c\n+++ b/lib.c\n@@ -1 +1 @@\n-int lib;\n+int library;\ndiff --git a/lib/a_folder_w"
        "ith_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c b/lib/a_folder_with_a_long_name/another_folder"
        "_with_a_long_name/a_file_with_a_long_name.c\n--- a/lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_file_"
        "with_a_long_name.c\n+++ b/lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c\n@@ -1"
        " +1 @@\n-int long_one;\n+int long_two;\ndiff --git a/lib/new.c b/lib/new.c\nnew file mode 100644\n--- /dev/null\n+++ b/l"
        "ib/new.c\n@@ -0,0 +1,2 @@\n+int new_one;\n+int new_two;\ndiff --git a/lib/one.c b/lib/one.c\n--- a/lib/one.c\n+++ b/lib/"
        "one.c\n@@ -1,2 +1 @@\n int one;\n-int two;\n"},
    {"git|diff|gone",
        "diff --git a/gone/deep/one.c b/gone/deep/one.c\ndeleted file mode 100644\n--- a/gone/deep/one.c\n+++ /dev/null\n@@ -1 +0"
        ",0 @@\n-int one;\ndiff --git a/gone/two.c b/gone/two.c\ndeleted file mode 100644\n--- a/gone/two.c\n+++ /dev/null\n@@ -1"
        ",2 +0,0 @@\n-int two;\n-int more;\n"},
    {"git|diff|gone/two.c",
        "diff --git a/gone/two.c b/gone/two.c\ndeleted file mode 100644\n--- a/gone/two.c\n+++ /dev/null\n@@ -1,2 +0,0 @@\n-int t"
        "wo;\n-int more;\n"},
    {"git|diff|--|nothing_here",
        ""},
    {"git|diff|same",
        ""},
    {"git|diff|bytes",
        "diff --git a/bytes b/bytes\nBinary files a/bytes and b/bytes differ\n"},
    {"git|diff|new_bytes",
        "diff --git a/new_bytes b/new_bytes\nnew file mode 100644\nBinary files /dev/null and b/new_bytes differ\n"},
    {"git|diff|new_empty",
        "diff --git a/new_empty b/new_empty\nnew file mode 100644\n"},
    {"git|diff|empty",
        "diff --git a/empty b/empty\ndeleted file mode 100644\n"},
    {"git|diff|new_tool",
        "diff --git a/new_tool b/new_tool\nnew file mode 100755\n--- /dev/null\n+++ b/new_tool\n@@ -0,0 +1 @@\n+echo tool\n"},
    {"git|diff|run.sh",
        "diff --git a/run.sh b/run.sh\nold mode 100644\nnew mode 100755\n"},
    {"git|diff|no_end",
        "diff --git a/no_end b/no_end\n--- a/no_end\n+++ b/no_end\n@@ -1,2 +1,2 @@\n first\n-last\n\\ No newline at end of file\n"
        "+last\n"},
    {"git|diff|way",
        "diff --git a/way b/way\ndeleted file mode 120000\n--- a/way\n+++ /dev/null\n@@ -1 +0,0 @@\n-lib\n\\ No newline at end of"
        " file\ndiff --git a/way b/way\nnew file mode 100644\n--- /dev/null\n+++ b/way\n@@ -0,0 +1 @@\n+no link\n"},
    {"git|diff|rows",
        "diff --git a/rows b/rows\n--- a/rows\n+++ b/rows\n@@ -1,6 +1,6 @@\n row 1\n row 2\n-row 3\n+row three\n row 4\n row 5\n "
        "row 6\n@@ -27,7 +27,6 @@ row 26\n row 27\n row 28\n row 29\n-row 30\n row 31\n row 32\n row 33\n"},
    {"git|diff|name with space",
        "diff --git a/name with space b/name with space\n--- a/name with space\t\n+++ b/name with space\t\n@@ -1 +1 @@\n-space\n+"
        "more space\n"},
    {"git|diff|--stat",
        " a.txt                                              |   3 +-\n bytes                                              | Bin "
        "3 -> 5 bytes\n empty                                              |   0\n gone/deep/one.c                               "
        "     |   1 -\n gone/two.c                                         |   2 -\n lib-a/one.c                                 "
        "       |   2 +-\n lib.c                                              |   2 +-\n .../a_file_with_a_long_name.c           "
        "           |   2 +-\n lib/new.c                                          |   2 +\n lib/one.c                            "
        "              |   1 -\n name with space                                    |   2 +-\n new_bytes                         "
        "                 | Bin 0 -> 1 bytes\n new_empty                                          |   0\n new_tool               "
        "                            |   1 +\n no_end                                             |   2 +-\n rows                "
        "                               |   3 +-\n run.sh                                             |   0\n \"tab\\there\"     "
        "                                   |   1 +\n w/big                                              | 120 ------------------"
        "---\n w/both                                             | 110 +++++++++----------\n w/little                           "
        "                |   1 +\n way                                                |   2 +-\n \320\266.txt                    "
        "                          |   2 +-\n 23 files changed, 65 insertions(+), 194 deletions(-)\n"},
    {"git|diff|--stat|lib",
        " .../another_folder_with_a_long_name/a_file_with_a_long_name.c           | 2 +-\n lib/new.c                             "
        "                                  | 2 ++\n lib/one.c                                                               | 1 -"
        "\n 3 files changed, 3 insertions(+), 2 deletions(-)\n"},
    {"git|diff|--stat|run.sh",
        " run.sh | 0\n 1 file changed, 0 insertions(+), 0 deletions(-)\n"},
    {"git|diff|--stat|w",
        " w/big    | 120 ---------------------------------------------------------------\n w/both   | 110 +++++++++++++++++++++++"
        "+++-------------------------------\n w/little |   1 +\n 3 files changed, 51 insertions(+), 180 deletions(-)\n"},
    {"git|diff|--stat|w/little|w/big",
        " w/big    | 120 ---------------------------------------------------------------\n w/little |   1 +\n 2 files changed, 1 "
        "insertion(+), 120 deletions(-)\n"},
    {"git|diff|--stat|w/both|a.txt",
        " a.txt  |   3 +-\n w/both | 110 ++++++++++++++++++++++++++++++-----------------------------------\n 2 files changed, 52 "
        "insertions(+), 61 deletions(-)\n"},
    {"git|diff|--stat|bytes|new_bytes",
        " bytes     | Bin 3 -> 5 bytes\n new_bytes | Bin 0 -> 1 bytes\n 2 files changed, 0 insertions(+), 0 deletions(-)\n"},
    {"git|diff|--stat|bytes",
        " bytes | Bin 3 -> 5 bytes\n 1 file changed, 0 insertions(+), 0 deletions(-)\n"},
    {"git|diff|--stat|new_empty",
        " new_empty | 0\n 1 file changed, 0 insertions(+), 0 deletions(-)\n"},
    {"git|diff|--stat|way",
        " way | 2 +-\n 1 file changed, 1 insertion(+), 1 deletion(-)\n"},
    {"git|diff|--stat|same",
        ""},
    {"git|diff|lib|--stat",
        " .../another_folder_with_a_long_name/a_file_with_a_long_name.c           | 2 +-\n lib/new.c                             "
        "                                  | 2 ++\n lib/one.c                                                               | 1 -"
        "\n 3 files changed, 3 insertions(+), 2 deletions(-)\n"},
    {"git|diff|--name-only",
        "a.txt\nbytes\nempty\ngone/deep/one.c\ngone/two.c\nlib-a/one.c\nlib.c\nlib/a_folder_with_a_long_name/another_folder_with_"
        "a_long_name/a_file_with_a_long_name.c\nlib/new.c\nlib/one.c\nname with space\nnew_bytes\nnew_empty\nnew_tool\nno_end\nro"
        "ws\nrun.sh\n\"tab\\there\"\nw/big\nw/both\nw/little\nway\n\320\266.txt\n"},
    {"git|diff|--name-only|lib|gone",
        "gone/deep/one.c\ngone/two.c\nlib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c\nli"
        "b/new.c\nlib/one.c\n"},
    {"git|diff|--name-status",
        "M\ta.txt\nM\tbytes\nD\tempty\nD\tgone/deep/one.c\nD\tgone/two.c\nM\tlib-a/one.c\nM\tlib.c\nM\tlib/a_folder_with_a_long_n"
        "ame/another_folder_with_a_long_name/a_file_with_a_long_name.c\nA\tlib/new.c\nM\tlib/one.c\nM\tname with space\nA\tnew_by"
        "tes\nA\tnew_empty\nA\tnew_tool\nM\tno_end\nM\trows\nM\trun.sh\nA\t\"tab\\there\"\nM\tw/big\nM\tw/both\nM\tw/little\nT\tw"
        "ay\nM\t\320\266.txt\n"},
    {"git|diff|--name-status|way|run.sh",
        "M\trun.sh\nT\tway\n"},
    {"git|diff|latest",
        "diff --git a/a.txt b/a.txt\n--- a/a.txt\n+++ b/a.txt\n@@ -1,4 +1,4 @@\n-zero\n one\n-two\n+2\n three\n+four\ndiff --git "
        "a/bytes b/bytes\nBinary files a/bytes and b/bytes differ\ndiff --git a/empty b/empty\ndeleted file mode 100644\ndiff --g"
        "it a/gone/deep/one.c b/gone/deep/one.c\ndeleted file mode 100644\n--- a/gone/deep/one.c\n+++ /dev/null\n@@ -1 +0,0 @@\n-"
        "int one;\ndiff --git a/gone/two.c b/gone/two.c\ndeleted file mode 100644\n--- a/gone/two.c\n+++ /dev/null\n@@ -1,2 +0,0 "
        "@@\n-int two;\n-int more;\ndiff --git a/landed.c b/landed.c\ndeleted file mode 100644\n--- a/landed.c\n+++ /dev/null\n@@"
        " -1 +0,0 @@\n-int landed;\ndiff --git a/lib-a/one.c b/lib-a/one.c\n--- a/lib-a/one.c\n+++ b/lib-a/one.c\n@@ -1 +1 @@\n-i"
        "nt one;\n+int first;\ndiff --git a/lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name"
        ".c b/lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c\n--- a/lib/a_folder_with_a_"
        "long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c\n+++ b/lib/a_folder_with_a_long_name/another_folder_"
        "with_a_long_name/a_file_with_a_long_name.c\n@@ -1 +1 @@\n-int long_one;\n+int long_two;\ndiff --git a/lib/new.c b/lib/ne"
        "w.c\nnew file mode 100644\n--- /dev/null\n+++ b/lib/new.c\n@@ -0,0 +1,2 @@\n+int new_one;\n+int new_two;\ndiff --git a/l"
        "ib/one.c b/lib/one.c\n--- a/lib/one.c\n+++ b/lib/one.c\n@@ -1,2 +1 @@\n int one;\n-int two;\ndiff --git a/name with spac"
        "e b/name with space\n--- a/name with space\t\n+++ b/name with space\t\n@@ -1 +1 @@\n-space\n+more space\ndiff --git a/ne"
        "w_bytes b/new_bytes\nnew file mode 100644\nBinary files /dev/null and b/new_bytes differ\ndiff --git a/new_empty b/new_e"
        "mpty\nnew file mode 100644\ndiff --git a/new_tool b/new_tool\nnew file mode 100755\n--- /dev/null\n+++ b/new_tool\n@@ -0"
        ",0 +1 @@\n+echo tool\ndiff --git a/no_end b/no_end\n--- a/no_end\n+++ b/no_end\n@@ -1,2 +1,2 @@\n first\n-last\n\\ No ne"
        "wline at end of file\n+last\ndiff --git a/rows b/rows\n--- a/rows\n+++ b/rows\n@@ -1,6 +1,6 @@\n row 1\n row 2\n-row 3\n"
        "+row three\n row 4\n row 5\n row 6\n@@ -27,7 +27,6 @@ row 26\n row 27\n row 28\n row 29\n-row 30\n row 31\n row 32\n row"
        " 33\ndiff --git a/run.sh b/run.sh\nold mode 100644\nnew mode 100755\ndiff --git \"a/tab\\there\" \"b/tab\\there\"\nnew f"
        "ile mode 100644\n--- /dev/null\n+++ \"b/tab\\there\"\n@@ -0,0 +1 @@\n+tab\ndiff --git a/w/big b/w/big\n--- a/w/big\n+++ "
        "b/w/big\n@@ -1,120 +0,0 @@\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n"
        "-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n"
        "-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n"
        "-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n-x\n"
        "-x\n-x\n-x\n-x\n-x\n-x\n-x\ndiff --git a/w/both b/w/both\n--- a/w/both\n+++ b/w/both\n@@ -1,60 +1,50 @@\n-z\n-z\n-z\n-z"
        "\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z"
        "\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n-z\n+q\n+q\n+q\n+q"
        "\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q"
        "\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\n+q\ndiff --git a/w/little b/w/little\n--- a/w/little\n+++ "
        "b/w/little\n@@ -1 +1,2 @@\n y\n+y\ndiff --git a/way b/way\ndeleted file mode 120000\n--- a/way\n+++ /dev/null\n@@ -1 +0,"
        "0 @@\n-lib\n\\ No newline at end of file\ndiff --git a/way b/way\nnew file mode 100644\n--- /dev/null\n+++ b/way\n@@ -0,"
        "0 +1 @@\n+no link\ndiff --git a/\320\266.txt b/\320\266.txt\n--- a/\320\266.txt\n+++ b/\320\266.txt\n@@ -1 +1 @@\n-one\n"
        "+two\n"},
    {"git|diff|latest|a.txt",
        "diff --git a/a.txt b/a.txt\n--- a/a.txt\n+++ b/a.txt\n@@ -1,4 +1,4 @@\n-zero\n one\n-two\n+2\n three\n+four\n"},
    {"git|diff|latest|--|a.txt|lib.c",
        "diff --git a/a.txt b/a.txt\n--- a/a.txt\n+++ b/a.txt\n@@ -1,4 +1,4 @@\n-zero\n one\n-two\n+2\n three\n+four\n"},
    {"git|diff|--stat|latest",
        " a.txt                                              |   4 +-\n bytes                                              | Bin "
        "3 -> 5 bytes\n empty                                              |   0\n gone/deep/one.c                               "
        "     |   1 -\n gone/two.c                                         |   2 -\n landed.c                                    "
        "       |   1 -\n lib-a/one.c                                        |   2 +-\n .../a_file_with_a_long_name.c            "
        "          |   2 +-\n lib/new.c                                          |   2 +\n lib/one.c                             "
        "             |   1 -\n name with space                                    |   2 +-\n new_bytes                          "
        "                | Bin 0 -> 1 bytes\n new_empty                                          |   0\n new_tool                "
        "                           |   1 +\n no_end                                             |   2 +-\n rows                 "
        "                              |   3 +-\n run.sh                                             |   0\n \"tab\\there\"      "
        "                                  |   1 +\n w/big                                              | 120 -------------------"
        "--\n w/both                                             | 110 +++++++++----------\n w/little                            "
        "               |   1 +\n way                                                |   2 +-\n \320\266.txt                     "
        "                         |   2 +-\n 23 files changed, 64 insertions(+), 195 deletions(-)\n"},
    {"git|diff|--name-only|latest",
        "a.txt\nbytes\nempty\ngone/deep/one.c\ngone/two.c\nlanded.c\nlib-a/one.c\nlib/a_folder_with_a_long_name/another_folder_wi"
        "th_a_long_name/a_file_with_a_long_name.c\nlib/new.c\nlib/one.c\nname with space\nnew_bytes\nnew_empty\nnew_tool\nno_end"
        "\nrows\nrun.sh\n\"tab\\there\"\nw/big\nw/both\nw/little\nway\n\320\266.txt\n"},
    {"git|diff|latest|--name-status",
        "M\ta.txt\nM\tbytes\nD\tempty\nD\tgone/deep/one.c\nD\tgone/two.c\nD\tlanded.c\nM\tlib-a/one.c\nM\tlib/a_folder_with_a_lon"
        "g_name/another_folder_with_a_long_name/a_file_with_a_long_name.c\nA\tlib/new.c\nM\tlib/one.c\nM\tname with space\nA\tnew"
        "_bytes\nA\tnew_empty\nA\tnew_tool\nM\tno_end\nM\trows\nM\trun.sh\nA\t\"tab\\there\"\nM\tw/big\nM\tw/both\nM\tw/little\nT"
        "\tway\nM\t\320\266.txt\n"},
};

const size_t shgit_golden_row_count = sizeof shgit_golden_rows / sizeof shgit_golden_rows[0];
