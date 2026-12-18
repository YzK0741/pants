add_executable(test_thread_context test_thread_context.cpp)
target_link_libraries(test_thread_context PRIVATE base)
add_test(NAME thread_context COMMAND test_thread_context)

add_executable(test_log_basic test_log_basic.cpp)
target_link_libraries(test_log_basic PRIVATE utility)
add_test(NAME log_basic COMMAND test_log_basic)

add_executable(test_log_thread_exit test_log_thread_exit.cpp)
target_link_libraries(test_log_thread_exit PRIVATE utility)
add_test(NAME log_thread_exit COMMAND test_log_thread_exit)

add_executable(test_log_fatal test_log_fatal.cpp)
target_link_libraries(test_log_fatal PRIVATE utility)
add_test(NAME log_fatal COMMAND test_log_fatal)

add_executable(test_log_features test_log_features.cpp)
target_link_libraries(test_log_features PRIVATE utility)
add_test(NAME log_features COMMAND test_log_features)

add_executable(test_log_fiber_id test_log_fiber_id.cpp)
target_link_libraries(test_log_fiber_id PRIVATE utility fiber)
add_test(NAME log_fiber_id COMMAND test_log_fiber_id)

add_executable(test_panic test_panic.cpp)
target_link_libraries(test_panic PRIVATE base)
add_test(NAME panic_aborts COMMAND test_panic)


add_executable(test_fiber test_fiber.cpp)
target_link_libraries(test_fiber PRIVATE fiber)
add_test(NAME fiber COMMAND test_fiber)

add_executable(test_fiber_tomb test_fiber_tomb.cpp)
target_link_libraries(test_fiber_tomb PRIVATE fiber)
add_test(NAME fiber_tomb COMMAND test_fiber_tomb)
add_executable(test_scheduler test_scheduler.cpp)
target_link_libraries(test_scheduler PRIVATE scheduler)
add_test(NAME scheduler COMMAND test_scheduler)
add_executable(test_timer test_timer.cpp)
target_link_libraries(test_timer PRIVATE timer)
add_test(NAME timer COMMAND test_timer)
add_executable(test_iomanager test_iomanager.cpp)
target_link_libraries(test_iomanager PRIVATE iomanager)
add_test(NAME iomanager COMMAND test_iomanager)
add_executable(test_hook test_hook.cpp)
target_link_libraries(test_hook PRIVATE hook)
add_test(NAME hook COMMAND test_hook)
add_executable(test_mutex test_mutex.cpp)
target_link_libraries(test_mutex PRIVATE mutex)
add_test(NAME mutex COMMAND test_mutex)
add_executable(test_config test_config.cpp)
target_link_libraries(test_config PRIVATE config)
add_test(NAME config COMMAND test_config)
add_executable(test_text test_text.cpp)
target_link_libraries(test_text PRIVATE utility)
add_test(NAME text COMMAND test_text)

add_executable(test_filesystem test_filesystem.cpp)
target_link_libraries(test_filesystem PRIVATE utility)
add_test(NAME filesystem COMMAND test_filesystem)

add_executable(test_diagnostics test_diagnostics.cpp)
target_link_libraries(test_diagnostics PRIVATE utility)
add_test(NAME diagnostics COMMAND test_diagnostics)

add_executable(test_thread test_thread.cpp)
target_link_libraries(test_thread PRIVATE utility)
add_test(NAME thread COMMAND test_thread)

add_executable(test_clock test_clock.cpp)
target_link_libraries(test_clock PRIVATE utility_clock)
add_test(NAME clock COMMAND test_clock)

add_executable(test_fiber_threads test_fiber_threads.cpp)
target_link_libraries(test_fiber_threads PRIVATE fiber scheduler)
add_test(NAME fiber_threads COMMAND test_fiber_threads)

add_executable(test_net_address test_net_address.cpp)
target_link_libraries(test_net_address PRIVATE net_address)
add_test(NAME net_address COMMAND test_net_address)

add_executable(test_net_endpoint test_net_endpoint.cpp)
target_link_libraries(test_net_endpoint PRIVATE net_endpoint)
add_test(NAME net_endpoint COMMAND test_net_endpoint)

add_executable(test_net_socket test_net_socket.cpp)
target_link_libraries(test_net_socket PRIVATE net_socket)
add_test(NAME net_socket COMMAND test_net_socket)

add_executable(test_net_buffer test_net_buffer.cpp)
target_link_libraries(test_net_buffer PRIVATE net_buffer)
add_test(NAME net_buffer COMMAND test_net_buffer)

add_executable(test_net_listener test_net_listener.cpp)
target_link_libraries(test_net_listener PRIVATE net_listener iomanager)
add_test(NAME net_listener COMMAND test_net_listener)

add_executable(test_net_tcp_server test_net_tcp_server.cpp)
target_link_libraries(test_net_tcp_server PRIVATE net_tcp_server iomanager)
add_test(NAME net_tcp_server COMMAND test_net_tcp_server)
