cmake_minimum_required(VERSION 3.28)
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
project(NuvexKernel VERSION 0.4.0 LANGUAGES C ASM)

option(NUVEX_DEBUG_BUILD "Enable kernel diagnostics and debug features" ON)
option(NUVEX_TEST_OS "Build the standalone Nuvex Test OS instead of the kernel idle entry" OFF)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(NUVEX_KERNEL_SOURCES
    arch/x86_64/entry.S
    arch/x86_64/descriptors.S
    arch/x86_64/interrupts.S
    kernel/panic/panic.c
    kernel/core/event.c
    kernel/fs/nuvexfs.c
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
    $<$<COMPILE_LANGUAGE:C>:-fno-stack-protector>
    $<$<COMPILE_LANGUAGE:C>:-fno-pic>
    $<$<COMPILE_LANGUAGE:C>:-fno-pie>
    $<$<COMPILE_LANGUAGE:C>:-mno-red-zone>
    $<$<COMPILE_LANGUAGE:C>:-mcmodel=kernel>
    $<$<COMPILE_LANGUAGE:C>:-Wall>
    $<$<COMPILE_LANGUAGE:C>:-Wextra>
    $<$<COMPILE_LANGUAGE:C>:-Werror>
    $<$<COMPILE_LANGUAGE:ASM>:-ffreestanding>
    $<$<COMPILE_LANGUAGE:ASM>:-fno-pic>
)

if(NUVEX_DEBUG_BUILD)
    target_compile_definitions(nuvex-kernel.elf PRIVATE NUVEX_DEBUG_BUILD=1)
    target_compile_options(nuvex-kernel.elf PRIVATE $<$<COMPILE_LANGUAGE:C>:-O0> $<$<COMPILE_LANGUAGE:C>:-g>)
else()
    target_compile_definitions(nuvex-kernel.elf PRIVATE NUVEX_DEBUG_BUILD=0 NDEBUG=1)
    target_compile_options(nuvex-kernel.elf PRIVATE $<$<COMPILE_LANGUAGE:C>:-O2>)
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
