# till.orders

Decides every ask about an order and answers it once. It keeps 64 orders with up to 20 lines and 8 payments each. A closed order stays until a new one needs its place; the one with the smallest number goes first.

The rules it keeps:
- **R1** The payments never add up to more than the price. `pay` refuses more than the rest, `remove_line` refuses a line whose price is already held.
- **R2** An order with an open payment does not close.
- **R3** A closed order never changes; `judge` checks this in one place for every act.
- **R4** Only a payment in the state PAID goes back, whole, and once.

*Held* money is the sum of open, paid and unknown payments. A payment with an unknown end counts, because the money may have been taken. Refused payments and money given back do not count.

Giving money back is a record of the shop. No request goes to the payment service.

A change is one record before the answer in the same step. The folds do not judge what an ask may do; they only leave out stored records that would break the tables: number 0, an unknown good, an amount out of range, a full table. `src/orders_rules.c` has the goods and the sums, `src/orders_on.c` the acts, `src/orders_fold.c` the folds. The rules are tested in `systems/demo_shop/system/tests`.
