# lib/sim/tillsim: an imitation of an outside till

For tests and practice: a till that belongs to somebody else and is reached by calls that can be slow, lost, answered twice or
answered late. No network, no address, no paper. It keeps its own books with its own arithmetic (unit prices with five decimals),
so a test can compare it with ours. The same seed and the same calls give the same night.

| Call | What it does |
|---|---|
| `tillsim_ask` | sends one call; answers its number, or 0 when 21 calls are on their way or the kind is unknown |
| `tillsim_take` | the next answer that has arrived by now |
| `tillsim_switch` | the till is off or on again; jobs that waited print when it comes back |
| `tillsim_set_state` | a person at the till, or an oddity: puts a sale into one of the seven states; a printed one cannot be deleted |
| `tillsim_old_sale` | plants a finished sale under a number of ours |
| `tillsim_find`, `tillsim_total` | the truth, for the test |

Calls to the till: open, add, remove, close, look. A look goes by the till's own number or by ours; by ours it sees only normal sales
unless `all_states` is set, and says how many hits there were.

**Faults.** `next_fault` plants one for the next call it fits; `one_in[fault]` lets it happen by chance.

| Fault | What happens |
|---|---|
| slow | done at once, the answer 3 to 9 s later |
| lost call | never arrives |
| lost answer | done, nobody hears of it |
| doubled answer | done once, answered twice within 10 s |
| late answer | done at once, the answer 20 to 40 s later |
| prints late | the closing waits a minute, then prints |
| no number | printed; the look shows a time but neither receipt number nor device (`hides_number`) |
| card refused | the closing is refused, the sale stays open |

**Limits:** 512 sales, 80 lines, a price of at most 999,999.99, 20 calls in 5 seconds (the next is answered "too many"), 64 answers waiting to be taken.

**What is known and what is a guess.** From the maker's manual: the calls, the seven states, the rule about normal sales, 20 calls in
5 seconds. A guess, taken as the worst case: a second closing prints a second receipt; a refused card leaves the sale open; two sales
may carry one number; the state of a sale that a call opened; every waiting time; whether the till rounds each line or the whole sum
(`rounds_once` switches). Nothing here has been compared with a real till.
