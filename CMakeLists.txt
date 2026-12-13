cmake_minimum_required(VERSION 4.4)
project(pants)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)

add_executable(pants main.cpp)


if (NOT WIN32)
    add_subdirectory(third_party/mimalloc)
endif ()

add_compile_options(
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
        $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
        $<$<COMPILE_LANGUAGE:CXX>:-fomit-frame-pointer>
)


add_library(base)
target_sources(base PUBLIC
        FILE_SET CXX_MODULES
        FILES
        source/base/base.cppm
)

add_library(utility_terminate)
target_sources(utility_terminate PUBLIC
        FILE_SET CXX_MODULES
        FILES
        source/utility/terminate/terminate.cppm
)
target_sources(utility_terminate PRIVATE
        source/utility/terminate/terminate.cpp
)
target_link_libraries(utility_terminate PUBLIC base)

if (NOT WIN32)
    enable_language(ASM)

    add_library(fiber)
    target_sources(fiber PUBLIC
            FILE_SET CXX_MODULES
            FILES
            source/fiber/fiber.cppm
            source/fiber/stack_resource.cppm
            source/fiber/tomb.cppm
    )
    if (CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
        set(pants_fcontext_asm
                third_party/fcontext/asm/make_aarch64_aapcs_elf_gas.S
                third_party/fcontext/asm/jump_aarch64_aapcs_elf_gas.S
        )
    elseif (CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64)$")
        set(pants_fcontext_asm
                third_party/fcontext/asm/make_x86_64_sysv_elf_gas.S
                third_party/fcontext/asm/jump_x86_64_sysv_elf_gas.S
        )
    else ()
        message(FATAL_ERROR "fiber 目前只提供 x86_64 与 aarch64 的 fcontext 汇编实现")
    endif ()

    target_sources(fiber PRIVATE
            source/fiber/fiber.cpp
            source/fiber/stack_resource.cpp
            source/fiber/tomb.cpp
            ${pants_fcontext_asm}
    )
    target_link_libraries(fiber PRIVATE log)
endif ()

add_library(scheduler)
target_sources(scheduler PUBLIC
        FILE_SET CXX_MODULES
        FILES
        source/scheduler/scheduler.cppm
)
target_sources(scheduler PRIVATE
        source/scheduler/scheduler.cpp
)
target_link_libraries(scheduler PUBLIC fiber hook_control PRIVATE base log)
add_library(timer)
target_sources(timer PUBLIC
        FILE_SET CXX_MODULES
        FILES
        source/timer/timer.cppm
)
target_sources(timer PRIVATE
        source/timer/timer.cpp
)
target_link_libraries(timer PRIVATE log)

add_library(iomanager)
target_sources(iomanager PUBLIC
        FILE_SET CXX_MODULES
        FILES
        source/iomanager/iomanager.cppm
)
target_sources(iomanager PRIVATE
        source/iomanager/iomanager.cpp
)
target_link_libraries(iomanager PUBLIC scheduler timer PRIVATE fiber log)

if (NOT WIN32)
    add_library(config)
    target_sources(config PUBLIC
            FILE_SET CXX_MODULES
            FILES
            source/config/config.cppm
    )
    target_sources(config PRIVATE
            source/config/config.cpp
    )
    target_include_directories(config PRIVATE third_party/toml)
    target_link_libraries(config PRIVATE log)
endif ()

add_library(mutex)
target_sources(mutex PUBLIC
        FILE_SET CXX_MODULES
        FILES
        source/mutex/mutex.cppm
)

add_library(fd_manager)
target_sources(fd_manager PUBLIC
        FILE_SET CXX_MODULES
        FILES
        source/fd_manager/fd_manager.cppm
)
target_sources(fd_manager PRIVATE
        source/fd_manager/fd_manager.cpp
)

if (NOT WIN32)
    add_library(hook_control)
    target_sources(hook_control PUBLIC
            FILE_SET CXX_MODULES
            FILES
            source/hook/hook_control.cppm
    )
    target_sources(hook_control PRIVATE
            source/hook/hook_control.cpp
    )

    add_library(hook)
    target_sources(hook PUBLIC
            FILE_SET CXX_MODULES
            FILES
            source/hook/hook.cppm
    )
    target_sources(hook PRIVATE
            source/hook/hook.cpp
    )
    target_link_libraries(hook PUBLIC iomanager fd_manager hook_control PRIVATE fiber timer log ${CMAKE_DL_LIBS})
endif ()

if (NOT WIN32)
    add_library(utility_clock)
    target_sources(utility_clock PUBLIC
            FILE_SET CXX_MODULES
            FILES
            source/utility/clock/clock.cppm
    )
    target_sources(utility_clock PRIVATE
            source/utility/clock/clock.cpp
    )
endif ()

add_library(log)
target_sources(log PUBLIC
        FILE_SET CXX_MODULES
        FILES
        source/log/log.cppm
)
target_sources(log PRIVATE
        source/log/log_core.cpp
)
target_link_libraries(log PUBLIC base PRIVATE utility_clock)

add_library(utility)
target_sources(utility PUBLIC
        FILE_SET CXX_MODULES
        FILES
        source/utility/utility.cppm
        source/utility/text/text.cppm
        source/utility/filesystem/filesystem.cppm
        source/utility/diagnostics/diagnostics.cppm
        source/utility/thread/thread.cppm
)
target_sources(utility PRIVATE
        source/utility/text/text.cpp
        source/utility/filesystem/filesystem.cpp
        source/utility/diagnostics/diagnostics.cpp
        source/utility/thread/thread.cpp
)
target_link_libraries(utility PUBLIC base log utility_clock utility_terminate)

target_link_libraries(pants PUBLIC utility)

if (NOT WIN32)
    add_executable(bench_log bench/bench_log.cpp)
    target_link_libraries(bench_log PRIVATE log)

    add_executable(bench_stack bench/bench_stack.cpp)
    target_link_libraries(bench_stack PRIVATE fiber)

    add_executable(sched_bench bench/sched_bench.cpp)
    target_link_libraries(sched_bench PRIVATE scheduler)
endif ()

if (NOT WIN32)
    add_library(memory)
    target_sources(memory PRIVATE
            source/memory/alloc.cpp
    )
    target_link_libraries(memory PRIVATE mimalloc_vendored)
    target_link_libraries(memory PUBLIC base)
    target_link_libraries(pants PRIVATE memory)
endif ()

if (NOT WIN32)
    add_library(net_address)
    target_sources(net_address PUBLIC
            FILE_SET CXX_MODULES
            FILES
            source/net/address/address.cppm
    )
    target_sources(net_address PRIVATE
            source/net/address/address.cpp
    )
endif ()

if (NOT WIN32)
    add_library(net_endpoint)
    target_sources(net_endpoint PUBLIC
            FILE_SET CXX_MODULES
            FILES
            source/net/endpoint/endpoint.cppm
    )
    target_sources(net_endpoint PRIVATE
            source/net/endpoint/endpoint.cpp
    )
    target_link_libraries(net_endpoint PUBLIC net_address)
endif ()

if (NOT WIN32)
    add_library(net_connection)
    target_sources(net_connection PUBLIC
            FILE_SET CXX_MODULES
            FILES
            source/net/connection/connection.cppm
    )
    target_sources(net_connection PRIVATE
            source/net/connection/connection.cpp
    )
    target_link_libraries(net_connection PUBLIC net_endpoint net_socket
            PRIVATE scheduler fiber)
endif ()

if (NOT WIN32)
    add_library(net_tcp_server)
    target_sources(net_tcp_server PUBLIC
            FILE_SET CXX_MODULES
            FILES
            source/net/tcp_server/tcp_server.cppm
    )
    target_sources(net_tcp_server PRIVATE
            source/net/tcp_server/tcp_server.cpp
    )
    target_link_libraries(net_tcp_server PUBLIC net_connection net_listener)
endif ()

if (NOT WIN32)
    add_executable(http_hello examples/http_hello.cpp)
    target_link_libraries(http_hello PRIVATE net_tcp_server iomanager)
endif ()


if (NOT WIN32)
    add_library(net_buffer)
    target_sources(net_buffer PUBLIC
            FILE_SET CXX_MODULES
            FILES
            source/net/buffer/buffer.cppm
    )
    target_sources(net_buffer PRIVATE
            source/net/buffer/buffer.cpp
    )
endif ()

if (NOT WIN32)
    add_library(net_listener)
    target_sources(net_listener PUBLIC
            FILE_SET CXX_MODULES
            FILES
            source/net/listener/listener.cppm
    )
    target_sources(net_listener PRIVATE
            source/net/listener/listener.cpp
    )
    target_link_libraries(net_listener PUBLIC net_socket PRIVATE scheduler fiber iomanager)
endif ()

if (NOT WIN32)
    find_package(OpenSSL REQUIRED)

    add_library(net_socket)
    target_sources(net_socket PUBLIC
            FILE_SET CXX_MODULES
            FILES
            source/net/socket/socket.cppm
    )
    target_sources(net_socket PRIVATE
            source/net/socket/socket.cpp
    )
    target_link_libraries(net_socket PUBLIC net_endpoint
            PRIVATE hook OpenSSL::SSL OpenSSL::Crypto)
endif ()


include(CTest)
if (BUILD_TESTING)
    add_subdirectory(tests)
endif ()
