# Test suite runs

Runs of the debug test suite, one section per run, each on the commit it tested. Commands run from the repository root.

Build progress lines are left out.
省去编译进度行。

## 2026-03-24

- Run by: Noah Williams
- Commit tested: `478c07f901f29d96537621eb4e16c040f1687867` (`style(repo): remove README trailing whitespace`)
- Command: `./scripts/dev.sh test debug`; only the result lines of `ctest` were kept from this run

```text
1/4 Test #1: tickets ..........................   Passed    0.00 sec
2/4 Test #2: device ...........................   Passed    2.56 sec
3/4 Test #3: logging ..........................   Passed    0.03 sec
4/4 Test #4: supervisor .......................   Passed    0.60 sec
100% tests passed, 0 tests failed out of 4
Total Test time (real) =   3.21 sec
```

## 2026-04-03

- Run by: Noah Williams
- Commit tested: `9d93dade39bd005902db086ec5b5ea4945b0a8b0` (`docs(quick-start): show observed decision and daemon log lines`)
- Command: `./scripts/dev.sh test debug`; only the result lines of `ctest` were kept from this run

```text
1/7 Test #1: tickets ..........................   Passed    0.00 sec
2/7 Test #2: device ...........................   Passed    2.57 sec
3/7 Test #3: logging ..........................   Passed    0.03 sec
4/7 Test #4: supervisor .......................   Passed    0.60 sec
5/7 Test #5: hub_integration ..................   Passed    0.44 sec
6/7 Test #6: operator_logs ....................   Passed    0.03 sec
7/7 Test #7: hub_link_logs ....................   Passed    3.63 sec
100% tests passed, 0 tests failed out of 7
Total Test time (real) =   7.31 sec
```

## 2026-04-21

- Run by: Noah Williams
- Commit tested: `cc078d1a8d376994541a95045ffa8e67eb0d0642` (`fix(gate-hub): keep worker state live through shutdown`)
- Command: `./scripts/dev.sh test debug`

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Debug"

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
-- Configuring done (1.2s)
-- Generating done (0.1s)
-- Build files have been written to: /src/build/debug
Test project /src/build/debug
      Start  1: admission
 1/11 Test  #1: admission ........................   Passed    2.88 sec
      Start  2: lock_order
 2/11 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: tickets
 3/11 Test  #3: tickets ..........................   Passed    0.00 sec
      Start  4: device
 4/11 Test  #4: device ...........................   Passed    2.62 sec
      Start  5: logging
 5/11 Test  #5: logging ..........................   Passed    0.08 sec
      Start  6: supervisor
 6/11 Test  #6: supervisor .......................   Passed    0.63 sec
      Start  7: hub_integration
 7/11 Test  #7: hub_integration ..................   Passed    0.45 sec
      Start  8: operator_logs
 8/11 Test  #8: operator_logs ....................   Passed    0.04 sec
      Start  9: hub_link_logs
 9/11 Test  #9: hub_link_logs ....................   Passed    3.64 sec
      Start 10: metrics_failure
10/11 Test #10: metrics_failure ..................   Passed    0.03 sec
      Start 11: hub_shutdown
11/11 Test #11: hub_shutdown .....................   Passed    0.03 sec

100% tests passed, 0 tests failed out of 11

Total Test time (real) =  10.42 sec
```

## 2026-05-01

- Run by: Noah Williams
- Commit tested: `d43a632c49c4f38480d8958f485b7d20dbf2b73a` (`docs(perf): record pinned CPU sync latency and quota limits`)
- Command: `./scripts/dev.sh test debug`

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Debug"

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
-- Configuring done (0.4s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/debug
Test project /src/build/debug
      Start  1: admission
 1/14 Test  #1: admission ........................   Passed    1.94 sec
      Start  2: lock_order
 2/14 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: tickets
 3/14 Test  #3: tickets ..........................   Passed    0.00 sec
      Start  4: device
 4/14 Test  #4: device ...........................   Passed    2.57 sec
      Start  5: logging
 5/14 Test  #5: logging ..........................   Passed    0.03 sec
      Start  6: supervisor
 6/14 Test  #6: supervisor .......................   Passed    0.62 sec
      Start  7: hub_integration
 7/14 Test  #7: hub_integration ..................   Passed    0.46 sec
      Start  8: operator_logs
 8/14 Test  #8: operator_logs ....................   Passed    0.04 sec
      Start  9: hub_link_logs
 9/14 Test  #9: hub_link_logs ....................   Passed    3.63 sec
      Start 10: metrics_failure
10/14 Test #10: metrics_failure ..................   Passed    0.02 sec
      Start 11: hub_shutdown
11/14 Test #11: hub_shutdown .....................   Passed    0.02 sec
      Start 12: sync_pending
12/14 Test #12: sync_pending .....................   Passed    0.12 sec
      Start 13: sync_reap
13/14 Test #13: sync_reap ........................   Passed    0.05 sec
      Start 14: sync_empty
14/14 Test #14: sync_empty .......................   Passed    0.01 sec

100% tests passed, 0 tests failed out of 14

Total Test time (real) =   9.53 sec
```

## 2026-05-19

- Run by: Noah Williams
- Commit tested: `1cd515860a1daf93cbb2aea4df5de23949efe01c` (`docs(perf): refresh ticket arena memory run`)
- Command: `cmake --preset debug && cmake --build --preset debug && ctest --preset debug --output-on-failure`

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Debug"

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
-- Configuring done (0.4s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/debug
Test project /src/build/debug
      Start  1: admission
 1/15 Test  #1: admission ........................   Passed    1.68 sec
      Start  2: lock_order
 2/15 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: tickets
 3/15 Test  #3: tickets ..........................   Passed    0.00 sec
      Start  4: ticket_budget
 4/15 Test  #4: ticket_budget ....................   Passed    0.00 sec
      Start  5: device
 5/15 Test  #5: device ...........................   Passed    2.60 sec
      Start  6: logging
 6/15 Test  #6: logging ..........................   Passed    0.03 sec
      Start  7: supervisor
 7/15 Test  #7: supervisor .......................   Passed    0.62 sec
      Start  8: hub_integration
 8/15 Test  #8: hub_integration ..................   Passed    0.43 sec
      Start  9: operator_logs
 9/15 Test  #9: operator_logs ....................   Passed    0.03 sec
      Start 10: hub_link_logs
10/15 Test #10: hub_link_logs ....................   Passed    3.64 sec
      Start 11: metrics_failure
11/15 Test #11: metrics_failure ..................   Passed    0.03 sec
      Start 12: hub_shutdown
12/15 Test #12: hub_shutdown .....................   Passed    0.02 sec
      Start 13: sync_pending
13/15 Test #13: sync_pending .....................   Passed    0.12 sec
      Start 14: sync_reap
14/15 Test #14: sync_reap ........................   Passed    0.05 sec
      Start 15: sync_empty
15/15 Test #15: sync_empty .......................   Passed    0.01 sec

100% tests passed, 0 tests failed out of 15

Total Test time (real) =   9.29 sec
```

## 2026-06-16

- Run by: Noah Williams
- Commit tested: `045536b2b1b7fc6447fdcad9d1ef07c09b51d565` (`revert(gated): keep binary search for mapped tickets`)
- Command: `./scripts/dev.sh test debug`

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Debug"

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
-- Configuring done (0.4s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/debug
Test project /src/build/debug
      Start  1: admission
 1/16 Test  #1: admission ........................   Passed    1.87 sec
      Start  2: lock_order
 2/16 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: tickets
 3/16 Test  #3: tickets ..........................   Passed    0.00 sec
      Start  4: ticket_budget
 4/16 Test  #4: ticket_budget ....................   Passed    0.00 sec
      Start  5: device
 5/16 Test  #5: device ...........................   Passed    2.58 sec
      Start  6: logging
 6/16 Test  #6: logging ..........................   Passed    0.03 sec
      Start  7: supervisor
 7/16 Test  #7: supervisor .......................   Passed    0.61 sec
      Start  8: hub_integration
 8/16 Test  #8: hub_integration ..................   Passed    0.45 sec
      Start  9: operator_logs
 9/16 Test  #9: operator_logs ....................   Passed    0.03 sec
      Start 10: hub_link_logs
10/16 Test #10: hub_link_logs ....................   Passed    3.64 sec
      Start 11: metrics_failure
11/16 Test #11: metrics_failure ..................   Passed    0.03 sec
      Start 12: hub_shutdown
12/16 Test #12: hub_shutdown .....................   Passed    0.02 sec
      Start 13: sync_pending
13/16 Test #13: sync_pending .....................   Passed    0.13 sec
      Start 14: sync_reap
14/16 Test #14: sync_reap ........................   Passed    0.05 sec
      Start 15: sync_empty
15/16 Test #15: sync_empty .......................   Passed    0.01 sec
      Start 16: mapped_reload
16/16 Test #16: mapped_reload ....................   Passed    0.57 sec

100% tests passed, 0 tests failed out of 16

Total Test time (real) =  10.04 sec
```

## 2026-07-04

- Run by: Mateo Rossi
- Commit tested: `c03cf62327d55ae0c8b7bfae8e45776534dc2a58` (`docs(adr): route the venue lab across explicit subnets`)
- Command: `cmake --preset debug && cmake --build --preset debug && ctest --preset debug --output-on-failure`

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Debug"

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
-- Configuring done (0.2s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/debug
Test project /src/build/debug
      Start  1: admission
 1/16 Test  #1: admission ........................   Passed    1.32 sec
      Start  2: lock_order
 2/16 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: tickets
 3/16 Test  #3: tickets ..........................   Passed    0.00 sec
      Start  4: ticket_budget
 4/16 Test  #4: ticket_budget ....................   Passed    0.00 sec
      Start  5: device
 5/16 Test  #5: device ...........................   Passed    2.62 sec
      Start  6: logging
 6/16 Test  #6: logging ..........................   Passed    0.03 sec
      Start  7: supervisor
 7/16 Test  #7: supervisor .......................   Passed    0.62 sec
      Start  8: hub_integration
 8/16 Test  #8: hub_integration ..................   Passed    2.33 sec
      Start  9: operator_logs
 9/16 Test  #9: operator_logs ....................   Passed    0.03 sec
      Start 10: hub_link_logs
10/16 Test #10: hub_link_logs ....................   Passed    4.25 sec
      Start 11: metrics_failure
11/16 Test #11: metrics_failure ..................   Passed    0.02 sec
      Start 12: hub_shutdown
12/16 Test #12: hub_shutdown .....................   Passed    0.02 sec
      Start 13: sync_pending
13/16 Test #13: sync_pending .....................   Passed    0.13 sec
      Start 14: sync_reap
14/16 Test #14: sync_reap ........................   Passed    0.05 sec
      Start 15: sync_empty
15/16 Test #15: sync_empty .......................   Passed    0.02 sec
      Start 16: mapped_reload
16/16 Test #16: mapped_reload ....................   Passed    0.81 sec

100% tests passed, 0 tests failed out of 16

Total Test time (real) =  12.27 sec
```

## 2026-07-10

- Run by: Noah Williams
- Commit tested: `2fc51e37377680f412b43757bb1d1fd4692bdce6` (`docs(adr): refresh the data-centre address`)
- Command: `./scripts/dev.sh test debug`

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Debug"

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
-- Configuring done (0.2s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/debug
Test project /src/build/debug
      Start  1: admission
 1/18 Test  #1: admission ........................   Passed    1.17 sec
      Start  2: lock_order
 2/18 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: tickets
 3/18 Test  #3: tickets ..........................   Passed    0.00 sec
      Start  4: ticket_budget
 4/18 Test  #4: ticket_budget ....................   Passed    0.00 sec
      Start  5: dc_dns_state
 5/18 Test  #5: dc_dns_state .....................   Passed    0.00 sec
      Start  6: device
 6/18 Test  #6: device ...........................   Passed    2.58 sec
      Start  7: logging
 7/18 Test  #7: logging ..........................   Passed    0.03 sec
      Start  8: supervisor
 8/18 Test  #8: supervisor .......................   Passed    0.61 sec
      Start  9: hub_integration
 9/18 Test  #9: hub_integration ..................   Passed    2.05 sec
      Start 10: operator_logs
10/18 Test #10: operator_logs ....................   Passed    0.03 sec
      Start 11: hub_link_logs
11/18 Test #11: hub_link_logs ....................   Passed    4.26 sec
      Start 12: metrics_failure
12/18 Test #12: metrics_failure ..................   Passed    0.03 sec
      Start 13: hub_shutdown
13/18 Test #13: hub_shutdown .....................   Passed    0.02 sec
      Start 14: sync_pending
14/18 Test #14: sync_pending .....................   Passed    0.13 sec
      Start 15: sync_reap
15/18 Test #15: sync_reap ........................   Passed    0.05 sec
      Start 16: sync_empty
16/18 Test #16: sync_empty .......................   Passed    0.01 sec
      Start 17: mapped_reload
17/18 Test #17: mapped_reload ....................   Passed    0.84 sec
      Start 18: dc_dns_failure
18/18 Test #18: dc_dns_failure ...................   Passed    0.03 sec

100% tests passed, 0 tests failed out of 18

Total Test time (real) =  11.87 sec
```

## 2026-07-24

- Run by: Noah Williams
- Commit tested: `a3c3ed20421636f1aec9e958ca3cd181fc92ef4d` (`docs(adr): submit offline gate alerts through the venue mail service`)
- Command: `./scripts/dev.sh test debug`

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Debug"

-- The C compiler identification is GNU 12.2.0
-- Detecting C compiler ABI info
-- Detecting C compiler ABI info - done
-- Check for working C compiler: /usr/bin/cc - skipped
-- Detecting C compile features
-- Detecting C compile features - done
-- Performing Test CMAKE_HAVE_LIBC_PTHREAD
-- Performing Test CMAKE_HAVE_LIBC_PTHREAD - Success
-- Found Threads: TRUE
-- Found CURL: /usr/lib/aarch64-linux-gnu/libcurl.so (found version "7.88.1")
-- Found Python3: /usr/bin/python3.11 (found version "3.11.2") found components: Interpreter
-- Configuring done (0.3s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/debug
Test project /src/build/debug
      Start  1: admission
 1/19 Test  #1: admission ........................   Passed    1.38 sec
      Start  2: lock_order
 2/19 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: tickets
 3/19 Test  #3: tickets ..........................   Passed    0.00 sec
      Start  4: ticket_budget
 4/19 Test  #4: ticket_budget ....................   Passed    0.00 sec
      Start  5: dc_dns_state
 5/19 Test  #5: dc_dns_state .....................   Passed    0.00 sec
      Start  6: device
 6/19 Test  #6: device ...........................   Passed    2.63 sec
      Start  7: logging
 7/19 Test  #7: logging ..........................   Passed    0.02 sec
      Start  8: supervisor
 8/19 Test  #8: supervisor .......................   Passed    0.62 sec
      Start  9: hub_integration
 9/19 Test  #9: hub_integration ..................   Passed    1.83 sec
      Start 10: operator_logs
10/19 Test #10: operator_logs ....................   Passed    0.03 sec
      Start 11: hub_link_logs
11/19 Test #11: hub_link_logs ....................   Passed    4.26 sec
      Start 12: metrics_failure
12/19 Test #12: metrics_failure ..................   Passed    0.02 sec
      Start 13: hub_shutdown
13/19 Test #13: hub_shutdown .....................   Passed    0.02 sec
      Start 14: sync_pending
14/19 Test #14: sync_pending .....................   Passed    0.13 sec
      Start 15: sync_reap
15/19 Test #15: sync_reap ........................   Passed    0.04 sec
      Start 16: sync_empty
16/19 Test #16: sync_empty .......................   Passed    0.02 sec
      Start 17: mapped_reload
17/19 Test #17: mapped_reload ....................   Passed    0.81 sec
      Start 18: dc_dns_failure
18/19 Test #18: dc_dns_failure ...................   Passed    0.02 sec
      Start 19: mail_alert
19/19 Test #19: mail_alert .......................   Passed    4.23 sec

100% tests passed, 0 tests failed out of 19

Total Test time (real) =  16.08 sec
```

## 2026-08-03

- Run by: Noah Williams
- Commit tested: `43efa92b2c0124966709efb68daf9051012e67a5` (`test(http): expose integrity, install, and metrics gaps`)
- Command: `ctest --preset debug` after `cmake --preset debug && cmake --build --preset debug` in the build container

```text
Test project /src/build/debug
      Start  1: admission
 1/21 Test  #1: admission ........................   Passed    1.46 sec
      Start  2: lock_order
 2/21 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: tickets
 3/21 Test  #3: tickets ..........................   Passed    0.00 sec
      Start  4: ticket_budget
 4/21 Test  #4: ticket_budget ....................   Passed    0.00 sec
      Start  5: dc_dns_state
 5/21 Test  #5: dc_dns_state .....................   Passed    0.00 sec
      Start  6: device
 6/21 Test  #6: device ...........................   Passed    2.62 sec
      Start  7: logging
 7/21 Test  #7: logging ..........................   Passed    0.03 sec
      Start  8: supervisor
 8/21 Test  #8: supervisor .......................   Passed    0.61 sec
      Start  9: hub_integration
 9/21 Test  #9: hub_integration ..................   Passed    2.58 sec
      Start 10: operator_logs
10/21 Test #10: operator_logs ....................   Passed    0.03 sec
      Start 11: hub_link_logs
11/21 Test #11: hub_link_logs ....................   Passed    4.25 sec
      Start 12: metrics_failure
12/21 Test #12: metrics_failure ..................   Passed    0.02 sec
      Start 13: hub_shutdown
13/21 Test #13: hub_shutdown .....................   Passed    0.02 sec
      Start 14: sync_pending
14/21 Test #14: sync_pending .....................   Passed    0.13 sec
      Start 15: sync_reap
15/21 Test #15: sync_reap ........................   Passed    0.05 sec
      Start 16: sync_empty
16/21 Test #16: sync_empty .......................   Passed    0.02 sec
      Start 17: mapped_reload
17/21 Test #17: mapped_reload ....................   Passed    0.59 sec
      Start 18: dc_dns_failure
18/21 Test #18: dc_dns_failure ...................   Passed    0.04 sec
      Start 19: mail_alert
19/21 Test #19: mail_alert .......................   Passed    4.41 sec
      Start 20: http_distribution
20/21 Test #20: http_distribution ................***Failed    0.07 sec
      Start 21: http_sync_integrity
21/21 Test #21: http_sync_integrity ..............   Passed    0.96 sec

95% tests passed, 1 tests failed out of 21

Total Test time (real) =  17.93 sec

The following tests FAILED:
	 20 - http_distribution (Failed)
Errors while running CTest
Output from these tests are in: /src/build/debug/Testing/Temporary/LastTest.log
Use "--rerun-failed --output-on-failure" to re-run the failed cases verbosely.
```

## 2026-08-08

- Run by: Noah Williams
- Commit tested: `7a4259687f566d72bf6992f0d0a7c755770b536b` (`fix(http): let gates fetch lists from a hub reached by address`)
- Command: `ctest --preset debug` after `cmake --preset debug && cmake --build --preset debug` in the build container

```text
Test project /src/build/debug
      Start  1: admission
 1/21 Test  #1: admission ........................   Passed    1.22 sec
      Start  2: lock_order
 2/21 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: tickets
 3/21 Test  #3: tickets ..........................   Passed    0.00 sec
      Start  4: ticket_budget
 4/21 Test  #4: ticket_budget ....................   Passed    0.00 sec
      Start  5: dc_dns_state
 5/21 Test  #5: dc_dns_state .....................   Passed    0.00 sec
      Start  6: device
 6/21 Test  #6: device ...........................   Passed    2.60 sec
      Start  7: logging
 7/21 Test  #7: logging ..........................   Passed    0.04 sec
      Start  8: supervisor
 8/21 Test  #8: supervisor .......................   Passed    0.61 sec
      Start  9: hub_integration
 9/21 Test  #9: hub_integration ..................   Passed    2.33 sec
      Start 10: operator_logs
10/21 Test #10: operator_logs ....................   Passed    0.03 sec
      Start 11: hub_link_logs
11/21 Test #11: hub_link_logs ....................   Passed    4.25 sec
      Start 12: metrics_failure
12/21 Test #12: metrics_failure ..................   Passed    0.03 sec
      Start 13: hub_shutdown
13/21 Test #13: hub_shutdown .....................   Passed    0.03 sec
      Start 14: sync_pending
14/21 Test #14: sync_pending .....................   Passed    0.13 sec
      Start 15: sync_reap
15/21 Test #15: sync_reap ........................   Passed    0.06 sec
      Start 16: sync_empty
16/21 Test #16: sync_empty .......................   Passed    0.02 sec
      Start 17: mapped_reload
17/21 Test #17: mapped_reload ....................   Passed    0.61 sec
      Start 18: dc_dns_failure
18/21 Test #18: dc_dns_failure ...................   Passed    0.03 sec
      Start 19: mail_alert
19/21 Test #19: mail_alert .......................   Passed    4.39 sec
      Start 20: http_distribution
20/21 Test #20: http_distribution ................   Passed    0.64 sec
      Start 21: http_sync_integrity
21/21 Test #21: http_sync_integrity ..............   Passed    0.94 sec

100% tests passed, 0 tests failed out of 21

Total Test time (real) =  17.98 sec
```

## 2026-08-21

- Run by: Noah Williams
- Commit tested: `8c1e5caaeedba806a65b16c495846ed86feef09a` (`docs(lab): refresh framed traffic and alert captures`)
- Command: `ctest --preset debug` after `cmake --preset debug && cmake --build --preset debug` in the build container

```text
Test project /src/build/debug
      Start  1: admission
 1/24 Test  #1: admission ........................   Passed    1.48 sec
      Start  2: lock_order
 2/24 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: protocol
 3/24 Test  #3: protocol .........................   Passed    0.00 sec
      Start  4: tickets
 4/24 Test  #4: tickets ..........................   Passed    0.00 sec
      Start  5: ticket_budget
 5/24 Test  #5: ticket_budget ....................   Passed    0.00 sec
      Start  6: dc_dns_state
 6/24 Test  #6: dc_dns_state .....................   Passed    0.00 sec
      Start  7: device
 7/24 Test  #7: device ...........................   Passed    2.60 sec
      Start  8: logging
 8/24 Test  #8: logging ..........................   Passed    0.03 sec
      Start  9: supervisor
 9/24 Test  #9: supervisor .......................   Passed    0.61 sec
      Start 10: hub_integration
10/24 Test #10: hub_integration ..................   Passed    2.31 sec
      Start 11: operator_logs
11/24 Test #11: operator_logs ....................   Passed    0.03 sec
      Start 12: hub_link_logs
12/24 Test #12: hub_link_logs ....................   Passed    4.25 sec
      Start 13: metrics_failure
13/24 Test #13: metrics_failure ..................   Passed    0.03 sec
      Start 14: hub_shutdown
14/24 Test #14: hub_shutdown .....................   Passed    0.02 sec
      Start 15: sync_pending
15/24 Test #15: sync_pending .....................   Passed    0.13 sec
      Start 16: sync_reap
16/24 Test #16: sync_reap ........................   Passed    0.04 sec
      Start 17: sync_empty
17/24 Test #17: sync_empty .......................   Passed    0.02 sec
      Start 18: mapped_reload
18/24 Test #18: mapped_reload ....................   Passed    0.61 sec
      Start 19: dc_dns_failure
19/24 Test #19: dc_dns_failure ...................   Passed    0.05 sec
      Start 20: mail_alert
20/24 Test #20: mail_alert .......................   Passed    4.39 sec
      Start 21: http_distribution
21/24 Test #21: http_distribution ................   Passed    0.63 sec
      Start 22: http_sync_integrity
22/24 Test #22: http_sync_integrity ..............   Passed    0.94 sec
      Start 23: protocol_compat
23/24 Test #23: protocol_compat ..................   Passed    0.04 sec
      Start 24: protocol_probe_timeout
24/24 Test #24: protocol_probe_timeout ...........   Passed    0.13 sec

100% tests passed, 0 tests failed out of 24

Total Test time (real) =  18.38 sec
```

## 2026-09-02

- Run by: Noah Williams
- Commit tested: `c6d1d8d5b2f6d4c6a55ab89a13a904b217c32018` (`docs(lab): record durable offline and UDP measurements`)
- Command: `ctest --preset debug` after `./scripts/dev.sh build debug`

```text
Test project /src/build/debug
      Start  1: admission
 1/31 Test  #1: admission ........................   Passed    1.47 sec
      Start  2: lock_order
 2/31 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: protocol
 3/31 Test  #3: protocol .........................   Passed    0.00 sec
      Start  4: tickets
 4/31 Test  #4: tickets ..........................   Passed    0.00 sec
      Start  5: ticket_budget
 5/31 Test  #5: ticket_budget ....................   Passed    0.00 sec
      Start  6: dc_dns_state
 6/31 Test  #6: dc_dns_state .....................   Passed    0.00 sec
      Start  7: device
 7/31 Test  #7: device ...........................   Passed    2.61 sec
      Start  8: logging
 8/31 Test  #8: logging ..........................   Passed    0.03 sec
      Start  9: supervisor
 9/31 Test  #9: supervisor .......................   Passed    0.60 sec
      Start 10: hub_integration
10/31 Test #10: hub_integration ..................   Passed    1.81 sec
      Start 11: operator_logs
11/31 Test #11: operator_logs ....................   Passed    0.04 sec
      Start 12: hub_link_logs
12/31 Test #12: hub_link_logs ....................   Passed    4.26 sec
      Start 13: metrics_failure
13/31 Test #13: metrics_failure ..................   Passed    0.03 sec
      Start 14: hub_shutdown
14/31 Test #14: hub_shutdown .....................   Passed    0.02 sec
      Start 15: sync_pending
15/31 Test #15: sync_pending .....................   Passed    0.13 sec
      Start 16: sync_reap
16/31 Test #16: sync_reap ........................   Passed    0.07 sec
      Start 17: sync_empty
17/31 Test #17: sync_empty .......................   Passed    0.03 sec
      Start 18: mapped_reload
18/31 Test #18: mapped_reload ....................   Passed    0.60 sec
      Start 19: dc_dns_failure
19/31 Test #19: dc_dns_failure ...................   Passed    0.08 sec
      Start 20: mail_alert
20/31 Test #20: mail_alert .......................   Passed    4.46 sec
      Start 21: http_distribution
21/31 Test #21: http_distribution ................   Passed    0.65 sec
      Start 22: http_sync_integrity
22/31 Test #22: http_sync_integrity ..............   Passed    0.96 sec
      Start 23: protocol_compat
23/31 Test #23: protocol_compat ..................   Passed    0.03 sec
      Start 24: protocol_probe_timeout
24/31 Test #24: protocol_probe_timeout ...........   Passed    0.13 sec
      Start 25: udp_scan
25/31 Test #25: udp_scan .........................   Passed    1.08 sec
      Start 26: offline_reports
26/31 Test #26: offline_reports ..................   Passed    0.26 sec
      Start 27: offline_fsync
27/31 Test #27: offline_fsync ....................   Passed    0.11 sec
      Start 28: report_fsync
28/31 Test #28: report_fsync .....................   Passed    0.08 sec
      Start 29: alert_state_fsync
29/31 Test #29: alert_state_fsync ................   Passed    0.05 sec
      Start 30: ticket_install_fsync
30/31 Test #30: ticket_install_fsync .............   Passed    0.55 sec
      Start 31: hub_sync_fsync
31/31 Test #31: hub_sync_fsync ...................   Passed    0.56 sec

100% tests passed, 0 tests failed out of 31

Total Test time (real) =  20.72 sec
```

## 2026-09-10

- Run by: Noah Williams
- Commit tested: `1c16cff67b90066244ad0da9676566dd54cc2f66` (`docs(lab): record TCP keepalive window and congestion traces`)
- Command: `ctest --preset debug --output-on-failure` after `./scripts/dev.sh build debug`

```text
Test project /src/build/debug
      Start  1: admission
 1/32 Test  #1: admission ........................   Passed    1.18 sec
      Start  2: lock_order
 2/32 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: protocol
 3/32 Test  #3: protocol .........................   Passed    0.00 sec
      Start  4: tickets
 4/32 Test  #4: tickets ..........................   Passed    0.00 sec
      Start  5: ticket_budget
 5/32 Test  #5: ticket_budget ....................   Passed    0.00 sec
      Start  6: dc_dns_state
 6/32 Test  #6: dc_dns_state .....................   Passed    0.00 sec
      Start  7: device
 7/32 Test  #7: device ...........................   Passed    2.63 sec
      Start  8: logging
 8/32 Test  #8: logging ..........................   Passed    0.04 sec
      Start  9: supervisor
 9/32 Test  #9: supervisor .......................   Passed    0.60 sec
      Start 10: hub_integration
10/32 Test #10: hub_integration ..................   Passed    1.71 sec
      Start 11: operator_logs
11/32 Test #11: operator_logs ....................   Passed    0.03 sec
      Start 12: hub_link_logs
12/32 Test #12: hub_link_logs ....................   Passed    4.25 sec
      Start 13: metrics_failure
13/32 Test #13: metrics_failure ..................   Passed    0.02 sec
      Start 14: hub_shutdown
14/32 Test #14: hub_shutdown .....................   Passed    0.02 sec
      Start 15: sync_pending
15/32 Test #15: sync_pending .....................   Passed    0.13 sec
      Start 16: sync_reap
16/32 Test #16: sync_reap ........................   Passed    0.05 sec
      Start 17: sync_empty
17/32 Test #17: sync_empty .......................   Passed    0.02 sec
      Start 18: mapped_reload
18/32 Test #18: mapped_reload ....................   Passed    0.60 sec
      Start 19: dc_dns_failure
19/32 Test #19: dc_dns_failure ...................   Passed    0.04 sec
      Start 20: mail_alert
20/32 Test #20: mail_alert .......................   Passed    4.48 sec
      Start 21: http_distribution
21/32 Test #21: http_distribution ................   Passed    0.65 sec
      Start 22: http_sync_integrity
22/32 Test #22: http_sync_integrity ..............   Passed    0.95 sec
      Start 23: protocol_compat
23/32 Test #23: protocol_compat ..................   Passed    0.03 sec
      Start 24: protocol_probe_timeout
24/32 Test #24: protocol_probe_timeout ...........   Passed    0.13 sec
      Start 25: udp_scan
25/32 Test #25: udp_scan .........................   Passed    1.07 sec
      Start 26: offline_reports
26/32 Test #26: offline_reports ..................   Passed    0.25 sec
      Start 27: offline_fsync
27/32 Test #27: offline_fsync ....................   Passed    0.10 sec
      Start 28: report_fsync
28/32 Test #28: report_fsync .....................   Passed    0.06 sec
      Start 29: alert_state_fsync
29/32 Test #29: alert_state_fsync ................   Passed    0.04 sec
      Start 30: ticket_install_fsync
30/32 Test #30: ticket_install_fsync .............   Passed    0.55 sec
      Start 31: hub_sync_fsync
31/32 Test #31: hub_sync_fsync ...................   Passed    0.55 sec
      Start 32: status_deadline
32/32 Test #32: status_deadline ..................   Passed   14.34 sec

100% tests passed, 0 tests failed out of 32

Total Test time (real) =  34.56 sec
```

## 2026-09-25

- Run by: Noah Williams
- Commit tested: `f46f64e770cb786da2baed733105c3697be25d5e` (`docs(lab): record the venue network checks and the address conflict drill`)
- Command: `./scripts/dev.sh test debug`

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Debug"

-- The C compiler identification is GNU 12.2.0
-- Detecting C compiler ABI info
-- Detecting C compiler ABI info - done
-- Check for working C compiler: /usr/bin/cc - skipped
-- Detecting C compile features
-- Detecting C compile features - done
-- Found CURL: /usr/lib/aarch64-linux-gnu/libcurl.so (found version "7.88.1")
-- Performing Test CMAKE_HAVE_LIBC_PTHREAD
-- Performing Test CMAKE_HAVE_LIBC_PTHREAD - Success
-- Found Threads: TRUE
-- Found OpenSSL: /usr/lib/aarch64-linux-gnu/libcrypto.so (found version "3.0.18")
-- Found Python3: /usr/bin/python3.11 (found version "3.11.2") found components: Interpreter
-- Configuring done (0.4s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/debug
Test project /src/build/debug
      Start  1: admission
 1/33 Test  #1: admission ........................   Passed    1.61 sec
      Start  2: lock_order
 2/33 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: protocol
 3/33 Test  #3: protocol .........................   Passed    0.00 sec
      Start  4: tickets
 4/33 Test  #4: tickets ..........................   Passed    0.00 sec
      Start  5: ticket_budget
 5/33 Test  #5: ticket_budget ....................   Passed    0.00 sec
      Start  6: dc_dns_state
 6/33 Test  #6: dc_dns_state .....................   Passed    0.00 sec
      Start  7: arp_watch
 7/33 Test  #7: arp_watch ........................   Passed    0.00 sec
      Start  8: device
 8/33 Test  #8: device ...........................   Passed    2.59 sec
      Start  9: logging
 9/33 Test  #9: logging ..........................   Passed    0.03 sec
      Start 10: supervisor
10/33 Test #10: supervisor .......................   Passed    0.61 sec
      Start 11: hub_integration
11/33 Test #11: hub_integration ..................   Passed    1.73 sec
      Start 12: operator_logs
12/33 Test #12: operator_logs ....................   Passed    0.03 sec
      Start 13: hub_link_logs
13/33 Test #13: hub_link_logs ....................   Passed    4.26 sec
      Start 14: metrics_failure
14/33 Test #14: metrics_failure ..................   Passed    0.02 sec
      Start 15: hub_shutdown
15/33 Test #15: hub_shutdown .....................   Passed    0.02 sec
      Start 16: sync_pending
16/33 Test #16: sync_pending .....................   Passed    0.13 sec
      Start 17: sync_reap
17/33 Test #17: sync_reap ........................   Passed    0.05 sec
      Start 18: sync_empty
18/33 Test #18: sync_empty .......................   Passed    0.02 sec
      Start 19: mapped_reload
19/33 Test #19: mapped_reload ....................   Passed    0.58 sec
      Start 20: dc_dns_failure
20/33 Test #20: dc_dns_failure ...................   Passed    0.02 sec
      Start 21: mail_alert
21/33 Test #21: mail_alert .......................   Passed    4.43 sec
      Start 22: http_distribution
22/33 Test #22: http_distribution ................   Passed    0.62 sec
      Start 23: http_sync_integrity
23/33 Test #23: http_sync_integrity ..............   Passed    0.95 sec
      Start 24: protocol_compat
24/33 Test #24: protocol_compat ..................   Passed    0.03 sec
      Start 25: protocol_probe_timeout
25/33 Test #25: protocol_probe_timeout ...........   Passed    0.12 sec
      Start 26: udp_scan
26/33 Test #26: udp_scan .........................   Passed    1.08 sec
      Start 27: offline_reports
27/33 Test #27: offline_reports ..................   Passed    0.35 sec
      Start 28: offline_fsync
28/33 Test #28: offline_fsync ....................   Passed    0.18 sec
      Start 29: report_fsync
29/33 Test #29: report_fsync .....................   Passed    0.10 sec
      Start 30: alert_state_fsync
30/33 Test #30: alert_state_fsync ................   Passed    0.05 sec
      Start 31: ticket_install_fsync
31/33 Test #31: ticket_install_fsync .............   Passed    0.57 sec
      Start 32: hub_sync_fsync
32/33 Test #32: hub_sync_fsync ...................   Passed    0.57 sec
      Start 33: status_deadline
33/33 Test #33: status_deadline ..................   Passed   14.37 sec

100% tests passed, 0 tests failed out of 33

Total Test time (real) =  35.19 sec
```

## 2026-10-09

- Run by: Noah Williams
- Commit tested: `4fbc99d63a602367e21c2bd4f75c3b4832998f79` (`fix(lab): stop venue captures after the expected packets instead of after a fixed second`)
- Command: `./scripts/dev.sh test debug`

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Debug"

-- Configuring done (0.1s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/debug
ninja: no work to do.
Test project /src/build/debug
      Start  1: admission
 1/34 Test  #1: admission ........................   Passed    1.25 sec
      Start  2: lock_order
 2/34 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: uplink_watch
 3/34 Test  #3: uplink_watch .....................   Passed    0.08 sec
      Start  4: protocol
 4/34 Test  #4: protocol .........................   Passed    0.00 sec
      Start  5: tickets
 5/34 Test  #5: tickets ..........................   Passed    0.00 sec
      Start  6: ticket_budget
 6/34 Test  #6: ticket_budget ....................   Passed    0.00 sec
      Start  7: dc_dns_state
 7/34 Test  #7: dc_dns_state .....................   Passed    0.00 sec
      Start  8: arp_watch
 8/34 Test  #8: arp_watch ........................   Passed    0.00 sec
      Start  9: device
 9/34 Test  #9: device ...........................   Passed    2.60 sec
      Start 10: logging
10/34 Test #10: logging ..........................   Passed    0.04 sec
      Start 11: supervisor
11/34 Test #11: supervisor .......................   Passed    0.60 sec
      Start 12: hub_integration
12/34 Test #12: hub_integration ..................   Passed    2.43 sec
      Start 13: operator_logs
13/34 Test #13: operator_logs ....................   Passed    0.03 sec
      Start 14: hub_link_logs
14/34 Test #14: hub_link_logs ....................   Passed    4.27 sec
      Start 15: metrics_failure
15/34 Test #15: metrics_failure ..................   Passed    0.02 sec
      Start 16: hub_shutdown
16/34 Test #16: hub_shutdown .....................   Passed    0.02 sec
      Start 17: sync_pending
17/34 Test #17: sync_pending .....................   Passed    0.13 sec
      Start 18: sync_reap
18/34 Test #18: sync_reap ........................   Passed    0.05 sec
      Start 19: sync_empty
19/34 Test #19: sync_empty .......................   Passed    0.02 sec
      Start 20: mapped_reload
20/34 Test #20: mapped_reload ....................   Passed    0.59 sec
      Start 21: dc_dns_failure
21/34 Test #21: dc_dns_failure ...................   Passed    0.05 sec
      Start 22: mail_alert
22/34 Test #22: mail_alert .......................   Passed    4.37 sec
      Start 23: http_distribution
23/34 Test #23: http_distribution ................   Passed    0.64 sec
      Start 24: http_sync_integrity
24/34 Test #24: http_sync_integrity ..............   Passed    0.95 sec
      Start 25: protocol_compat
25/34 Test #25: protocol_compat ..................   Passed    0.02 sec
      Start 26: protocol_probe_timeout
26/34 Test #26: protocol_probe_timeout ...........   Passed    0.13 sec
      Start 27: udp_scan
27/34 Test #27: udp_scan .........................   Passed    1.08 sec
      Start 28: offline_reports
28/34 Test #28: offline_reports ..................   Passed    0.35 sec
      Start 29: offline_fsync
29/34 Test #29: offline_fsync ....................   Passed    0.10 sec
      Start 30: report_fsync
30/34 Test #30: report_fsync .....................   Passed    0.08 sec
      Start 31: alert_state_fsync
31/34 Test #31: alert_state_fsync ................   Passed    0.04 sec
      Start 32: ticket_install_fsync
32/34 Test #32: ticket_install_fsync .............   Passed    0.55 sec
      Start 33: hub_sync_fsync
33/34 Test #33: hub_sync_fsync ...................   Passed    0.59 sec
      Start 34: status_deadline
34/34 Test #34: status_deadline ..................   Passed   14.36 sec

100% tests passed, 0 tests failed out of 34

Total Test time (real) =  35.49 sec
```

## 2026-10-16

- Run by: Noah Williams
- Commit tested: `f57cd2d3af4c08ac64dd2e5b62bfef2aea1c7ce1` (`docs(adr): record signed tickets and gate authentication`)
- Command: `./scripts/dev.sh test debug`

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Debug"

-- The C compiler identification is GNU 12.2.0
-- Detecting C compiler ABI info
-- Detecting C compiler ABI info - done
-- Check for working C compiler: /usr/bin/cc - skipped
-- Detecting C compile features
-- Detecting C compile features - done
-- Found PkgConfig: /usr/bin/pkg-config (found version "1.8.1")
-- Checking for module 'libsodium'
--   Found libsodium, version 1.0.18
-- Found CURL: /usr/lib/aarch64-linux-gnu/libcurl.so (found version "7.88.1")
-- Performing Test CMAKE_HAVE_LIBC_PTHREAD
-- Performing Test CMAKE_HAVE_LIBC_PTHREAD - Success
-- Found Threads: TRUE
-- Found OpenSSL: /usr/lib/aarch64-linux-gnu/libcrypto.so (found version "3.0.18")
-- Found Python3: /usr/bin/python3.11 (found version "3.11.2") found components: Interpreter
-- Configuring done (0.3s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/debug
Test project /src/build/debug
      Start  1: admission
 1/45 Test  #1: admission ........................   Passed    1.13 sec
      Start  2: lock_order
 2/45 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: uplink_watch
 3/45 Test  #3: uplink_watch .....................   Passed    0.05 sec
      Start  4: report_mac
 4/45 Test  #4: report_mac .......................   Passed    0.00 sec
      Start  5: ticket_signature
 5/45 Test  #5: ticket_signature .................   Passed    0.00 sec
      Start  6: ticket_verify
 6/45 Test  #6: ticket_verify ....................   Passed    0.00 sec
      Start  7: ticket_sign
 7/45 Test  #7: ticket_sign ......................   Passed    0.02 sec
      Start  8: protocol
 8/45 Test  #8: protocol .........................   Passed    0.00 sec
      Start  9: tickets
 9/45 Test  #9: tickets ..........................   Passed    0.00 sec
      Start 10: barcode_io
10/45 Test #10: barcode_io .......................   Passed    0.01 sec
      Start 11: ticket_budget
11/45 Test #11: ticket_budget ....................   Passed    0.00 sec
      Start 12: dc_dns_state
12/45 Test #12: dc_dns_state .....................   Passed    0.00 sec
      Start 13: arp_watch
13/45 Test #13: arp_watch ........................   Passed    0.00 sec
      Start 14: hub_mac
14/45 Test #14: hub_mac ..........................   Passed    0.20 sec
      Start 15: gate_mac
15/45 Test #15: gate_mac .........................   Passed    1.00 sec
      Start 16: signed_gate
16/45 Test #16: signed_gate ......................   Passed    0.15 sec
      Start 17: signed_gate_logs
17/45 Test #17: signed_gate_logs .................   Passed    0.46 sec
      Start 18: device
18/45 Test #18: device ...........................   Passed    2.60 sec
      Start 19: logging
19/45 Test #19: logging ..........................   Passed    0.03 sec
      Start 20: supervisor
20/45 Test #20: supervisor .......................   Passed    0.61 sec
      Start 21: hub_integration
21/45 Test #21: hub_integration ..................   Passed    2.05 sec
      Start 22: operator_logs
22/45 Test #22: operator_logs ....................   Passed    0.05 sec
      Start 23: hub_link_logs
23/45 Test #23: hub_link_logs ....................   Passed    4.27 sec
      Start 24: metrics_failure
24/45 Test #24: metrics_failure ..................   Passed    0.03 sec
      Start 25: hub_shutdown
25/45 Test #25: hub_shutdown .....................   Passed    0.02 sec
      Start 26: sync_pending
26/45 Test #26: sync_pending .....................   Passed    0.13 sec
      Start 27: sync_reap
27/45 Test #27: sync_reap ........................   Passed    0.05 sec
      Start 28: sync_empty
28/45 Test #28: sync_empty .......................   Passed    0.02 sec
      Start 29: mapped_reload
29/45 Test #29: mapped_reload ....................   Passed    0.59 sec
      Start 30: dc_dns_failure
30/45 Test #30: dc_dns_failure ...................   Passed    0.03 sec
      Start 31: mail_alert
31/45 Test #31: mail_alert .......................   Passed    4.48 sec
      Start 32: http_distribution
32/45 Test #32: http_distribution ................   Passed    0.65 sec
      Start 33: http_sync_integrity
33/45 Test #33: http_sync_integrity ..............   Passed    0.95 sec
      Start 34: protocol_compat
34/45 Test #34: protocol_compat ..................   Passed    0.03 sec
      Start 35: protocol_probe_timeout
35/45 Test #35: protocol_probe_timeout ...........   Passed    0.12 sec
      Start 36: udp_scan
36/45 Test #36: udp_scan .........................   Passed    1.08 sec
      Start 37: offline_reports
37/45 Test #37: offline_reports ..................   Passed    0.47 sec
      Start 38: offline_offset
38/45 Test #38: offline_offset ...................   Passed   26.81 sec
      Start 39: offline_refusal
39/45 Test #39: offline_refusal ..................   Passed    7.17 sec
      Start 40: offline_fsync
40/45 Test #40: offline_fsync ....................   Passed    0.12 sec
      Start 41: report_fsync
41/45 Test #41: report_fsync .....................   Passed    0.08 sec
      Start 42: alert_state_fsync
42/45 Test #42: alert_state_fsync ................   Passed    0.04 sec
      Start 43: ticket_install_fsync
43/45 Test #43: ticket_install_fsync .............   Passed    0.55 sec
      Start 44: hub_sync_fsync
44/45 Test #44: hub_sync_fsync ...................   Passed    0.55 sec
      Start 45: status_deadline
45/45 Test #45: status_deadline ..................   Passed   14.37 sec

100% tests passed, 0 tests failed out of 45

Total Test time (real) =  71.04 sec
```

## 2026-10-23

- Run by: Noah Williams
- Commit tested: `b7676e0f5e640986346d3f002f3dc3364a40ce6c` (`docs(adr): record device certificates and mutual TLS`)
- Command: `./scripts/dev.sh test debug`

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Debug"

-- Configuring done (0.1s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/debug
ninja: no work to do.
Test project /src/build/debug
      Start  1: admission
 1/52 Test  #1: admission ........................   Passed    1.20 sec
      Start  2: lock_order
 2/52 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: device_certs
 3/52 Test  #3: device_certs .....................   Passed    2.71 sec
      Start  4: uplink_watch
 4/52 Test  #4: uplink_watch .....................   Passed    0.05 sec
      Start  5: report_mac
 5/52 Test  #5: report_mac .......................   Passed    0.00 sec
      Start  6: ticket_signature
 6/52 Test  #6: ticket_signature .................   Passed    0.00 sec
      Start  7: ticket_verify
 7/52 Test  #7: ticket_verify ....................   Passed    0.00 sec
      Start  8: ticket_sign
 8/52 Test  #8: ticket_sign ......................   Passed    0.02 sec
      Start  9: protocol
 9/52 Test  #9: protocol .........................   Passed    0.00 sec
      Start 10: tickets
10/52 Test #10: tickets ..........................   Passed    0.00 sec
      Start 11: barcode_io
11/52 Test #11: barcode_io .......................   Passed    0.00 sec
      Start 12: ticket_budget
12/52 Test #12: ticket_budget ....................   Passed    0.00 sec
      Start 13: dc_dns_state
13/52 Test #13: dc_dns_state .....................   Passed    0.00 sec
      Start 14: arp_watch
14/52 Test #14: arp_watch ........................   Passed    0.00 sec
      Start 15: gated_tls
15/52 Test #15: gated_tls ........................   Passed   48.12 sec
      Start 16: hub_tls
16/52 Test #16: hub_tls ..........................   Passed   13.36 sec
      Start 17: tls_failure_reasons
17/52 Test #17: tls_failure_reasons ..............   Passed   35.26 sec
      Start 18: device_tls
18/52 Test #18: device_tls .......................   Passed    0.38 sec
      Start 19: gate_port_deadlines
19/52 Test #19: gate_port_deadlines ..............   Passed   11.18 sec
      Start 20: second_hello
20/52 Test #20: second_hello .....................   Passed    0.24 sec
      Start 21: hub_mac
21/52 Test #21: hub_mac ..........................   Passed    0.14 sec
      Start 22: gate_mac
22/52 Test #22: gate_mac .........................   Passed    1.02 sec
      Start 23: signed_gate
23/52 Test #23: signed_gate ......................   Passed    0.13 sec
      Start 24: signed_gate_logs
24/52 Test #24: signed_gate_logs .................   Passed    0.51 sec
      Start 25: device
25/52 Test #25: device ...........................   Passed    2.62 sec
      Start 26: logging
26/52 Test #26: logging ..........................   Passed    0.05 sec
      Start 27: supervisor
27/52 Test #27: supervisor .......................   Passed    0.65 sec
      Start 28: hub_integration
28/52 Test #28: hub_integration ..................   Passed    2.22 sec
      Start 29: operator_logs
29/52 Test #29: operator_logs ....................   Passed    0.04 sec
      Start 30: hub_link_logs
30/52 Test #30: hub_link_logs ....................   Passed    4.30 sec
      Start 31: metrics_failure
31/52 Test #31: metrics_failure ..................   Passed    0.03 sec
      Start 32: hub_shutdown
32/52 Test #32: hub_shutdown .....................   Passed    0.02 sec
      Start 33: sync_pending
33/52 Test #33: sync_pending .....................   Passed    0.14 sec
      Start 34: sync_reap
34/52 Test #34: sync_reap ........................   Passed    0.06 sec
      Start 35: sync_empty
35/52 Test #35: sync_empty .......................   Passed    0.02 sec
      Start 36: mapped_reload
36/52 Test #36: mapped_reload ....................   Passed    0.61 sec
      Start 37: dc_dns_failure
37/52 Test #37: dc_dns_failure ...................   Passed    0.06 sec
      Start 38: mail_alert
38/52 Test #38: mail_alert .......................   Passed    4.33 sec
      Start 39: http_distribution
39/52 Test #39: http_distribution ................   Passed    0.66 sec
      Start 40: http_sync_integrity
40/52 Test #40: http_sync_integrity ..............   Passed   24.31 sec
      Start 41: protocol_compat
41/52 Test #41: protocol_compat ..................   Passed    0.03 sec
      Start 42: protocol_probe_timeout
42/52 Test #42: protocol_probe_timeout ...........   Passed    0.13 sec
      Start 43: udp_scan
43/52 Test #43: udp_scan .........................   Passed    1.10 sec
      Start 44: offline_reports
44/52 Test #44: offline_reports ..................   Passed    1.24 sec
      Start 45: offline_offset
45/52 Test #45: offline_offset ...................   Passed   26.77 sec
      Start 46: offline_refusal
46/52 Test #46: offline_refusal ..................   Passed    7.10 sec
      Start 47: offline_fsync
47/52 Test #47: offline_fsync ....................   Passed    0.11 sec
      Start 48: report_fsync
48/52 Test #48: report_fsync .....................   Passed    0.06 sec
      Start 49: alert_state_fsync
49/52 Test #49: alert_state_fsync ................   Passed    0.03 sec
      Start 50: ticket_install_fsync
50/52 Test #50: ticket_install_fsync .............   Passed    0.56 sec
      Start 51: hub_sync_fsync
51/52 Test #51: hub_sync_fsync ...................   Passed    0.58 sec
      Start 52: status_deadline
52/52 Test #52: status_deadline ..................   Passed   33.38 sec

100% tests passed, 0 tests failed out of 52

Total Test time (real) = 225.61 sec
```

## 2026-10-30

- Run by: Noah Williams
- Commit tested: `2f5c850bfd53e85da818c57b76d6e4f180d896d0` (`docs(adr): keep path-MTU feedback and check each gate's ticket list`)
- Command: `cmake --preset debug && cmake --build --preset debug && ctest --preset debug --output-on-failure`

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Debug"

-- The C compiler identification is GNU 12.2.0
-- Detecting C compiler ABI info
-- Detecting C compiler ABI info - done
-- Check for working C compiler: /usr/bin/cc - skipped
-- Detecting C compile features
-- Detecting C compile features - done
-- Found PkgConfig: /usr/bin/pkg-config (found version "1.8.1")
-- Checking for module 'libsodium'
--   Found libsodium, version 1.0.18
-- Found CURL: /usr/lib/aarch64-linux-gnu/libcurl.so (found version "7.88.1")
-- Performing Test CMAKE_HAVE_LIBC_PTHREAD
-- Performing Test CMAKE_HAVE_LIBC_PTHREAD - Success
-- Found Threads: TRUE
-- Found OpenSSL: /usr/lib/aarch64-linux-gnu/libcrypto.so (found version "3.0.18")
-- Found Python3: /usr/bin/python3.11 (found version "3.11.2") found components: Interpreter
-- Configuring done (0.2s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/debug
Test project /src/build/debug
      Start  1: admission
 1/66 Test  #1: admission ........................   Passed    1.18 sec
      Start  2: lock_order
 2/66 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: device_certs
 3/66 Test  #3: device_certs .....................   Passed    5.48 sec
      Start  4: uplink_watch
 4/66 Test  #4: uplink_watch .....................   Passed    0.05 sec
      Start  5: report_mac
 5/66 Test  #5: report_mac .......................   Passed    0.00 sec
      Start  6: ticket_signature
 6/66 Test  #6: ticket_signature .................   Passed    0.00 sec
      Start  7: ticket_verify
 7/66 Test  #7: ticket_verify ....................   Passed    0.00 sec
      Start  8: ticket_sign
 8/66 Test  #8: ticket_sign ......................   Passed    0.02 sec
      Start  9: protocol
 9/66 Test  #9: protocol .........................   Passed    0.00 sec
      Start 10: tickets
10/66 Test #10: tickets ..........................   Passed    0.00 sec
      Start 11: barcode_io
11/66 Test #11: barcode_io .......................   Passed    0.00 sec
      Start 12: ticket_budget
12/66 Test #12: ticket_budget ....................   Passed    0.00 sec
      Start 13: dc_dns_state
13/66 Test #13: dc_dns_state .....................   Passed    0.00 sec
      Start 14: arp_watch
14/66 Test #14: arp_watch ........................   Passed    0.00 sec
      Start 15: gated_tls
15/66 Test #15: gated_tls ........................   Passed   47.98 sec
      Start 16: hub_tls
16/66 Test #16: hub_tls ..........................   Passed   13.39 sec
      Start 17: tls_failure_reasons
17/66 Test #17: tls_failure_reasons ..............   Passed   35.29 sec
      Start 18: season_publish
18/66 Test #18: season_publish ...................   Passed    0.49 sec
      Start 19: ticket_fetch_progress
19/66 Test #19: ticket_fetch_progress ............   Passed    0.80 sec
      Start 20: device_tls
20/66 Test #20: device_tls .......................   Passed    0.40 sec
      Start 21: gate_port_deadlines
21/66 Test #21: gate_port_deadlines ..............   Passed   11.20 sec
      Start 22: second_hello
22/66 Test #22: second_hello .....................   Passed    0.25 sec
      Start 23: hub_mac
23/66 Test #23: hub_mac ..........................   Passed    0.15 sec
      Start 24: gate_mac
24/66 Test #24: gate_mac .........................   Passed    1.04 sec
      Start 25: signed_gate
25/66 Test #25: signed_gate ......................   Passed    0.14 sec
      Start 26: signed_gate_logs
26/66 Test #26: signed_gate_logs .................   Passed    0.49 sec
      Start 27: device
27/66 Test #27: device ...........................   Passed    2.63 sec
      Start 28: logging
28/66 Test #28: logging ..........................   Passed    0.05 sec
      Start 29: supervisor
29/66 Test #29: supervisor .......................   Passed    0.65 sec
      Start 30: hub_integration
30/66 Test #30: hub_integration ..................   Passed    1.80 sec
      Start 31: operator_logs
31/66 Test #31: operator_logs ....................   Passed    0.03 sec
      Start 32: hub_link_logs
32/66 Test #32: hub_link_logs ....................   Passed    4.28 sec
      Start 33: metrics_failure
33/66 Test #33: metrics_failure ..................   Passed    0.03 sec
      Start 34: sync_metrics
34/66 Test #34: sync_metrics .....................   Passed    0.55 sec
      Start 35: hub_season_reload
35/66 Test #35: hub_season_reload ................   Passed    2.13 sec
      Start 36: hub_season_report_switch
36/66 Test #36: hub_season_report_switch .........   Passed    2.19 sec
      Start 37: hub_served_list
37/66 Test #37: hub_served_list ..................   Passed    0.11 sec
      Start 38: hub_tickets_send_change
38/66 Test #38: hub_tickets_send_change ..........   Passed    2.27 sec
      Start 39: monitoring_config
39/66 Test #39: monitoring_config ................   Passed    0.03 sec
      Start 40: hub_shutdown
40/66 Test #40: hub_shutdown .....................   Passed    0.02 sec
      Start 41: sync_pending
41/66 Test #41: sync_pending .....................   Passed    0.14 sec
      Start 42: sync_reap
42/66 Test #42: sync_reap ........................   Passed    0.06 sec
      Start 43: sync_empty
43/66 Test #43: sync_empty .......................   Passed    0.02 sec
      Start 44: mapped_reload
44/66 Test #44: mapped_reload ....................   Passed    0.82 sec
      Start 45: dc_dns_failure
45/66 Test #45: dc_dns_failure ...................   Passed    0.03 sec
      Start 46: mail_alert
46/66 Test #46: mail_alert .......................   Passed    4.52 sec
      Start 47: dc_alerts
47/66 Test #47: dc_alerts ........................   Passed   95.62 sec
      Start 48: http_distribution
48/66 Test #48: http_distribution ................   Passed    0.65 sec
      Start 49: ticket_reply_count
49/66 Test #49: ticket_reply_count ...............   Passed    0.67 sec
      Start 50: http_sync_integrity
50/66 Test #50: http_sync_integrity ..............   Passed   24.32 sec
      Start 51: hub_sync_stale_etag
51/66 Test #51: hub_sync_stale_etag ..............   Passed    0.55 sec
      Start 52: protocol_compat
52/66 Test #52: protocol_compat ..................   Passed    0.04 sec
      Start 53: gate_list_version
53/66 Test #53: gate_list_version ................   Passed   23.48 sec
      Start 54: protocol_probe_timeout
54/66 Test #54: protocol_probe_timeout ...........   Passed    0.14 sec
      Start 55: udp_scan
55/66 Test #55: udp_scan .........................   Passed    1.11 sec
      Start 56: offline_reports
56/66 Test #56: offline_reports ..................   Passed    1.23 sec
      Start 57: offline_offset
57/66 Test #57: offline_offset ...................   Passed   26.73 sec
      Start 58: offline_refusal
58/66 Test #58: offline_refusal ..................   Passed    7.19 sec
      Start 59: offline_fsync
59/66 Test #59: offline_fsync ....................   Passed    0.12 sec
      Start 60: report_fsync
60/66 Test #60: report_fsync .....................   Passed    0.07 sec
      Start 61: alert_state_fsync
61/66 Test #61: alert_state_fsync ................   Passed    0.04 sec
      Start 62: ticket_install_fsync
62/66 Test #62: ticket_install_fsync .............   Passed    0.55 sec
      Start 63: hub_sync_fsync
63/66 Test #63: hub_sync_fsync ...................   Passed    0.57 sec
      Start 64: hub_season_fsync
64/66 Test #64: hub_season_fsync .................   Passed    0.58 sec
      Start 65: status_deadline
65/66 Test #65: status_deadline ..................   Passed   33.41 sec
      Start 66: status_tls_workers
66/66 Test #66: status_tls_workers ...............   Passed    1.34 sec

100% tests passed, 0 tests failed out of 66

Total Test time (real) = 359.17 sec
```
