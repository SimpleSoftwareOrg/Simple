# lib/ds/originrule

What a run that reads text of strangers may have. Pure: no state, no clock, no text. The caller asks it before `pickrule` chooses
an account, and again before the run takes in a text that makes its worst origin worse.

An origin says who wrote a text: 1 owner, 2 user, 3 the factory's own programs, 4 foreign. Any other number is foreign. These are
the numbers of `worst_origin` in the permanent events, so they never change.

- `originrule_worst(left, right)`: the origin of a result is the worst of everything that went into it. A run starts with the
  origin of its request and takes in the origin of each text it reads.
- `originrule_logins(origin)`: the set of allowed logins, 1 subscription and 2 prepaid key, as in `pickrule_question.logins`.
  Foreign text gets a prepaid key only, never a subscription, also when nothing else is free. Then the run waits (R17).
- `originrule_may(question)`: yes, or the first reason that holds:

| Answer | When |
|---|---|
| `NO_LOGIN` | the kind of login is not known |
| `ALL_THREE` | foreign text, protected content and a way to send or change something outside. Any two of them are allowed |
| `NEEDS_KEY` | foreign text and a subscription: ask again with a prepaid key |

A patch that somebody else checks before it lands is no way to the outside (`ORIGINRULE_OUTSIDE_CHECKED`). Content or a way that is
not known counts as there. With several ways the caller gives the strongest.

- `originrule_agreed(origin, yes)`: only the yes of the owner or a user to exactly this text makes an origin better, and then it is
  the origin of that person. `shown` is the SHA-256 of the text the person saw, `text` of the text that is used now; 32 zero bytes
  mean not known. The caller proves that it was a person. Ask it for **one** text, before that text goes into `originrule_worst`,
  never for the worst origin of a run: a yes to one text says nothing about the others the run has read.

Finding hidden orders in a text, choosing an account and counting use are not here.

`originrule_test` has a table of every case of `originrule_may`; `originrule_fuzz` compares any numbers with a second computation.
