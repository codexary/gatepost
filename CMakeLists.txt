cmake_minimum_required(VERSION 3.28)
project(gatepost VERSION 1.1.0 LANGUAGES C)
# CMake project(VERSION) accepts numeric components only.
set(PROJECT_VERSION "1.1.0-dev")
set(gatepost_VERSION "${PROJECT_VERSION}")
message(STATUS "Gatepost ${PROJECT_VERSION}")
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wpedantic -Werror)
add_library(gate STATIC libgate/tickets.c libgate/mapped.c libgate/protocol.c libgate/protocol_io.c libgate/durable.c libgate/tls_verify_reason.c libgate/tls_name.c)
target_include_directories(gate PUBLIC libgate)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SODIUM REQUIRED IMPORTED_TARGET libsodium)
add_library(gate_ticket_signature STATIC libgate/ticket_signature.c)
target_include_directories(gate_ticket_signature PUBLIC libgate)
target_link_libraries(gate_ticket_signature PUBLIC PkgConfig::SODIUM)
add_library(gate_security STATIC libgate/security.c)
target_include_directories(gate_security PUBLIC libgate)
target_link_libraries(gate_security PUBLIC PkgConfig::SODIUM)
add_executable(ticket_sign tools/ticket_sign.c)
target_link_libraries(ticket_sign PRIVATE gate_ticket_signature)
if(PkgConfig_FOUND)
    pkg_check_modules(GPIOD QUIET IMPORTED_TARGET libgpiod)
endif()
add_library(gate_device STATIC gated/device.c)
target_include_directories(gate_device PUBLIC gated)
target_link_libraries(gate_device PUBLIC gate)
if(GPIOD_FOUND)
    target_compile_definitions(gate_device PRIVATE HAVE_GPIOD)
    target_link_libraries(gate_device PRIVATE PkgConfig::GPIOD)
endif()
add_library(gate_hub_client STATIC gated/hub.c)
target_include_directories(gate_hub_client PUBLIC gated libgate)
target_link_libraries(gate_hub_client PUBLIC gate gate_security gate_ticket_signature OpenSSL::SSL)
find_package(CURL REQUIRED)
add_library(gate_curl_reason STATIC libgate/curl_failure_reason.c)
target_include_directories(gate_curl_reason PUBLIC libgate)
target_link_libraries(gate_curl_reason PUBLIC CURL::libcurl)
set(GATED_SOURCES gated/main.c gated/ticket_sync.c gated/offline.c gated/arp_watch.c
  gated/verify.c gated/tls.c)
foreach(target gated gated-test)
  add_executable(${target} ${GATED_SOURCES})
  target_link_libraries(${target} PRIVATE gate_device gate_hub_client gate_ticket_signature gate_curl_reason)
endforeach()
target_compile_definitions(gated-test PRIVATE GATEPOST_TEST_BUILD=1)
if(PkgConfig_FOUND)
  pkg_check_modules(SYSTEMD QUIET libsystemd)
  if(SYSTEMD_FOUND)
    foreach(target gated gated-test)
      target_compile_definitions(${target} PRIVATE HAVE_SYSTEMD=1)
      target_include_directories(${target} PRIVATE ${SYSTEMD_INCLUDE_DIRS})
      target_link_libraries(${target} PRIVATE ${SYSTEMD_LIBRARIES})
    endforeach()
  endif()
endif()
add_executable(udp_scan tools/udp_scan.c)
add_executable(scan_latency tools/scan_latency.c)
target_link_libraries(scan_latency PRIVATE m)
add_executable(memory_churn tools/memory_churn.c)
target_link_libraries(memory_churn PRIVATE gate)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_executable(page_faults tools/page_faults.c)
  target_link_libraries(page_faults PRIVATE gate)
  add_executable(lookup_bench tools/lookup_bench.c)
  target_link_libraries(lookup_bench PRIVATE gate)
endif()
find_package(Threads REQUIRED)
set(GATE_HUB_SOURCES gate-hub/main.c gate-hub/admission.c gate-hub/metrics.c
  gate-hub/prometheus.c gate-hub/dc_probe.c gate-hub/alert.c gate-hub/sync.c
  gate-hub/status.c gate-hub/reports.c gate-hub/tls.c gate-hub/queue.c)
foreach(target gate-hub gate-hub-test)
  add_executable(${target} ${GATE_HUB_SOURCES})
  target_link_libraries(${target} PRIVATE gate gate_security gate_ticket_signature Threads::Threads)
endforeach()
target_compile_definitions(gate-hub-test PRIVATE GATEPOST_TEST_BUILD=1)
find_package(OpenSSL REQUIRED)
include_directories(${OPENSSL_INCLUDE_DIR})
foreach(target gated gated-test)
  target_link_libraries(${target} PRIVATE ${OPENSSL_CRYPTO_LIBRARY})
endforeach()
foreach(target gate-hub gate-hub-test)
  target_link_libraries(${target} PRIVATE gate_curl_reason OpenSSL::SSL OpenSSL::Crypto)
endforeach()
add_executable(hub-sync gate-hub/sync_cli.c gate-hub/sync.c gate-hub/prometheus.c)
target_include_directories(hub-sync PRIVATE gate-hub libgate)
target_link_libraries(hub-sync PRIVATE gate gate_curl_reason ${OPENSSL_CRYPTO_LIBRARY} Threads::Threads)
add_executable(test_admission tests/test_admission.c gate-hub/admission.c)
target_include_directories(test_admission PRIVATE gate-hub libgate)
target_link_libraries(test_admission PRIVATE Threads::Threads)
add_test(NAME admission COMMAND test_admission)
add_executable(test_lock_order tests/test_lock_order.c gate-hub/metrics.c)
target_include_directories(test_lock_order PRIVATE gate-hub)
target_link_libraries(test_lock_order PRIVATE Threads::Threads)
add_test(NAME lock_order COMMAND test_lock_order)
set_tests_properties(lock_order PROPERTIES TIMEOUT 2)
add_executable(admission_bench tools/admission_bench.c gate-hub/admission.c)
target_include_directories(admission_bench PRIVATE gate-hub libgate)
target_link_libraries(admission_bench PRIVATE Threads::Threads)
enable_testing()
add_test(NAME device_certs COMMAND sh ${CMAKE_SOURCE_DIR}/tests/test_device_certs.sh)
set_tests_properties(device_certs PROPERTIES TIMEOUT 30)
add_test(NAME uplink_watch COMMAND sh ${CMAKE_SOURCE_DIR}/tests/test_uplink_watch.sh)
add_library(unity STATIC third_party/unity/unity.c)
target_include_directories(unity PUBLIC third_party/unity)
add_executable(test_report_mac tests/test_report_mac.c)
target_link_libraries(test_report_mac PRIVATE gate_security unity)
add_test(NAME report_mac COMMAND test_report_mac)
set_tests_properties(report_mac PROPERTIES TIMEOUT 10)
add_executable(test_ticket_signature tests/test_ticket_signature.c)
target_link_libraries(test_ticket_signature PRIVATE gate_ticket_signature unity)
add_test(NAME ticket_signature COMMAND test_ticket_signature)
add_executable(test_ticket_verify tests/test_ticket_verify.c gated/verify.c)
target_include_directories(test_ticket_verify PRIVATE gated)
target_link_libraries(test_ticket_verify PRIVATE gate_ticket_signature unity)
add_test(NAME ticket_verify COMMAND test_ticket_verify)
add_executable(test_tls_name tests/test_tls_name.c)
target_link_libraries(test_tls_name PRIVATE unity gate)
add_test(NAME tls_name COMMAND test_tls_name)
add_executable(test_ticket_sign tests/test_ticket_sign.c)
target_link_libraries(test_ticket_sign PRIVATE PkgConfig::SODIUM unity)
add_test(NAME ticket_sign COMMAND test_ticket_sign $<TARGET_FILE:ticket_sign>)
add_executable(ticket_list_verify tests/ticket_list_verify.c gated/verify.c)
target_include_directories(ticket_list_verify PRIVATE gated)
target_link_libraries(ticket_list_verify PRIVATE gate_ticket_signature)
set_tests_properties(ticket_signature ticket_sign ticket_verify PROPERTIES TIMEOUT 10)
add_executable(test_protocol tests/test_protocol.c)
target_link_libraries(test_protocol PRIVATE gate unity)
add_test(NAME protocol COMMAND test_protocol)
add_executable(test_tickets tests/test_tickets.c)
target_link_libraries(test_tickets PRIVATE gate unity)
add_test(NAME tickets COMMAND test_tickets)
add_executable(test_barcode_io tests/test_barcode_io.c gated/offline.c
  gate-hub/reports.c gate-hub/admission.c)
target_include_directories(test_barcode_io PRIVATE gate-hub)
target_link_libraries(test_barcode_io PRIVATE gate_device gate_security unity Threads::Threads)
add_test(NAME barcode_io COMMAND test_barcode_io)
set_tests_properties(barcode_io PROPERTIES TIMEOUT 10)
add_executable(test_ticket_budget tests/test_ticket_budget.c libgate/tickets.c)
target_include_directories(test_ticket_budget PRIVATE libgate)
target_compile_definitions(test_ticket_budget PRIVATE GATE_STORE_BUDGET=4096)
target_link_libraries(test_ticket_budget PRIVATE unity)
add_test(NAME ticket_budget COMMAND test_ticket_budget)
add_executable(test_dc_dns tests/test_dc_dns.c)
target_include_directories(test_dc_dns PRIVATE gate-hub)
target_link_libraries(test_dc_dns PRIVATE unity)
add_test(NAME dc_dns_state COMMAND test_dc_dns)
add_executable(test_arp_watch tests/test_arp_watch.c gated/arp_watch.c)
target_include_directories(test_arp_watch PRIVATE gated libgate)
target_link_libraries(test_arp_watch PRIVATE unity)
add_test(NAME arp_watch COMMAND test_arp_watch)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_test(NAME gated_tls COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_gated_tls.py $<TARGET_FILE:gated> $<TARGET_FILE:gated-test>
  $<TARGET_FILE:gate-hub> $<TARGET_FILE:gate-hub-test> $<TARGET_FILE:ticket_sign>)
# The ticket-fetch reason test waits for two 20-second refetches.
set_tests_properties(gated_tls PROPERTIES TIMEOUT 120)
add_test(NAME hub_tls COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_hub_tls.py $<TARGET_FILE:gate-hub> $<TARGET_FILE:gate-hub-test>)
set_tests_properties(hub_tls PROPERTIES TIMEOUT 60)
add_test(NAME tls_failure_reasons COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_tls_failure_reasons.py $<TARGET_FILE:gate-hub> $<TARGET_FILE:gated>)
set_tests_properties(tls_failure_reasons PROPERTIES TIMEOUT 120)
add_test(NAME season_publish COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_season_publish.py $<TARGET_FILE:ticket_sign>
  $<TARGET_FILE:ticket_list_verify> ${CMAKE_SOURCE_DIR}/lab/stub.py)
set_tests_properties(season_publish PROPERTIES TIMEOUT 40)
add_test(NAME ticket_fetch_progress COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_ticket_fetch_progress.py $<TARGET_FILE:gated>)
set_tests_properties(ticket_fetch_progress PROPERTIES TIMEOUT 60)
add_test(NAME device_tls COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_device_tls.py $<TARGET_FILE:gate-hub>)
set_tests_properties(device_tls PROPERTIES TIMEOUT 40)
add_test(NAME gate_port_deadlines COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_gate_port_deadlines.py $<TARGET_FILE:gate-hub>)
set_tests_properties(gate_port_deadlines PROPERTIES TIMEOUT 60)
add_test(NAME second_hello COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_second_hello.py $<TARGET_FILE:gate-hub>)
set_tests_properties(second_hello PROPERTIES TIMEOUT 40)
add_test(NAME hub_mac COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_hub_mac.py $<TARGET_FILE:gate-hub-test>)
set_tests_properties(hub_mac PROPERTIES TIMEOUT 40)
add_test(NAME gate_mac COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_gate_mac.py $<TARGET_FILE:gated> $<TARGET_FILE:gated-test> $<TARGET_FILE:ticket_sign>)
set_tests_properties(gate_mac PROPERTIES TIMEOUT 40)
add_test(NAME signed_gate COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_signed_gate.py $<TARGET_FILE:gated> $<TARGET_FILE:ticket_sign>)
set_tests_properties(signed_gate PROPERTIES TIMEOUT 40)
add_test(NAME signed_gate_logs COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_signed_gate_logs.py $<TARGET_FILE:gated> $<TARGET_FILE:gated-test>
    $<TARGET_FILE:ticket_sign>)
set_tests_properties(signed_gate_logs PROPERTIES TIMEOUT 40)
add_test(NAME device COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_device.py $<TARGET_FILE:gated>)
add_test(NAME logging COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_logging.py $<TARGET_FILE:gated>)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_test(NAME supervisor COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/test_supervisor.py $<TARGET_FILE:gated>)
endif()
add_test(NAME hub_integration COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_hub_integration.py $<TARGET_FILE:gated-test> $<TARGET_FILE:gate-hub-test>)
add_test(NAME operator_logs COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/scripts/quick-start.py $<TARGET_FILE:gated-test> $<TARGET_FILE:gate-hub-test>)
add_test(NAME hub_link_logs COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_hub_link_logs.py $<TARGET_FILE:gated-test>)
add_test(NAME metrics_failure COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_metrics_failure.py $<TARGET_FILE:gate-hub-test>)
add_test(NAME sync_metrics COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_sync_metrics.py $<TARGET_FILE:gate-hub-test>)
add_test(NAME hub_season_reload COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_hub_season_reload.py
  $<TARGET_FILE:gate-hub-test> $<TARGET_FILE:ticket_sign>)
set_tests_properties(hub_season_reload PROPERTIES TIMEOUT 90)
add_test(NAME hub_season_report_switch COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_hub_season_report_switch.py
  $<TARGET_FILE:gate-hub-test> $<TARGET_FILE:ticket_sign>)
set_tests_properties(hub_season_report_switch PROPERTIES TIMEOUT 90 RESOURCE_LOCK status_ports)
add_test(NAME hub_served_list COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_hub_served_list.py
  $<TARGET_FILE:gate-hub-test> $<TARGET_FILE:ticket_sign>)
set_tests_properties(hub_served_list PROPERTIES TIMEOUT 40)
add_test(NAME hub_tickets_send_change COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_hub_tickets_send_change.py
  $<TARGET_FILE:gate-hub-test> $<TARGET_FILE:ticket_sign>)
set_tests_properties(hub_tickets_send_change PROPERTIES TIMEOUT 240)
add_test(NAME monitoring_config COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_monitoring_config.py $<TARGET_FILE:gate-hub-test>)
add_test(NAME hub_shutdown COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_hub_shutdown.py $<TARGET_FILE:gate-hub-test>)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_test(NAME sync_pending COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/test_sync_pending.py $<TARGET_FILE:gated>)
  add_test(NAME sync_reap COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/test_sync_reap.py $<TARGET_FILE:gated>)
  add_test(NAME sync_empty COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/test_sync_empty.py $<TARGET_FILE:gated>)
endif()
add_test(NAME mapped_reload COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_mapped_reload.py $<TARGET_FILE:gated>)
add_test(NAME dc_dns_failure COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_dc_dns_failure.py $<TARGET_FILE:gate-hub-test>)
add_test(NAME mail_alert COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_mail_alert.py $<TARGET_FILE:gate-hub-test>)
add_test(NAME dc_alerts COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_dc_alerts.py $<TARGET_FILE:gate-hub-test>)
set_tests_properties(dc_alerts PROPERTIES TIMEOUT 150)
add_test(NAME http_distribution COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_http.py $<TARGET_FILE:gated-test> $<TARGET_FILE:gate-hub-test>)
add_test(NAME ticket_reply_count COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_ticket_reply_count.py $<TARGET_FILE:gate-hub-test>)
set_tests_properties(ticket_reply_count PROPERTIES TIMEOUT 60)
add_test(NAME http_sync_integrity COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_http_sync.py $<TARGET_FILE:hub-sync>)
add_test(NAME hub_sync_stale_etag COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_hub_sync_stale_etag.py $<TARGET_FILE:hub-sync>)
set_tests_properties(hub_sync_stale_etag PROPERTIES TIMEOUT 20)
add_test(NAME protocol_compat COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_protocol_compat.py $<TARGET_FILE:gate-hub-test>)
add_test(NAME gate_list_version COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_gate_list_version.py $<TARGET_FILE:gated-test> $<TARGET_FILE:gate-hub-test>)
set_tests_properties(gate_list_version PROPERTIES TIMEOUT 90)
add_test(NAME protocol_probe_timeout COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_probe_timeout.py $<TARGET_FILE:gate-hub-test>)

add_test(NAME udp_scan COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_udp_scan.py $<TARGET_FILE:udp_scan>)
add_test(NAME offline_reports COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_offline_reports.py $<TARGET_FILE:gated-test> $<TARGET_FILE:gate-hub-test>)
add_test(NAME offline_offset COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_offline_offset.py $<TARGET_FILE:gated-test> $<TARGET_FILE:gate-hub-test>)
set_tests_properties(offline_offset PROPERTIES TIMEOUT 35)
add_test(NAME offline_refusal COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_offline_refusal.py $<TARGET_FILE:gated-test> $<TARGET_FILE:gate-hub-test>)
set_tests_properties(offline_refusal PROPERTIES TIMEOUT 20)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_test(NAME offline_fsync COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/test_offline_fsync.py $<TARGET_FILE:gated-test>)
  add_test(NAME report_fsync COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/test_report_fsync.py $<TARGET_FILE:gate-hub-test>)
  add_test(NAME alert_state_fsync COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/test_alert_state_fsync.py $<TARGET_FILE:gate-hub-test>)
  add_test(NAME ticket_install_fsync COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/test_ticket_install_fsync.py $<TARGET_FILE:gated-test>)
  add_test(NAME hub_sync_fsync COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/test_hub_sync_fsync.py $<TARGET_FILE:hub-sync>)
  add_test(NAME hub_season_fsync COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/test_hub_season_fsync.py $<TARGET_FILE:gate-hub-test>)
  set_tests_properties(hub_season_fsync PROPERTIES TIMEOUT 30 RESOURCE_LOCK status_ports)
endif()
add_test(NAME status_deadline COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_status_deadline.py $<TARGET_FILE:gate-hub-test> $<TARGET_FILE:gate-hub>)
add_test(NAME status_tls_workers COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_SOURCE_DIR}/tests/test_status_tls_workers.py $<TARGET_FILE:gate-hub>)
set_tests_properties(status_tls_workers PROPERTIES TIMEOUT 120)
set_tests_properties(gated_tls hub_tls device_tls second_hello tls_failure_reasons ticket_fetch_progress http_distribution ticket_reply_count offline_reports protocol_compat gate_list_version status_deadline status_tls_workers sync_metrics hub_season_reload hub_served_list hub_tickets_send_change monitoring_config dc_alerts
  PROPERTIES RESOURCE_LOCK status_ports)

install(TARGETS gated RUNTIME DESTINATION usr/bin COMPONENT gate)
install(TARGETS gate-hub RUNTIME DESTINATION usr/bin COMPONENT hub)
install(PROGRAMS packaging/run-gated.sh DESTINATION usr/lib/gatepost RENAME run-gated COMPONENT gate)
install(PROGRAMS packaging/run-gate-hub.sh DESTINATION usr/lib/gatepost RENAME run-gate-hub COMPONENT hub)
install(FILES packaging/gated.service DESTINATION usr/lib/systemd/system COMPONENT gate)
install(FILES packaging/gate-hub.service DESTINATION usr/lib/systemd/system COMPONENT hub)
install(FILES config/gated.env.example DESTINATION etc/gatepost RENAME gated.env COMPONENT gate)
install(FILES config/gate-hub.env.example DESTINATION etc/gatepost RENAME gate-hub.env COMPONENT hub)
install(FILES config/hub.conf.example DESTINATION etc/gatepost RENAME hub.conf COMPONENT hub)

set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGING_INSTALL_PREFIX "/")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_CONTACT "Gatepost maintainers <security@elsworne.example>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Gatepost venue admission services")
set(CPACK_DEB_COMPONENT_INSTALL ON)
set(CPACK_COMPONENTS_ALL gate hub)
set(CPACK_DEBIAN_GATE_PACKAGE_NAME gatepost-gated)
set(CPACK_DEBIAN_HUB_PACKAGE_NAME gatepost-gate-hub)
set(CPACK_DEBIAN_GATE_PACKAGE_DEPENDS "adduser, libc6, libcurl4, libssl3, libsodium23, libgpiod2, libsystemd0")
set(CPACK_DEBIAN_HUB_PACKAGE_DEPENDS "adduser, libc6, libcurl4, libssl3, libsodium23")
set(CPACK_DEBIAN_GATE_PACKAGE_CONTROL_EXTRA
  "${CMAKE_SOURCE_DIR}/packaging/postinst;${CMAKE_SOURCE_DIR}/packaging/gate-control/conffiles")
set(CPACK_DEBIAN_HUB_PACKAGE_CONTROL_EXTRA
  "${CMAKE_SOURCE_DIR}/packaging/postinst;${CMAKE_SOURCE_DIR}/packaging/hub-control/conffiles")
include(CPack)
