## Write this / not that (only what a check refuses today; ratchet = tools/debtcheck.sh, new findings only)
| Write | Not | Refused by |
|---|---|---|
| uint32_t, int64_t, size_t | int, long, unsigned | ratchet plain-integer-type |
| one width from end to end | implicit narrowing or sign change | -Werror -Wconversion -Wsign-conversion |
| types that need no cast (the pinned build gate has no rt/conv.h) | a new narrowing cast | ratchet unchecked-narrowing-cast |
| memcpy | a cast to another pointer type | ratchet pointer-cast |
| unsigned char for arithmetic | arithmetic on plain char | ratchet plain-char-arithmetic |
| one side effect per statement | two, or one in a condition | ratchet multiple-side-effects, side-effect-in-condition |
| the caller's memory | VLA, a frame over 512 bytes | -Wvla, -Wframe-larger-than=512 |
| a loop | recursion | ratchet recursion |
| call the function that exists, or static | a second external function of one name | ratchet duplicate-definition |
| functions of 20 lines, 4 parameters, nesting 3, complexity 10 | longer ones | tools/evlimits.py (paths in tools/evscopes.toml) |
| names of 3 letters or more, no comments, no macros | i, n, //, #define | tools/evlimits.py (same paths) |
| files of 500 lines, packages of 2000 code lines | larger | tools/evlimits.py, tools/evborders.py |
| the libraries evscopes.toml lets your kind of code use | any other lib/ dependency | tools/evborders.py |
| tagged typedef struct name | untagged struct or union typedef | tools/tagtypedefs.py --check |

AGENTS.md also requires: no allocation ever (rule 1), and only events between the modules of a system (rule 4).
