# Words

`:` starts a definition and `;` ends it. A name can hold any character but a space: `n*n`, `?DO` and `.LINE` are good names.

Small words are cheap: pkforth puts the code of `SQUARED` where it is used, without a call. Set **Options / Optimise** to *Not at all* to see the calls come back.
