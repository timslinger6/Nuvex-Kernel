#include <stdint.h>
#include <stddef.h>

uint32_t nuvex_c23_language_version(void)
{
    return 2023U;
}

uint32_t nuvex_c23_range_valid(uint64_t offset, uint64_t length, uint64_t total)
{
    return (offset <= total && length <= total - offset) ? 1U : 0U;
}

void nuvex_c23_secure_zero(void *memory, uint64_t length)
{
    if (memory == 0) return;
    volatile uint8_t *bytes = (volatile uint8_t *)memory;
    for (uint64_t i = 0; i < length; ++i) bytes[i] = 0U;
}

uint32_t nuvex_c23_constant_time_equal(const uint8_t *left, const uint8_t *right, uint64_t length)
{
    if (length != 0U && (left == 0 || right == 0)) return 0U;
    volatile uint8_t difference = 0U;
    for (uint64_t i = 0; i < length; ++i) difference |= (uint8_t)(left[i] ^ right[i]);
    return difference == 0U ? 1U : 0U;
}
