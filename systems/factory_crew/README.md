# factory_crew: the system `crew`

Agents and the accounts they work on: who may use which account, which run starts now and with which model, what it cost and how
good it was. It decides; it starts no program and judges no code. A system in the application `factory`, not linked yet.

| Part | Scope | Its job | Its events |
|---|---|---|---|
| `work` | 1 | accounts, limits, money, seats, costs, marks, the start and the end of a run | `work/catalog` |
| `talk` | 2 | messages between agents, their questions to a person, who waits for what, the lines a box says | `talk/catalog` |
| `session` | 3 | which files are the session of a run, and how long they are kept | `lib/mod/session/catalog`, later |
| `desk` | 4 | the talk of a person with the factory | `desk/catalog` |

## Borders

- A part speaks with another one by events only. A module reads the state of its own part.
- `work` alone gives a run its account and its model (`work.seat_given`). The other parts ask for it.
- Work on items, machines and memory, sign-in and the touch of a person, landing and notices belong to other systems. Their events come in
  through `foreign`, later.
- A person is a number, never a name or a mail address. A login is a number and a version, never its content.
- A message between agents and the answer to it stand in their events (`talk`). What a person and the factory say to each other in `desk` stands
  in no event of `desk`: that is a stored text, named by its digest. But the words of the tool `talk_say` would stand in `call.asked` and `call.reply`,
  which carry what they are given, unless they are sealed first; see [`desk/catalog`](desk/catalog/README.md).
