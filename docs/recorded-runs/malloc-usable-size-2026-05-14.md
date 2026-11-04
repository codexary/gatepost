# malloc usable sizes, 2026-05-14

- Run by: Noah Williams
- Commit: `d2ef7687fc6b01095f4a8253a07e80e06e93440b` (`style(libgate): size memory budget arithmetic explicitly`)
- Commands, from the repository root: `cc -std=c17 -g -Wall -Wextra -Werror usable.c -o usable`, then `./usable`; in the build container; `usable.c` is a few lines of C that print `malloc_usable_size` for 15, 16 and 17-byte requests and is not part of the repository
- Output: the output of `./usable` (glibc 2.36).

The output lines are shown as printed.
输出各行照原样列出。

```text
malloc(15) usable=24
malloc(16) usable=24
malloc(17) usable=24
```
