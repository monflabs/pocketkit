# The stack

| Word | Stack | |
|---|---|---|
| `DUP` | `( x -- x x )` | copy the top item |
| `DROP` | `( x -- )` | forget it |
| `SWAP` | `( a b -- b a )` | exchange the top two |
| `OVER` | `( a b -- a b a )` | copy the second |
| `ROT` | `( a b c -- b c a )` | bring the third on top |

Look at the **Assembly** tab: many of these words cost nothing. pkforth follows the items at compile time, and only moves those that must move.
