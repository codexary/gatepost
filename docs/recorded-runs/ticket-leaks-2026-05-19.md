# Ticket list leak checks, 2026-05-19

- Run by: Noah Williams
- Commit: `a98937572ddb2cefb2ce055e870499f28b040888` (`test(gated): reproduce reload leak with LSan and Memcheck`) for the first and second blocks; `85d10dbbb00e7d6930b237c0be238a6f09d322e5` (`docs(adr): use one barcode arena and bound ticket reloads`) for the third block
- Commands, from the repository root: `sh scripts/ticket-leaks.sh`; once on the defect commit and once on the fixed commit
- Output: First block: LeakSanitizer on the defect commit. Second block: Memcheck on the defect commit. Third block: Memcheck on the fixed commit.

The output lines are shown as printed.
输出各行照原样列出。

```text
=================================================================
==7==ERROR: LeakSanitizer: detected memory leaks

Direct leak of 16 byte(s) in 1 object(s) allocated from:
    #0 0xffff90b6b734 in __interceptor_malloc ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:69
    #1 0xaaaabfffab90 in gate_store_load /src/libgate/tickets.c:45
    #2 0xaaaabfff94c0 in ticket_flow /src/tests/test_tickets.c:14
    #3 0xaaaac000162c in UnityDefaultTestRun /src/third_party/unity/unity.c:2203
    #4 0xaaaabfffa228 in main /src/tests/test_tickets.c:78
    #5 0xffff902a7740 in __libc_start_call_main ../sysdeps/nptl/libc_start_call_main.h:58
    #6 0xffff902a7814 in __libc_start_main_impl ../csu/libc-start.c:360
    #7 0xaaaabfff91ec in _start (/src/build/asan/test_tickets+0x91ec)

Direct leak of 15 byte(s) in 3 object(s) allocated from:
    #0 0xffff90b6b734 in __interceptor_malloc ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:69
    #1 0xaaaabfffab90 in gate_store_load /src/libgate/tickets.c:45
    #2 0xaaaabfff9c1c in unsorted_reindex /src/tests/test_tickets.c:51
    #3 0xaaaac000162c in UnityDefaultTestRun /src/third_party/unity/unity.c:2203
    #4 0xaaaabfffa258 in main /src/tests/test_tickets.c:80
    #5 0xffff902a7740 in __libc_start_call_main ../sysdeps/nptl/libc_start_call_main.h:58
    #6 0xffff902a7814 in __libc_start_main_impl ../csu/libc-start.c:360
    #7 0xaaaabfff91ec in _start (/src/build/asan/test_tickets+0x91ec)

Direct leak of 15 byte(s) in 3 object(s) allocated from:
    #0 0xffff90b6b734 in __interceptor_malloc ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:69
    #1 0xaaaabfffab90 in gate_store_load /src/libgate/tickets.c:45
    #2 0xaaaabfff9b30 in unsorted_reindex /src/tests/test_tickets.c:46
    #3 0xaaaac000162c in UnityDefaultTestRun /src/third_party/unity/unity.c:2203
    #4 0xaaaabfffa258 in main /src/tests/test_tickets.c:80
    #5 0xffff902a7740 in __libc_start_call_main ../sysdeps/nptl/libc_start_call_main.h:58
    #6 0xffff902a7814 in __libc_start_main_impl ../csu/libc-start.c:360
    #7 0xaaaabfff91ec in _start (/src/build/asan/test_tickets+0x91ec)

Direct leak of 15 byte(s) in 3 object(s) allocated from:
    #0 0xffff90b6b734 in __interceptor_malloc ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:69
    #1 0xaaaabfffab90 in gate_store_load /src/libgate/tickets.c:45
    #2 0xaaaabfff9edc in sorted_and_duplicate_lists /src/tests/test_tickets.c:63
    #3 0xaaaac000162c in UnityDefaultTestRun /src/third_party/unity/unity.c:2203
    #4 0xaaaabfffa270 in main /src/tests/test_tickets.c:81
    #5 0xffff902a7740 in __libc_start_call_main ../sysdeps/nptl/libc_start_call_main.h:58
    #6 0xffff902a7814 in __libc_start_main_impl ../csu/libc-start.c:360
    #7 0xaaaabfff91ec in _start (/src/build/asan/test_tickets+0x91ec)

Direct leak of 15 byte(s) in 3 object(s) allocated from:
    #0 0xffff90b6b734 in __interceptor_malloc ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:69
    #1 0xaaaabfffab90 in gate_store_load /src/libgate/tickets.c:45
    #2 0xaaaabfffa0e0 in sorted_and_duplicate_lists /src/tests/test_tickets.c:70
    #3 0xaaaac000162c in UnityDefaultTestRun /src/third_party/unity/unity.c:2203
    #4 0xaaaabfffa270 in main /src/tests/test_tickets.c:81
    #5 0xffff902a7740 in __libc_start_call_main ../sysdeps/nptl/libc_start_call_main.h:58
    #6 0xffff902a7814 in __libc_start_main_impl ../csu/libc-start.c:360
    #7 0xaaaabfff91ec in _start (/src/build/asan/test_tickets+0x91ec)

SUMMARY: AddressSanitizer: 76 byte(s) leaked in 13 allocation(s).
```

```text
==1== Memcheck, a memory error detector
==1== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==1== Using Valgrind-3.19.0 and LibVEX; rerun with -h for copyright info
==1== Command: build/debug/test_tickets
==1== 
==1== 
==1== HEAP SUMMARY:
==1==     in use at exit: 76 bytes in 13 blocks
==1==   total heap usage: 79 allocs, 66 frees, 142,116 bytes allocated
==1== 
==1== 15 bytes in 3 blocks are definitely lost in loss record 1 of 5
==1==    at 0x48850C8: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==1==    by 0x1096EF: gate_store_load (tickets.c:45)
==1==    by 0x1090FB: unsorted_reindex (test_tickets.c:46)
==1==    by 0x10CEC3: UnityDefaultTestRun (unity.c:2203)
==1==    by 0x1094DB: main (test_tickets.c:80)
==1== 
==1== 15 bytes in 3 blocks are definitely lost in loss record 2 of 5
==1==    at 0x48850C8: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==1==    by 0x1096EF: gate_store_load (tickets.c:45)
==1==    by 0x1091D3: unsorted_reindex (test_tickets.c:51)
==1==    by 0x10CEC3: UnityDefaultTestRun (unity.c:2203)
==1==    by 0x1094DB: main (test_tickets.c:80)
==1== 
==1== 15 bytes in 3 blocks are definitely lost in loss record 3 of 5
==1==    at 0x48850C8: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==1==    by 0x1096EF: gate_store_load (tickets.c:45)
==1==    by 0x1092FB: sorted_and_duplicate_lists (test_tickets.c:63)
==1==    by 0x10CEC3: UnityDefaultTestRun (unity.c:2203)
==1==    by 0x1094F3: main (test_tickets.c:81)
==1== 
==1== 15 bytes in 3 blocks are definitely lost in loss record 4 of 5
==1==    at 0x48850C8: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==1==    by 0x1096EF: gate_store_load (tickets.c:45)
==1==    by 0x1093E3: sorted_and_duplicate_lists (test_tickets.c:70)
==1==    by 0x10CEC3: UnityDefaultTestRun (unity.c:2203)
==1==    by 0x1094F3: main (test_tickets.c:81)
==1== 
==1== 16 bytes in 1 blocks are definitely lost in loss record 5 of 5
==1==    at 0x48850C8: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-arm64-linux.so)
==1==    by 0x1096EF: gate_store_load (tickets.c:45)
==1==    by 0x108E43: ticket_flow (test_tickets.c:14)
==1==    by 0x10CEC3: UnityDefaultTestRun (unity.c:2203)
==1==    by 0x1094AB: main (test_tickets.c:78)
==1== 
==1== LEAK SUMMARY:
==1==    definitely lost: 76 bytes in 13 blocks
==1==    indirectly lost: 0 bytes in 0 blocks
==1==      possibly lost: 0 bytes in 0 blocks
==1==    still reachable: 0 bytes in 0 blocks
==1==         suppressed: 0 bytes in 0 blocks
==1== 
==1== For lists of detected and suppressed errors, rerun with: -s
==1== ERROR SUMMARY: 5 errors from 5 contexts (suppressed: 0 from 0)
```

```text
==1== Memcheck, a memory error detector
==1== Copyright (C) 2002-2022, and GNU GPL'd, by Julian Seward et al.
==1== Using Valgrind-3.19.0 and LibVEX; rerun with -h for copyright info
==1== Command: build/debug/test_tickets
==1== 
==1== 
==1== HEAP SUMMARY:
==1==     in use at exit: 0 bytes in 0 blocks
==1==   total heap usage: 63 allocs, 63 frees, 135,283 bytes allocated
==1== 
==1== All heap blocks were freed -- no leaks are possible
==1== 
==1== For lists of detected and suppressed errors, rerun with: -s
==1== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
```
