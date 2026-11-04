# Two-gate scan, 2026-07-04

- Run by: Yuki Tanaka
- Commit: `d902b7c60bbc8ed8b0696d284d5ddc76aecfaee4` (`fix(lab): capture the connection that carries the scan`)
- Commands, from the repository root: `sh lab/two-gate-scan.sh`
- Output: the output of `sh lab/two-gate-scan.sh`, including the image build and the Compose start and stop lines.

The output lines are shown as printed.
输出各行照原样列出。

```text
 Image gatepost-venue:local Building 
 Image gatepost-venue:local Building 
 Image gatepost-venue:local Building 
#1 [internal] load local bake definitions
#1 reading from stdin 1.88kB done
#1 DONE 0.0s

#2 [gate2 internal] load build definition from Dockerfile
#2 transferring dockerfile: 377B done
#2 DONE 0.0s

#3 [gate1 internal] load metadata for docker.io/library/gatepost-build:current
#3 DONE 0.0s

#4 [hub internal] load .dockerignore
#4 transferring context: 51B done
#4 DONE 0.0s

#5 [gate2 1/4] FROM docker.io/library/gatepost-build:current@sha256:e4a0a91de74afdf0a473de416fc313c97f889bb459d686a55100f756d17d6456
#5 resolve docker.io/library/gatepost-build:current@sha256:e4a0a91de74afdf0a473de416fc313c97f889bb459d686a55100f756d17d6456 0.0s done
#5 DONE 0.0s

#6 [gate2 internal] load build context
#6 transferring context: 8.54kB done
#6 DONE 0.0s

#7 [gate1 2/4] RUN apt-get update && apt-get install -y --no-install-recommends     iptables     libcurl4-openssl-dev     libssl-dev     curl     && rm -rf /var/lib/apt/lists/*
#7 CACHED

#8 [gate2 3/4] COPY . /src
#8 DONE 0.0s

#9 [gate1 4/4] RUN cmake --preset debug     && cmake --build --preset debug     && python3 tools/gen_tickets.py 100 /src/lab/tickets.txt
#9 0.137 Preset CMake variables:
#9 0.137 
#9 0.137   CMAKE_BUILD_TYPE="Debug"
#9 0.137 
#9 0.137 -- The C compiler identification is GNU 12.2.0
#9 0.142 -- Detecting C compiler ABI info
#9 0.168 -- Detecting C compiler ABI info - done
#9 0.174 -- Check for working C compiler: /usr/bin/cc - skipped
#9 0.175 -- Detecting C compile features
#9 0.175 -- Detecting C compile features - done
#9 0.200 -- Performing Test CMAKE_HAVE_LIBC_PTHREAD
#9 0.224 -- Performing Test CMAKE_HAVE_LIBC_PTHREAD - Success
#9 0.225 -- Found Threads: TRUE
#9 0.265 -- Found Python3: /usr/bin/python3.11 (found version "3.11.2") found components: Interpreter
#9 0.266 -- Configuring done (0.2s)
#9 0.276 -- Generating done (0.0s)
#9 0.276 -- Build files have been written to: /src/build/debug
#9 0.322 [1/37] Building C object CMakeFiles/test_lock_order.dir/tests/test_lock_order.c.o
#9 0.322 [2/37] Building C object CMakeFiles/gate-hub.dir/gate-hub/metrics.c.o
#9 0.325 [3/37] Building C object CMakeFiles/lookup_bench.dir/tools/lookup_bench.c.o
#9 0.325 [4/37] Building C object CMakeFiles/memory_churn.dir/tools/memory_churn.c.o
#9 0.326 [5/37] Building C object CMakeFiles/test_admission.dir/gate-hub/admission.c.o
#9 0.326 [6/37] Building C object CMakeFiles/test_admission.dir/tests/test_admission.c.o
#9 0.328 [7/37] Building C object CMakeFiles/gate.dir/libgate/tickets.c.o
#9 0.328 [8/37] Building C object CMakeFiles/page_faults.dir/tools/page_faults.c.o
#9 0.328 [9/37] Building C object CMakeFiles/gate-hub.dir/gate-hub/admission.c.o
#9 0.328 [10/37] Building C object CMakeFiles/test_lock_order.dir/gate-hub/metrics.c.o
#9 0.329 [11/37] Building C object CMakeFiles/gate.dir/libgate/mapped.c.o
#9 0.331 [12/37] Building C object CMakeFiles/admission_bench.dir/tools/admission_bench.c.o
#9 0.336 [13/37] Linking C executable test_admission
#9 0.337 [14/37] Building C object CMakeFiles/scan_latency.dir/tools/scan_latency.c.o
#9 0.338 [15/37] Building C object CMakeFiles/admission_bench.dir/gate-hub/admission.c.o
#9 0.340 [16/37] Linking C executable test_lock_order
#9 0.343 [17/37] Building C object CMakeFiles/gate_hub_client.dir/gated/hub.c.o
#9 0.345 [18/37] Building C object CMakeFiles/test_ticket_budget.dir/tests/test_ticket_budget.c.o
#9 0.346 [19/37] Building C object CMakeFiles/gate-hub.dir/gate-hub/main.c.o
#9 0.347 [20/37] Building C object CMakeFiles/test_ticket_budget.dir/libgate/tickets.c.o
#9 0.349 [21/37] Linking C executable admission_bench
#9 0.349 [22/37] Building C object CMakeFiles/gate_device.dir/gated/device.c.o
#9 0.350 [23/37] Linking C executable scan_latency
#9 0.354 [24/37] Linking C static library libgate.a
#9 0.354 [25/37] Building C object CMakeFiles/test_tickets.dir/tests/test_tickets.c.o
#9 0.357 [26/37] Building C object CMakeFiles/gated.dir/gated/main.c.o
#9 0.363 [27/37] Linking C executable page_faults
#9 0.363 [28/37] Linking C executable gate-hub
#9 0.363 [29/37] Linking C executable memory_churn
#9 0.363 [30/37] Linking C executable lookup_bench
#9 0.364 [31/37] Linking C static library libgate_hub_client.a
#9 0.365 [32/37] Building C object CMakeFiles/unity.dir/third_party/unity/unity.c.o
#9 0.373 [33/37] Linking C static library libgate_device.a
#9 0.382 [34/37] Linking C static library libunity.a
#9 0.384 [35/37] Linking C executable gated
#9 0.389 [36/37] Linking C executable test_ticket_budget
#9 0.389 [37/37] Linking C executable test_tickets
#9 DONE 0.4s

#10 [hub] exporting to image
#10 exporting layers 0.1s done
#10 exporting manifest sha256:fa0c16c92bbd4da0002376897498f06c90477249f8534bcca49a51e3975b2371 done
#10 exporting config sha256:025d26256047634dc788da328eb0a511012a163fc6cccd83c8e01693214210dc
#10 exporting config sha256:025d26256047634dc788da328eb0a511012a163fc6cccd83c8e01693214210dc done
#10 exporting attestation manifest sha256:bf943cb171de0d6a02dc65520ce1777ab43fcb70f76e8239105b5aa6e0ad4437 0.0s done
#10 exporting manifest list sha256:a6e7566a45fe31ecaffad02fa31f063b291315cf9b66d72dfbc48801e4700ec0 done
#10 naming to docker.io/library/gatepost-venue:local done
#10 unpacking to docker.io/library/gatepost-venue:local 0.0s done
#10 DONE 0.2s

#11 [gate2] exporting to image
#11 exporting layers 0.1s done
#11 exporting manifest sha256:4ad0d7292b34cc97442644103a9f086d8647f98c77991cd6515c5f595c024fd4 done
#11 exporting config sha256:afed648a9fc7cd95587b4c5615ac684d318487e038a8550fba66199887ddb24e done
#11 exporting attestation manifest sha256:68f40622aa573bfef6b71519ff9dcf14d410d2656007da5f51caf24fbb4371d9 0.0s done
#11 exporting manifest list sha256:df37fa6834d4aef5248c945ae6378efbf8d62d7f5856c3b8f00bde381de57a27 done
#11 naming to docker.io/library/gatepost-venue:local done
#11 unpacking to docker.io/library/gatepost-venue:local 0.0s done
#11 DONE 0.2s

#12 [gate1] exporting to image
#12 exporting layers 0.1s done
#12 exporting manifest sha256:fadc0687af0da68e2261dd965ff154fd53af9679f058f349fe313199b441c988 done
#12 exporting config sha256:11698eb2d3324fd527d9b651a40ccfbbbf899017bc95c2650f7c4fd7f60487b7 done
#12 exporting attestation manifest sha256:8b776c1d6009d94270db577c56980a213f1862073185d43008abb4ef5e87c299 0.0s done
#12 exporting manifest list sha256:6fe6e8e9648fd0c95b0a60efd2b678dd355088745c3e9ea1e99b60a520cdf3fc done
#12 naming to docker.io/library/gatepost-venue:local done
#12 unpacking to docker.io/library/gatepost-venue:local 0.0s done
#12 DONE 0.2s

#13 [gate2] resolving provenance for metadata file
#13 DONE 0.0s

#14 [gate1] resolving provenance for metadata file
#14 DONE 0.0s

#15 [hub] resolving provenance for metadata file
#15 DONE 0.0s
 Image gatepost-venue:local Built 
 Image gatepost-venue:local Built 
 Image gatepost-venue:local Built 
 Network gatepost-venue_venue Creating 
 Network gatepost-venue_gates Creating 
 Network gatepost-venue_datacentre Creating 
 Network gatepost-venue_gates Creating 
 Network gatepost-venue_datacentre Creating 
 Network gatepost-venue_venue Creating 
 Network gatepost-venue_datacentre Created 
 Network gatepost-venue_datacentre Created 
 Container gatepost-venue-dc-1 Creating 
 Network gatepost-venue_gates Created 
 Network gatepost-venue_gates Created 
 Container gatepost-venue-gate1-1 Creating 
 Container gatepost-venue-gate2-1 Creating 
 Network gatepost-venue_venue Created 
 Network gatepost-venue_venue Created 
 Container gatepost-venue-hub-1 Creating 
 Container gatepost-venue-router-1 Creating 
 Container gatepost-venue-dc-1 Created 
 Container gatepost-venue-gate1-1 Created 
 Container gatepost-venue-gate2-1 Created 
 Container gatepost-venue-router-1 Created 
 Container gatepost-venue-hub-1 Created 
 Container gatepost-venue-hub-1 Starting 
 Container gatepost-venue-gate1-1 Starting 
 Container gatepost-venue-router-1 Starting 
 Container gatepost-venue-gate2-1 Starting 
 Container gatepost-venue-dc-1 Starting 
 Container gatepost-venue-hub-1 Started 
 Container gatepost-venue-gate1-1 Started 
 Container gatepost-venue-router-1 Started 
 Container gatepost-venue-gate2-1 Started 
 Container gatepost-venue-dc-1 Started 
gate1 ACCEPT; gate2 REJECT then ACCEPT
 Container gatepost-venue-gate1-1 Stopping 
 Container gatepost-venue-dc-1 Stopping 
 Container gatepost-venue-gate2-1 Stopping 
 Container gatepost-venue-router-1 Stopping 
 Container gatepost-venue-hub-1 Stopping 
 Container gatepost-venue-gate2-1 Stopped 
 Container gatepost-venue-gate2-1 Removing 
 Container gatepost-venue-gate1-1 Stopped 
 Container gatepost-venue-gate1-1 Removing 
 Container gatepost-venue-gate2-1 Removed 
 Container gatepost-venue-gate1-1 Removed 
 Container gatepost-venue-hub-1 Stopped 
 Container gatepost-venue-hub-1 Removing 
 Container gatepost-venue-dc-1 Stopped 
 Container gatepost-venue-dc-1 Removing 
 Container gatepost-venue-hub-1 Removed 
 Container gatepost-venue-dc-1 Removed 
 Container gatepost-venue-router-1 Stopped 
 Container gatepost-venue-router-1 Removing 
 Container gatepost-venue-router-1 Removed 
 Network gatepost-venue_gates Removing 
 Network gatepost-venue_venue Removing 
 Network gatepost-venue_datacentre Removing 
 Network gatepost-venue_datacentre Removed 
 Network gatepost-venue_gates Removed 
 Network gatepost-venue_venue Removed 
```
