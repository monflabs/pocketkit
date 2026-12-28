# CATCH and THROW

`CATCH` runs a word, given by its execution token (`['] SHOW`), and leaves 0 if it came to its end. `n THROW` stops everything up to the last `CATCH`, which leaves n. `0 THROW` does nothing.

After a `THROW`, the stack is as deep as it was before the `CATCH`, but the items the word took may have changed: `TRY` drops the one that `SHOW` was given.
