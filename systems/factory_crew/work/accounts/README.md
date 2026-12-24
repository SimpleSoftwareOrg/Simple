# work.accounts

The accounts of the crew (#1251): each belongs to one person, who alone lends it, sets its goal, binds it and
closes it. A pure module: no I/O, no memory of its own, no sign-in, no limits, no choice of an account.
It is not linked into a program yet.

| Part | Content |
|---|---|
| handles | `crew.asked` 1 to 11, `crew.seat_asked`, `clock.tick`, `rt.started` |
| emits | `crew.account_added`, `account_changed`, `account_lent`, `account_bound`, `vendor_rule`, `answered`, `clock.wake` |
| book | 64 accounts, 256 loans, 256 bindings, 16 vendor rules, the 256 youngest goals; 31,696 bytes |
| scratch | the same size: the book as this step leaves it |

- **Owners of the factory** come from the program that links the module, in `factory_owners` of the initial state.
- **Refusals.** Not the owner of the account, or no such account: `not yours`. A program asks for a person: `not agreed`.
  An own account that is closed: `not found`. Requests 12 to 20 belong to other modules and get no answer here.
- **A new account** starts with goal 1000, reserve 50, 1 run at once, no loan; its number is that of the `crew.asked`,
  also given in `made`. It works for the factory itself only when its owner says so in the request.
  A login of another person is `not yours`; a login that is already in an open account is `bad value`.
- **A loan** holds while `now < until_us`, 0 is no end. The same account, person and goal again replaces the loan.
  The tick only clears the row; `accounts_may_use` asks the time itself.
- **Bindings** hold for one goal, person and vendor. Under the rule `never` a goal stays with its bound account while
  that is open; a goal without a binding counts as bound to the oldest open account of that person and vendor.
- **My next goal** is a binding with goal 0. The first seat asked for a goal of that person that the book has not seen
  uses it up. Talks and the factory's own work do not count, and a goal with a binding of its own leaves it waiting.
- **Seen goals.** Goals are log numbers. The book holds the 256 highest it has seen and the highest it had to drop; every
  goal up to that one counts as seen. So a goal that ran may wait behind any number of others and changes nothing.
  An old goal whose first seat comes that late counts as seen too, and leaves "my next goal" waiting.
- **Full.** The 65th account, 257th loan or 17th vendor is `full`. A closed account keeps its row until its place is
  needed, the oldest first. A binding gives its place up after 35 days without a seat of its person for its goal, the
  longest unused first. One used at an unknown time stays until it is used again.
