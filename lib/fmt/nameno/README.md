# lib/fmt/nameno: the number of a name

One rule for all, so that two parts that write the same name mean the same number: the first 8 bytes of the SHA-256
of the name (`lib/fmt/sha256`), read with the smallest byte first. Pure: nothing is kept.

| Function | Gives |
|---|---|
| `nameno_of` | the number of a name; 0 is possible |
| `nameno_cause` | the key of a cause: the same, and 0 becomes 1, because 0 means "no key" |
| `nameno_check` | the number of a check: the same, and 0 is refused |
| `nameno_of_digest` | the number of a SHA-256 that is there already |
| `nameno_as_cause`, `nameno_is_check` | the two rules for 0, for a number that is there already |
| `nameno_hex` | 16 small hex digits without an end mark: the first 16 digits of the digest as it is usually printed |

The first three return false for an empty name, a missing pointer or a digest that fails; the number is then 0.
`nameno_of_digest` and `nameno_hex` need a real pointer.

The bytes of a name count as they are: large and small letters give different numbers. Example:
`simple:lib/ds/checkrule:rule_test` is `0x08a4617f59c2641b`, as hex digits `1b64c2597f61a408`.

Nobody looks here for two names with the same number.

`nameno_zero_test` brings its own `sha256_of`, because no name is known whose digest begins with 8 zero bytes.
