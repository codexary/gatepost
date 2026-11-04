# Ticket reload memory churn, 2026-05-09

- Run by: Noah Williams
- Commit: `d43a632c49c4f38480d8958f485b7d20dbf2b73a` (`docs(perf): record pinned CPU sync latency and quota limits`)
- Commands, from the repository root: `cc -I libgate -g -std=c17 -Wall -Wextra -Wpedantic -Werror tools/memory_churn.c libgate/tickets.c -o build/churn/memory_churn`, then `build/churn/memory_churn 21 30000`; in the build container; `tools/memory_churn.c` is compiled against `libgate/tickets.c` of the commit below without being committed
- Output: the output of `build/churn/memory_churn 21 30000` (21 reload cycles).

The output lines are shown as printed.
输出各行照原样列出。

```text
cycle,count,rss_kb,arena_kb,used_kb,free_kb
0,30000,3256,132,5,126
1,10000,1984,132,6,125
2,20000,2564,3260,2086,1173
3,30000,4472,5340,2086,3253
4,10000,2452,1180,1046,133
5,20000,3604,4300,2086,2213
6,30000,5508,5340,2086,3253
7,10000,2452,1180,1046,133
8,20000,3604,4300,2086,2213
9,30000,5508,5340,2086,3253
10,10000,2452,1180,1046,133
11,20000,3604,4300,2086,2213
12,30000,5508,5340,2086,3253
13,10000,2452,1180,1046,133
14,20000,3604,4300,2086,2213
15,30000,5508,5340,2086,3253
16,10000,2452,1180,1046,133
17,20000,3604,4300,2086,2213
18,30000,5508,5340,2086,3253
19,10000,2452,1180,1046,133
20,20000,3604,4300,2086,2213
```
