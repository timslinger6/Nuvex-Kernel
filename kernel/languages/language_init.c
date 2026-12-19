#include <nuvex/language_abi.h>
#include <nuvex/panic.h>
#include <nuvex/serial.h>

static void verify_secure_primitives(void)
{
    static const uint8_t expected[] = { 0x31U, 0x32U, 0x33U, 0x34U };
    static const uint8_t different[] = { 0x31U, 0x32U, 0x33U, 0x35U };
    uint8_t c23_secret[] = { 1U, 2U, 3U, 4U };
    uint8_t cpp_secret[] = { 1U, 2U, 3U, 4U };
    uint8_t rust_secret[] = { 1U, 2U, 3U, 4U };
    uint8_t zig_secret[] = { 1U, 2U, 3U, 4U };

    if (nuvex_c23_constant_time_equal(expected, expected, sizeof(expected)) != 1U ||
        nuvex_c23_constant_time_equal(expected, different, sizeof(expected)) != 0U ||
        nuvex_cpp_constant_time_equal(expected, expected, sizeof(expected)) != 1U ||
        nuvex_cpp_constant_time_equal(expected, different, sizeof(expected)) != 0U ||
        nuvex_rust_constant_time_equal(expected, expected, sizeof(expected)) != 1U ||
        nuvex_rust_constant_time_equal(expected, different, sizeof(expected)) != 0U ||
        nuvex_zig_constant_time_equal(expected, expected, sizeof(expected)) != 1U ||
        nuvex_zig_constant_time_equal(expected, different, sizeof(expected)) != 0U)
        nuvex_panic_raise(NUVEX_PANIC_KERNEL_INTERNAL, "CONSTANT-TIME COMPARISON SELF-TEST FAILED");

    nuvex_c23_secure_zero(c23_secret, sizeof(c23_secret));
    nuvex_cpp_secure_zero(cpp_secret, sizeof(cpp_secret));
    nuvex_rust_secure_zero(rust_secret, sizeof(rust_secret));
    nuvex_zig_secure_zero(zig_secret, sizeof(zig_secret));

    for (uint32_t i = 0; i < sizeof(c23_secret); ++i) {
        if (c23_secret[i] != 0U || cpp_secret[i] != 0U ||
            rust_secret[i] != 0U || zig_secret[i] != 0U)
            nuvex_panic_raise(NUVEX_PANIC_KERNEL_INTERNAL, "SECURE MEMORY ZERO SELF-TEST FAILED");
    }
}

void nuvex_language_runtimes_initialize(void)
{
    static const uint8_t crc_test[] = { '1','2','3','4','5','6','7','8','9' };
    uint64_t sum = 0U;

    if (nuvex_c23_language_version() != 2023U ||
        nuvex_c23_range_valid(0U, 512U, 512U) != 1U ||
        nuvex_c23_range_valid(UINT64_MAX, 2U, 512U) != 0U)
        nuvex_panic_raise(NUVEX_PANIC_KERNEL_INTERNAL, "C23 SECURITY RUNTIME SELF-TEST FAILED");

    if (nuvex_cpp_language_version() != 23U ||
        nuvex_cpp_checked_add_u64(20U, 22U, &sum) != 1U ||
        sum != 42U ||
        nuvex_cpp_checked_add_u64(UINT64_MAX, 1U, &sum) != 0U ||
        nuvex_cpp_range_valid(0U, 512U, 512U) != 1U ||
        nuvex_cpp_range_valid(UINT64_MAX, 2U, 512U) != 0U)
        nuvex_panic_raise(NUVEX_PANIC_KERNEL_INTERNAL, "C++23 SECURITY RUNTIME SELF-TEST FAILED");

    if (nuvex_rust_range_valid(0U, 512U, 512U) != 1U ||
        nuvex_rust_range_valid(UINT64_MAX, 2U, 512U) != 0U ||
        nuvex_rust_crc32(crc_test, sizeof(crc_test)) != 0xCBF43926U ||
        nuvex_rust_crc32(0, 1U) != 0U)
        nuvex_panic_raise(NUVEX_PANIC_KERNEL_INTERNAL, "RUST SECURITY RUNTIME SELF-TEST FAILED");

    if (nuvex_zig_language_version() != 1701U ||
        nuvex_zig_range_valid(0U, 512U, 512U) != 1U ||
        nuvex_zig_range_valid(UINT64_MAX, 2U, 512U) != 0U ||
        nuvex_zig_crc32(crc_test, sizeof(crc_test)) != 0xCBF43926U ||
        nuvex_zig_crc32(0, 1U) != 0U)
        nuvex_panic_raise(NUVEX_PANIC_KERNEL_INTERNAL, "ZIG SECURITY RUNTIME SELF-TEST FAILED");

    verify_secure_primitives();

    nuvex_serial_write("C23: range validation and secure memory primitives passed.\n");
    nuvex_serial_write("C++23: checked arithmetic and secure memory primitives passed.\n");
    nuvex_serial_write("Rust no_std: range, CRC32 and secure memory primitives passed.\n");
    nuvex_serial_write("Zig 0.17.1: range, CRC32 and secure memory primitives passed.\n");
}
