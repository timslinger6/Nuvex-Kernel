#include <nuvex/language_abi.h>

extern "C" uint32_t nuvex_cpp_language_version(void) noexcept
{
    return 23U;
}

extern "C" uint32_t nuvex_cpp_checked_add_u64(
    uint64_t left,
    uint64_t right,
    uint64_t *result) noexcept
{
    if (result == nullptr || right > UINT64_MAX - left)
        return 0U;
    *result = left + right;
    return 1U;
}

extern "C" uint32_t nuvex_cpp_range_valid(
    uint64_t offset, uint64_t length, uint64_t total) noexcept
{
    return (offset <= total && length <= total - offset) ? 1U : 0U;
}

extern "C" void nuvex_cpp_secure_zero(void *memory, uint64_t length) noexcept
{
    if (memory == nullptr) return;
    volatile uint8_t *bytes = static_cast<volatile uint8_t *>(memory);
    for (uint64_t i = 0; i < length; ++i) bytes[i] = 0U;
}

extern "C" uint32_t nuvex_cpp_constant_time_equal(
    const uint8_t *left, const uint8_t *right, uint64_t length) noexcept
{
    if (length != 0U && (left == nullptr || right == nullptr)) return 0U;
    volatile uint8_t difference = 0U;
    for (uint64_t i = 0; i < length; ++i) difference |= static_cast<uint8_t>(left[i] ^ right[i]);
    return difference == 0U ? 1U : 0U;
}
