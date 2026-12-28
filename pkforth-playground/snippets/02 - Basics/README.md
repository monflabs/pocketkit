# Basics

Forth has two ideas to learn first:

- **The stack.** A number in a program goes on a stack, and words take their arguments from it and leave their results on it: `2 3 +` leaves 5.
- **Words.** A program is made of words, separated by spaces, and `:` defines new ones from those that exist.

The comment after a word's name says what it does to the stack: `( n1 n2 -- sum )` takes two numbers and leaves one.

All the words are in [the guide](https://monflabs.github.io/pocketkit/#/pkforth/05-words).
