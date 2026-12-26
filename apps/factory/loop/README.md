# apps/factory/loop

The loop takes one ticket after the other through the factory without a person beside it: start a run, follow it, have the patch read, publish it, bring
the pull request into the merge queue. It talks to the factory only through the tools a person has too (`apps/factory/launch/factory-call`).

This page is the contract. The program comes with the next change; until then a script outside of the repository does the work by the same table.

## What it does with each ending

| How a run ends | Next | Counts as a failure |
|---|---|---|
| a finished patch | it waits for a reader | no |
| the limit of the agent's account is reached | all starts rest for an hour, then the same ticket again; after 40 times in a row the ticket is set aside | only the last time |
| the sign-in of the agent is refused | again after 15 minutes, three times; then the whole loop stops | no |
| the network, the model's service or a program around the run failed | again after 5, 10, 20, 40 and 80 minutes; then the ticket is set aside | only the last time |
| the factory was restarted under it | again at once, three times; then the ticket is set aside | only the last time |
| the agent failed, ran out of time, changed nothing, or its patch was refused | once more from the start, whichever of the four it was; then the ticket is set aside | yes |
| a key is in the patch | the ticket is set aside | yes |
| the issue cannot be used | the ticket is set aside | no |
| a person stopped it, threw it away, closed the pull request or changed its branch | the ticket is set aside and never taken again by itself | no |
| the reader said no | the same run goes on with the reader's words, at most three readings | only the last time |
| the pull request conflicts with main | it is closed, a new run on today's main, twice | no |
| the required check is red | the failed jobs once more; then the ticket is set aside and the pull request stays open | only the last time |
| an ending with no line here | the ticket is set aside | yes |

## What always holds

- **A reader's yes counts for one digest.** Before the press the patch is looked at again; another one is never published.
- **A change of a protected file is never published by the loop.** `tools/guard` says which files these are, by the list from before the change.
- **It starts nothing** while a stop is set, below the limits for disk and memory, over its number of runs in 24 hours, when four finished patches wait, or
  when an issue has the mark of somebody else.
- **It stops by itself** when four of the last six pieces failed. Only a person lets it go on.
- **A restart starts nothing twice:** what it wants is written down before it asks, and after a start it looks at the factory's own list of runs first.
