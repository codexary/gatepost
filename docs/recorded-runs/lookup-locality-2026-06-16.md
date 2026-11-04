# Ticket lookup locality, 2026-06-16

- Run by: Mateo Rossi
- Commit: `045536b2b1b7fc6447fdcad9d1ef07c09b51d565` (`revert(gated): keep binary search for mapped tickets`)
- Commands, from the repository root: `sh scripts/lookup-locality.sh`
- Environment: Docker Desktop on an Apple silicon host
- Output: the output of `sh scripts/lookup-locality.sh` (first of three runs).

The `uname` output lines and build progress lines are left out.
省去 `uname` 输出行和编译进度行。

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Release"

-- The C compiler identification is GNU 12.2.0
-- Detecting C compiler ABI info
-- Detecting C compiler ABI info - done
-- Check for working C compiler: /usr/bin/cc - skipped
-- Detecting C compile features
-- Detecting C compile features - done
-- Performing Test CMAKE_HAVE_LIBC_PTHREAD
-- Performing Test CMAKE_HAVE_LIBC_PTHREAD - Success
-- Found Threads: TRUE
-- Found Python3: /usr/bin/python3.11 (found version "3.11.2") found components: Interpreter
-- Configuring done (0.3s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/release
array,operations=50000,repetitions=30,p50_ns=172.5,p95_ns=325.2,p99_ns=340.1,checksum=192928599448
hash,operations=50000,repetitions=30,p50_ns=83.0,p95_ns=103.5,p99_ns=108.2,checksum=192928599448
22,524,041 (100.0%) 1,674,392 (100.0%) 1,615,044 (100.0%)  PROGRAM TOTALS
  140,000 ( 0.62%)       0                0           ???:array_find.isra.0
21,210,835 (100.0%) 1,562,123 (100.0%) 1,555,876 (100.0%)  PROGRAM TOTALS
  615,104 ( 2.90%)  22,260 ( 1.42%)  21,412 ( 1.38%)  ???:hash_find
Error:
No permission to enable dTLB-load-misses event.
```
