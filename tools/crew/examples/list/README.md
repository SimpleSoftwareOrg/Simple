# The list of the examples for the brief of an agent

`list_examples.py` prints one line for each example: its folder and the first line of its README. So nobody writes a list by hand, and a
new example touches no shared file.

```
python3 -I -B tools/crew/examples/list/list_examples.py ROOT
```

`ROOT` is a checkout. An example is a folder `tools/crew/examples/NN` with two digits; other folders are left out. The first line of its
README is `# ` and at least one word. The same tree gives the same bytes.

Exit 0: printed. Exit 1: wrong call. Exit 2: a README has no first line (each is named), or there is no example; then nothing is printed.

Tests: `python3 -I -B tools/crew/examples/list/tests/test_list_examples.py`. They run by hand and in the shared checkout, not in the
checks of a pull request.
