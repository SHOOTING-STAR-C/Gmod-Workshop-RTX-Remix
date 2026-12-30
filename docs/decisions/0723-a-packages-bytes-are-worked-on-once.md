# 0723 A package's bytes are worked on once

Status: proposed 2026-12-30.

## Why

Building packages took as much of our time as the work itself. An import of the renderer compressed 723 MB on one processor for five to ten minutes,
again in every branch. A build read the 3.5 GB of unpacked inputs to hash them, copied them twice, read them twice for the archive's checksums and
once more for its hash. After a failed upload the next hook built all of it again, and so did the first hook after a package had been tried on a
branch with the same content.

## Decision

1. **Large files are compressed in blocks of 32 MiB side by side** and stored as one ordinary xz stream. Every reader, older checkouts too, unpacks it to
   the same bytes. On 192 MB of the renderer blocks of 24 MiB made it 0.6 % larger, 64 MiB 0.1 %.
2. **Content that is stored already is not compressed again.** The import looks through the indexes of all worktrees and takes the stored file from
   there or from Git LFS's store, after checking its hash and unpacking it once.
3. **An unpacked file is hashed again only after a change.** The change time of NTFS counts, which moves with every write, also when a tool puts the
   time of the last write back.
4. **The archive is packed from links**, each file hashed against its manifest once, several at a time, and the archive's own hash is counted while it
   is written.
5. **A finished package counts for every checkout** while its inputs are the same: committed, checked by `nlctl`, the file's bytes compared, its
   version newer than the item's. The package that was tried is the one that goes up.

Every check the build made is still made: each input against its index, each packed file against its manifest, `nlctl` on the folder and the archive,
the inputs compared before and after.

## What else was considered

- **A faster preset or zstd:** preset 3 takes a fifth of the time and 27 % more of the Git LFS quota, which nothing ever frees.
- **Preset 9:** 1 % smaller, 40 % more time, 700 MB of memory a block.
- **Keeping each built part:** 3.5 GB in every checkout to save the ten seconds the parts take. They are built side by side instead.
