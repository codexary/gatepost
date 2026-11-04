# Mapped reload test, 2026-06-06

- Run by: Mateo Rossi (first block); Noah Williams (second block)
- Commit: `b44b9412062d04a52038c744111c36684440fc9c` (`fix(gated): carry mapped admission state across reload`) for the first block; `534e25bfba316102b73c2bd383d8631c06b08ef3` (`test(gated): expose mapped reload double admission`) for the second block
- Commands, from the repository root: `./scripts/dev.sh test debug`; first on the fix, then on the commit that adds the test
- Output: First block: the output of `./scripts/dev.sh test debug` on the fix. Second block: the same command on the commit that adds the test (exit status 8).

Build progress lines are left out.
省去编译进度行。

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
 1/16 Test  #1: admission ........................   Passed    1.84 sec
      Start  2: lock_order
 2/16 Test  #2: lock_order .......................   Passed    0.00 sec
      Start  3: tickets
 3/16 Test  #3: tickets ..........................   Passed    0.00 sec
      Start  4: ticket_budget
 4/16 Test  #4: ticket_budget ....................   Passed    0.00 sec
      Start  5: device
 5/16 Test  #5: device ...........................   Passed    2.59 sec
      Start  6: logging
 6/16 Test  #6: logging ..........................   Passed    0.04 sec
      Start  7: supervisor
 7/16 Test  #7: supervisor .......................   Passed    0.62 sec
      Start  8: hub_integration
 8/16 Test  #8: hub_integration ..................   Passed    0.44 sec
      Start  9: operator_logs
 9/16 Test  #9: operator_logs ....................   Passed    0.03 sec
      Start 10: hub_link_logs
10/16 Test #10: hub_link_logs ....................   Passed    3.63 sec
      Start 11: metrics_failure
11/16 Test #11: metrics_failure ..................   Passed    0.04 sec
      Start 12: hub_shutdown
12/16 Test #12: hub_shutdown .....................   Passed    0.03 sec
      Start 13: sync_pending
13/16 Test #13: sync_pending .....................   Passed    0.14 sec
      Start 14: sync_reap
14/16 Test #14: sync_reap ........................   Passed    0.07 sec
      Start 15: sync_empty
15/16 Test #15: sync_empty .......................   Passed    0.02 sec
      Start 16: mapped_reload
16/16 Test #16: mapped_reload ....................   Passed    0.22 sec

100% tests passed, 0 tests failed out of 16

Total Test time (real) =   9.73 sec
```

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
 1/16 Test  #1: admission ........................   Passed    1.22 sec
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
 8/16 Test  #8: hub_integration ..................   Passed    0.46 sec
      Start  9: operator_logs
 9/16 Test  #9: operator_logs ....................   Passed    0.03 sec
      Start 10: hub_link_logs
10/16 Test #10: hub_link_logs ....................   Passed    3.66 sec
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
16/16 Test #16: mapped_reload ....................***Failed    0.22 sec
Traceback (most recent call last):
  File "/src/tests/test_mapped_reload.py", line 61, in <module>
    main()
  File "/src/tests/test_mapped_reload.py", line 28, in main
    assert (first, second) == ("ACCEPT", "REJECT"), (first, second)
           ^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
AssertionError: ('ACCEPT', 'ACCEPT')


94% tests passed, 1 tests failed out of 16

Total Test time (real) =   9.08 sec

The following tests FAILED:
	 16 - mapped_reload (Failed)
Errors while running CTest
```
