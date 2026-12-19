#ifndef NUVEX_LANGUAGE_ABI_H
#define NUVEX_LANGUAGE_ABI_H

#include <stdint.h>

#ifdef __cplusplus
#define NUVEX_NOEXCEPT noexcept
extern "C" {
#else
#define NUVEX_NOEXCEPT
#endif

uint32_t nuvex_c23_language_version(void);
uint32_t nuvex_c23_range_valid(uint64_t offset, uint64_t length, uint64_t total);
void nuvex_c23_secure_zero(void *memory, uint64_t length);
uint32_t nuvex_c23_constant_time_equal(const uint8_t *left, const uint8_t *right, uint64_t length);

uint32_t nuvex_cpp_language_version(void) NUVEX_NOEXCEPT;
uint32_t nuvex_cpp_checked_add_u64(uint64_t left, uint64_t right, uint64_t *result) NUVEX_NOEXCEPT;
uint32_t nuvex_cpp_range_valid(uint64_t offset, uint64_t length, uint64_t total) NUVEX_NOEXCEPT;
void nuvex_cpp_secure_zero(void *memory, uint64_t length) NUVEX_NOEXCEPT;
uint32_t nuvex_cpp_constant_time_equal(const uint8_t *left, const uint8_t *right, uint64_t length) NUVEX_NOEXCEPT;

uint32_t nuvex_rust_range_valid(uint64_t offset, uint64_t length, uint64_t total);
uint32_t nuvex_rust_crc32(const uint8_t *data, uint64_t length);
void nuvex_rust_secure_zero(uint8_t *data, uint64_t length);
uint32_t nuvex_rust_constant_time_equal(const uint8_t *left, const uint8_t *right, uint64_t length);

uint32_t nuvex_zig_language_version(void);
uint32_t nuvex_zig_range_valid(uint64_t offset, uint64_t length, uint64_t total);
uint32_t nuvex_zig_crc32(const uint8_t *data, uint64_t length);
void nuvex_zig_secure_zero(uint8_t *data, uint64_t length);
uint32_t nuvex_zig_constant_time_equal(const uint8_t *left, const uint8_t *right, uint64_t length);

void nuvex_language_runtimes_initialize(void);

#ifdef __cplusplus
}
#endif

#undef NUVEX_NOEXCEPT

#endif
