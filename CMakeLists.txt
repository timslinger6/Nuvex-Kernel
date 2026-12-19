cmake_minimum_required(VERSION 3.28)
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
project(NuvexKernel VERSION 0.5.0 LANGUAGES C CXX ASM)

option(NUVEX_DEBUG_BUILD "Enable kernel diagnostics and debug features" ON)
option(NUVEX_TEST_OS "Build the standalone Nuvex Test OS instead of the kernel idle entry" OFF)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(NUVEX_KERNEL_SOURCES
    kernel/languages/cpp_runtime.cpp
    kernel/languages/language_init.c
    kernel/security/cpu_security.c
    kernel/security/c23_security.c
    kernel/security/stack_protector.c
    arch/x86_64/entry.S
    arch/x86_64/descriptors.S
    arch/x86_64/interrupts.S
    kernel/panic/panic.c
    kernel/core/event.c
    kernel/fs/nuvexfs.c
    kernel/fs/nexusfs_disk.c
    kernel/fs/nexusfs_runtime.c
    kernel/memory/pmm.c
    kernel/memory/heap.c
    kernel/memory/memory.c
    kernel/memory/vm.c
    kernel/shell/shell.c
    kernel/console/console.c
    arch/x86_64/cpu.c
    arch/x86_64/cpu_info.c
    arch/x86_64/descriptors.c
    arch/x86_64/interrupts.c
    drivers/serial/serial.c
    drivers/pci/pci.c
    drivers/pic/pic.c
    drivers/timer/pit.c
    drivers/keyboard/keyboard.c
)

if(NUVEX_TEST_OS)
    list(APPEND NUVEX_KERNEL_SOURCES test-os/kernel.c test-os/desktop.c)
else()
    list(APPEND NUVEX_KERNEL_SOURCES kernel/core/kernel.c)
endif()

add_executable(nuvex-kernel.elf ${NUVEX_KERNEL_SOURCES})
target_include_directories(nuvex-kernel.elf PRIVATE include)

target_compile_options(nuvex-kernel.elf PRIVATE
    $<$<COMPILE_LANGUAGE:C>:-ffreestanding>
    $<$<COMPILE_LANGUAGE:C>:-fstack-protector-strong>
    $<$<COMPILE_LANGUAGE:C>:-mstack-protector-guard=global>
    $<$<COMPILE_LANGUAGE:C>:-fno-pic>
    $<$<COMPILE_LANGUAGE:C>:-fno-pie>
    $<$<COMPILE_LANGUAGE:C>:-mno-red-zone>
    $<$<COMPILE_LANGUAGE:C>:-mcmodel=kernel>
    $<$<COMPILE_LANGUAGE:C>:-Wall>
    $<$<COMPILE_LANGUAGE:C>:-Wextra>
    $<$<COMPILE_LANGUAGE:C>:-Werror>
    $<$<COMPILE_LANGUAGE:CXX>:-ffreestanding>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-use-cxa-atexit>
    $<$<COMPILE_LANGUAGE:CXX>:-fstack-protector-strong>
    $<$<COMPILE_LANGUAGE:CXX>:-mstack-protector-guard=global>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-pic>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-pie>
    $<$<COMPILE_LANGUAGE:CXX>:-mno-red-zone>
    $<$<COMPILE_LANGUAGE:CXX>:-mcmodel=kernel>
    $<$<COMPILE_LANGUAGE:CXX>:-Wall>
    $<$<COMPILE_LANGUAGE:CXX>:-Wextra>
    $<$<COMPILE_LANGUAGE:CXX>:-Werror>
    $<$<COMPILE_LANGUAGE:ASM>:-ffreestanding>
    $<$<COMPILE_LANGUAGE:ASM>:-fno-pic>
)

if(NUVEX_DEBUG_BUILD)
    target_compile_definitions(nuvex-kernel.elf PRIVATE NUVEX_DEBUG_BUILD=1)
    target_compile_options(nuvex-kernel.elf PRIVATE $<$<COMPILE_LANGUAGE:C>:-O0> $<$<COMPILE_LANGUAGE:C>:-g> $<$<COMPILE_LANGUAGE:CXX>:-O0> $<$<COMPILE_LANGUAGE:CXX>:-g>)
else()
    target_compile_definitions(nuvex-kernel.elf PRIVATE NUVEX_DEBUG_BUILD=0 NDEBUG=1)
    target_compile_options(nuvex-kernel.elf PRIVATE $<$<COMPILE_LANGUAGE:C>:-O2> $<$<COMPILE_LANGUAGE:CXX>:-O2>)
endif()

if(NUVEX_TEST_OS)
    target_compile_definitions(nuvex-kernel.elf PRIVATE NUVEX_TEST_OS=1)
endif()

target_link_options(nuvex-kernel.elf PRIVATE
    -nostdlib
    -fuse-ld=lld
    -Wl,--build-id=none
    "-Wl,-T,${CMAKE_SOURCE_DIR}/linker/x86_64.ld"
)

set_target_properties(nuvex-kernel.elf PROPERTIES OUTPUT_NAME "nuvex-kernel" SUFFIX ".elf")
set_property(TARGET nuvex-kernel.elf APPEND PROPERTY LINK_DEPENDS "${CMAKE_SOURCE_DIR}/linker/x86_64.ld")
find_program(NUVEX_CARGO_EXECUTABLE cargo REQUIRED)
set(NUVEX_RUST_MANIFEST "${CMAKE_SOURCE_DIR}/rust/nuvex-security/Cargo.toml")
set(NUVEX_RUST_TARGET_DIR "${CMAKE_BINARY_DIR}/rust")
set(NUVEX_RUST_ARCHIVE "${NUVEX_RUST_TARGET_DIR}/x86_64-unknown-none/release/libnuvex_security.a")

add_custom_command(
    OUTPUT "${NUVEX_RUST_ARCHIVE}"
    COMMAND "${CMAKE_COMMAND}" -E env "CARGO_TARGET_DIR=${NUVEX_RUST_TARGET_DIR}"
        "${NUVEX_CARGO_EXECUTABLE}" build
        --manifest-path "${NUVEX_RUST_MANIFEST}"
        --target x86_64-unknown-none
        --release
        --offline
    DEPENDS
        "${CMAKE_SOURCE_DIR}/rust/nuvex-security/Cargo.toml"
        "${CMAKE_SOURCE_DIR}/rust/nuvex-security/src/lib.rs"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/rust/nuvex-security"
    VERBATIM
)

add_custom_target(nuvex-rust-security-build DEPENDS "${NUVEX_RUST_ARCHIVE}")
add_dependencies(nuvex-kernel.elf nuvex-rust-security-build)
target_link_libraries(nuvex-kernel.elf PRIVATE "${NUVEX_RUST_ARCHIVE}")
find_program(
    NUVEX_ZIG_EXECUTABLE
    NAMES zig.exe zig
    HINTS "$ENV{USERPROFILE}/Downloads/zig-x86_64-windows-0.17.1/zig-x86_64-windows-0.17.1"
    REQUIRED
)
execute_process(COMMAND "${NUVEX_ZIG_EXECUTABLE}" version
    OUTPUT_VARIABLE NUVEX_ZIG_VERSION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE NUVEX_ZIG_VERSION_RESULT
)
if(NOT NUVEX_ZIG_VERSION_RESULT EQUAL 0 OR NOT NUVEX_ZIG_VERSION STREQUAL "0.17.1")
    message(FATAL_ERROR "Nuvex Kernel requires Zig 0.17.1; found ${NUVEX_ZIG_VERSION}")
endif()
set(NUVEX_ZIG_SOURCE "${CMAKE_SOURCE_DIR}/kernel/languages/zig_security.zig")
set(NUVEX_ZIG_OBJECT "${CMAKE_BINARY_DIR}/zig/zig_security.o")

add_custom_command(
    OUTPUT "${NUVEX_ZIG_OBJECT}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/zig"
    COMMAND "${NUVEX_ZIG_EXECUTABLE}" build-obj
        "${NUVEX_ZIG_SOURCE}"
        -target x86_64-freestanding-none
        -O ReleaseFast
        -fno-strip
        "-femit-bin=${NUVEX_ZIG_OBJECT}"
    DEPENDS "${NUVEX_ZIG_SOURCE}"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    VERBATIM
)

set_source_files_properties("${NUVEX_ZIG_OBJECT}" PROPERTIES
    EXTERNAL_OBJECT TRUE
    GENERATED TRUE
)
target_sources(nuvex-kernel.elf PRIVATE "${NUVEX_ZIG_OBJECT}")
