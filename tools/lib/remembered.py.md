# remembered.py

What [`check.py`](../check.py.md) knows about files and passes.

- **`Checkout`**: a working tree's files by content, from `git ls-files`, `git status` and `git hash-object`. A changed or new file has the
  id git will give it, so a pass counts before and after the commit. `sign(kind, path)` is a text that changes with a path: `r` its content,
  `a` whether it is there and how large, `l` a folder's names, `t` everything below a folder, `g` the state of the repository. A file git
  ignores (a built program) is hashed, one outside the checkout signed by size and time.
- **`Reach`**: what a program that cannot be traced may read, from the paths and modules its command and scripts name, looked up in the
  checkout. It says too much rather than too little. Also the first guess for a test that has never run.
- **`Memory`**: `checks.sqlite`, the newest 12 passes of each check, each with its signed inputs and the state of the tools
  (`tools_state`). A damaged file is put aside and begun again.

Raise `FORMAT` when what is traced or signed changes: passes from before then no longer count.
