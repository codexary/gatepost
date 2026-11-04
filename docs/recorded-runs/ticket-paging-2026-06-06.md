# Ticket list paging, 2026-06-06

- Run by: Noah Williams
- Commit: `37e7c4826c114b213fb3279db3648c2c88ee3c59` (`docs(perf): record constrained stadium reload and paging`)
- Commands, from the repository root: `sh scripts/ticket-paging.sh`
- Environment: Docker Desktop on an Apple silicon host
- Output: the output of `sh scripts/ticket-paging.sh` (first of three runs): the unlimited run, then the run under a 32 MiB memory limit.

The `uname` output lines are left out.
省去 `uname` 输出行。

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Release"

-- Configuring done (0.1s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/release
ninja: no work to do.
max
phase,ms,minor,major,checksum
cold_sparse,113.591,2,1954,138734
steady_sparse,0.035,0,0,138734
full_scan,27.240,1005,487,35500000
steady_full,3.336,0,0,35500000
steady_full,2.752,0,0,35500000
steady_full,2.603,0,0,35500000
steady_full,2.693,0,0,35500000
steady_full,2.759,0,0,35500000
33554432
phase,ms,minor,major,checksum
cold_sparse,117.334,2,1954,138734
steady_sparse,0.031,0,0,138734
full_scan,64.813,1020,488,35500000
steady_full,21.006,568,2,35500000
steady_full,27.465,977,487,35500000
steady_full,34.349,977,487,35500000
steady_full,17.389,483,300,35500000
steady_full,17.226,483,300,35500000
```
