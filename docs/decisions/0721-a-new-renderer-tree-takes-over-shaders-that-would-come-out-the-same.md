# 0721. A new renderer tree takes over the shaders that would come out the same

- **Status** Proposed 2026-12-30. Part of the user's order for a more efficient test and build procedure.
- **Scope** [`runtime/seed_shaders.py`](../../runtime/seed_shaders.py.md), new, and the option `-ShadersFrom` of
  [`runtime/build_runtime.ps1`](../../runtime/build_runtime.ps1.md). No runtime patch, nothing the package ships.

## Context

- Each renderer topic has a source tree of its own. The first build of a tree compiles 744 shaders and then the C++. The
  shaders are most of it: the compiler works about 12 seconds on each, which keeps 32 threads busy for 5 to 6 minutes, and
  a computer with other work for much longer. The C++ takes 3 minutes with 16 jobs.
- Most new trees start from a commit that is built somewhere else already.
- On 30 December 2026 two trees were filled by copying the shaders of a tree at the same commit. The build took 3 minutes
  instead of 18. But the lists of inputs that belong to the shaders name absolute paths, and the copies still named the
  first tree's files in the spelling `slangc` uses, with doubled backslashes. The build compared 736 of 744 shaders with
  another tree's sources, so an edited include in their own tree would not have been compiled, without a word.
- Do the outputs depend on the folder they are made in? Compared were eight trees that were built separately, on two drives,
  at seven commits: 2,346 pairs of shaders with equal inputs, 551 different ones of today's 744. All pairs are equal byte
  for byte, code and header. 60 more were compiled in another folder and are equal too.

## Decision

1. **A shader is taken over by the content of what it is made from, not by the commit.** Every file its list names has the
   same bytes in both trees, the compilers with their libraries, the scripts and the arguments are the same, and the other
   tree's output is up to date there. Everything else is compiled. When something cannot be checked, nothing is taken and the
   build is a full one.
2. **A few are compiled first and compared.** One different byte, and nothing is taken over.
3. **The lists are written for the new tree** and all files get the time at which the check began, so the build notices every
   later edit.
4. **Never for a DLL that is stored.** `-ShadersFrom` needs `-NoImport`. What was taken over is remembered in the build folder,
   and an importing build deletes it first and compiles it itself. The comparisons speak for equality, but no check here can
   tell that the other tree is in order in every respect: a source file put back with an old time looks compiled and is not. A
   stored DLL goes to every player and is recorded as what this repository builds. A clean compile of its shaders costs some
   minutes, seldom.

## Alternatives

- **A shader cache keyed by content for all trees.** More gain when shaders change back and forth, but the fork's script
  would have to be changed for it, for every branch at once.
- **Allowing the import after comparing all shaders.** That is a full build.

## Consequences

- All 744 shaders are taken over in 10 to 16 seconds, the comparison included. Trees of another commit still give what is
  equal: 84 of 744 between two commits of one day that differ in four shader files, one of which most shaders include.
- Only whole trees that stand where they were configured can give shaders. A tree filled by a plain copy cannot, and the
  reason is printed.
- The renderer's own shaders of the Enhanced sky (`numos_spirv`, `numos_lower_spirv`) are steps of their own and are compiled
  as before.
