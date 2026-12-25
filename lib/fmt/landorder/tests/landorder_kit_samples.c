#include "lib/fmt/landorder/tests/landorder_kit.h"

const char *const landorder_kit_texts[LANDORDER_KIT_FORMS] = {
    "landorder fit 1\n"
    "repository /srv/homes/one two\n"
    "latest 0100000000000000000000000000000000000000\n"
    "make commits\n"
    "landing 413\n"
    "time 1767225600\n"
    "question 0200000000000000000000000000000000000000000000000000000000000000\n"
    "undoes 0\n"
    "changes 2\n"
    "change 57.2\n"
    "commit 0300000000000000000000000000000000000000\n"
    "author Ada Example <ada@example.org>\n"
    "message 47\n"
    "Count the reds\n"
    "\n"
    "end\n"
    "landorder fit 1\n"
    "change 9.9\n"
    "\n"
    "change 60.1\n"
    "commit 0400000000000000000000000000000000000000\n"
    "author \n"
    "message 0\n"
    "\n"
    "end\n",
    "landorder move 1\n"
    "repository /srv/homes/one\n"
    "moves latest\n"
    "old 0100000000000000000000000000000000000000\n"
    "new 0500000000000000000000000000000000000000\n"
    "writer 7\n"
    "question 30\n"
    "landing question 1\n"
    "use latest\n"
    "\n"
    "order 18\n"
    "build order 1\n"
    "end\n"
    "\n"
    "answer 14\n"
    "build answer 1\n"
    "reds 1\n"
    "agreements 2\n"
    "red //lib/a:a_test\n"
    "because unsteady\n"
    "proof 981\n"
    "agreement 57.2\n"
    "commit 0300000000000000000000000000000000000000\n"
    "who 0\n"
    "kind reader\n"
    "class repair-latest\n"
    "settled 0\n"
    "cluster 0\n"
    "epoch 0\n"
    "run 8589934592\n"
    "run-cluster 4\n"
    "run-epoch 9\n"
    "undoes 0\n"
    "folders 0\n"
    "agreement 60.2\n"
    "commit 0300000000000000000000000000000000000000\n"
    "who 12\n"
    "kind break\n"
    "class none\n"
    "settled 0\n"
    "cluster 0\n"
    "epoch 0\n"
    "run 0\n"
    "run-cluster 0\n"
    "run-epoch 0\n"
    "undoes 0\n"
    "folders 2\n"
    "folder lib/a\n"
    "folder lib/b\n"
    "end\n",
    "landorder agreement 1\n"
    "agreement 57.2\n"
    "commit 0300000000000000000000000000000000000000\n"
    "who 12\n"
    "kind taken-back-by-rule\n"
    "class none\n"
    "settled 0\n"
    "cluster 0\n"
    "epoch 0\n"
    "run 0\n"
    "run-cluster 0\n"
    "run-epoch 0\n"
    "undoes 398\n"
    "folders 1\n"
    "folder lib/a\n"
    "end\n",
    "landorder copy 1\n"
    "repository /srv/homes/one\n"
    "place ssh://git@copy.example/one.git\n"
    "name refs/heads/good\n"
    "old 0000000000000000000000000000000000000000\n"
    "new 0500000000000000000000000000000000000000\n"
    "key /srv/keys/copy\n"
    "end\n",
    "landorder fitted 1\n"
    "order 0600000000000000000000000000000000000000000000000000000000000000\n"
    "result conflict-with-change\n"
    "with 57.2\n"
    "why \n"
    "steps 2\n"
    "found 2\n"
    "paths 2\n"
    "targets 1\n"
    "tree 0700000000000000000000000000000000000000\n"
    "made 0000000000000000000000000000000000000000\n"
    "built-on not-known\n"
    "built-on-landing 0\n"
    "layout no\n"
    "protected nobody\n"
    "folders 1\n"
    "folder docs\n"
    "tree 0000000000000000000000000000000000000000\n"
    "made 0000000000000000000000000000000000000000\n"
    "built-on same-folders\n"
    "built-on-landing 410\n"
    "layout yes\n"
    "protected owner\n"
    "folders 2\n"
    "folder lib/a\n"
    "folder lib/b\n"
    "path docs/list.md\n"
    "path lib/a/a file.c\n"
    "target //docs:list\n"
    "end\n",
    "landorder moved 1\n"
    "order 0600000000000000000000000000000000000000000000000000000000000000\n"
    "result refused\n"
    "commit 0100000000000000000000000000000000000000\n"
    "landing 412\n"
    "why an old writer number\n"
    "end\n",
    "landorder copied 1\n"
    "order 0600000000000000000000000000000000000000000000000000000000000000\n"
    "result done\n"
    "commit 0500000000000000000000000000000000000000\n"
    "why \n"
    "end\n",
    "landorder not-agreed 1\n"
    "change 57.2\n"
    "commit 0300000000000000000000000000000000000000\n"
    "who 12\n"
    "why owner\n"
    "settled 4294967296\n"
    "cluster 1\n"
    "epoch 3\n"
    "run 0\n"
    "run-cluster 0\n"
    "run-epoch 0\n"
    "end\n",
};

const landorder landorder_kit_samples[LANDORDER_KIT_FORMS] = {
    {.form = LANDORDER_FORM_FIT, .content.fit = {
        .repository = {"/srv/homes/one two", 18},
        .latest = {"0100000000000000000000000000000000000000", 40},
        .make = 2,
        .landing = 413,
        .time = 1767225600,
        .question = {"0200000000000000000000000000000000000000000000000000000000000000", 64},
        .undoes = 0,
        .changes = 2,
        .change = {
            {
                .change = {57, 2},
                .commit = {"0300000000000000000000000000000000000000", 40},
                .author = {"Ada Example <ada@example.org>", 29},
                .message = {"Count the reds\n\nend\nlandorder fit 1\nchange 9.9\n", 47},
            },
            {
                .change = {60, 1},
                .commit = {"0400000000000000000000000000000000000000", 40},
                .author = {"", 0},
                .message = {"", 0},
            },
        },
    }},
    {.form = LANDORDER_FORM_MOVE, .content.move = {
        .repository = {"/srv/homes/one", 14},
        .moves = 1,
        .old = {"0100000000000000000000000000000000000000", 40},
        .new = {"0500000000000000000000000000000000000000", 40},
        .writer = 7,
        .question = {"landing question 1\nuse latest\n", 30},
        .order = {"build order 1\nend\n", 18},
        .answer = {"build answer 1", 14},
        .reds = 1,
        .agreements = 2,
        .red = {
            {
                .red = {"//lib/a:a_test", 14},
                .because = 1,
                .proof = 981,
            },
        },
        .agreement = {
            {
                .agreement = {57, 2},
                .commit = {"0300000000000000000000000000000000000000", 40},
                .who = 0,
                .kind = 1,
                .class = 2,
                .settled = 0,
                .cluster = 0,
                .epoch = 0,
                .run = 8589934592,
                .run_cluster = 4,
                .run_epoch = 9,
                .undoes = 0,
                .folders = 0,
            },
            {
                .agreement = {60, 2},
                .commit = {"0300000000000000000000000000000000000000", 40},
                .who = 12,
                .kind = 2,
                .class = 1,
                .settled = 0,
                .cluster = 0,
                .epoch = 0,
                .run = 0,
                .run_cluster = 0,
                .run_epoch = 0,
                .undoes = 0,
                .folders = 2,
                .folder = {
                    {
                        .folder = {"lib/a", 5},
                    },
                    {
                        .folder = {"lib/b", 5},
                    },
                },
            },
        },
    }},
    {.form = LANDORDER_FORM_AGREEMENT, .content.agreement = {
        .agreement = {57, 2},
        .commit = {"0300000000000000000000000000000000000000", 40},
        .who = 12,
        .kind = 4,
        .class = 1,
        .settled = 0,
        .cluster = 0,
        .epoch = 0,
        .run = 0,
        .run_cluster = 0,
        .run_epoch = 0,
        .undoes = 398,
        .folders = 1,
        .folder = {
            {
                .folder = {"lib/a", 5},
            },
        },
    }},
    {.form = LANDORDER_FORM_COPY, .content.copy = {
        .repository = {"/srv/homes/one", 14},
        .place = {"ssh://git@copy.example/one.git", 30},
        .name = {"refs/heads/good", 15},
        .old = {"0000000000000000000000000000000000000000", 40},
        .new = {"0500000000000000000000000000000000000000", 40},
        .key = {"/srv/keys/copy", 14},
    }},
    {.form = LANDORDER_FORM_FITTED, .content.fitted = {
        .order = {"0600000000000000000000000000000000000000000000000000000000000000", 64},
        .result = 3,
        .with = {57, 2},
        .why = {"", 0},
        .steps = 2,
        .found = 2,
        .paths = 2,
        .targets = 1,
        .step = {
            {
                .tree = {"0700000000000000000000000000000000000000", 40},
                .made = {"0000000000000000000000000000000000000000", 40},
                .built_on = 1,
                .built_on_landing = 0,
                .layout = 2,
                .protected = 2,
                .folders = 1,
                .folder = {
                    {
                        .folder = {"docs", 4},
                    },
                },
            },
            {
                .tree = {"0000000000000000000000000000000000000000", 40},
                .made = {"0000000000000000000000000000000000000000", 40},
                .built_on = 3,
                .built_on_landing = 410,
                .layout = 3,
                .protected = 4,
                .folders = 2,
                .folder = {
                    {
                        .folder = {"lib/a", 5},
                    },
                    {
                        .folder = {"lib/b", 5},
                    },
                },
            },
        },
        .path = {
            {
                .path = {"docs/list.md", 12},
            },
            {
                .path = {"lib/a/a file.c", 14},
            },
        },
        .target = {
            {
                .target = {"//docs:list", 11},
            },
        },
    }},
    {.form = LANDORDER_FORM_MOVED, .content.moved = {
        .order = {"0600000000000000000000000000000000000000000000000000000000000000", 64},
        .result = 5,
        .commit = {"0100000000000000000000000000000000000000", 40},
        .landing = 412,
        .why = {"an old writer number", 20},
    }},
    {.form = LANDORDER_FORM_COPIED, .content.copied = {
        .order = {"0600000000000000000000000000000000000000000000000000000000000000", 64},
        .result = 1,
        .commit = {"0500000000000000000000000000000000000000", 40},
        .why = {"", 0},
    }},
    {.form = LANDORDER_FORM_NOT_AGREED, .content.not_agreed = {
        .change = {57, 2},
        .commit = {"0300000000000000000000000000000000000000", 40},
        .who = 12,
        .why = 2,
        .settled = 4294967296,
        .cluster = 1,
        .epoch = 3,
        .run = 0,
        .run_cluster = 0,
        .run_epoch = 0,
    }},
};
