# lib/fmt/said: the form of the words an agent leaves

Two stored forms (#302), little endian, each with a mark of its own first. Pure; every reader checks sizes before use.

- **The list** goes into the host program: the mark, the number of chunks, whether all are listed, whether the end is among them, and the hashes of
  the stdout chunks in order, at most the last 240.
- **The words** come out of it: the facts (28 bytes: sizes, counts, state of the message, whether the output was read whole), the message, at most
  12,000 bytes, and at most the last 200 commands, each with exit code, time, size and at most 240 bytes of its text. Together at most 61,440 bytes.
