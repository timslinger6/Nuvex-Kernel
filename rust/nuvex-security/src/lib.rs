#![no_std]

use core::panic::PanicInfo;
use core::sync::atomic::{compiler_fence, Ordering};

unsafe extern "C" {
    fn nuvex_rust_panic_handler() -> !;
}

#[panic_handler]
fn panic(_info: &PanicInfo<'_>) -> ! {
    unsafe { nuvex_rust_panic_handler() }
}

#[no_mangle]
pub extern "C" fn nuvex_rust_range_valid(offset: u64, length: u64, total: u64) -> u32 {
    match offset.checked_add(length) {
        Some(end) if end <= total => 1,
        _ => 0,
    }
}

#[no_mangle]
pub extern "C" fn nuvex_rust_crc32(data: *const u8, length: u64) -> u32 {
    if length != 0 && data.is_null() { return 0; }
    let mut crc = 0xFFFF_FFFFu32;
    let mut index = 0u64;
    while index < length {
        let byte = unsafe { *data.add(index as usize) };
        crc ^= u32::from(byte);
        let mut bit = 0;
        while bit < 8 {
            let mask = 0u32.wrapping_sub(crc & 1);
            crc = (crc >> 1) ^ (0xEDB8_8320 & mask);
            bit += 1;
        }
        index += 1;
    }
    !crc
}

#[no_mangle]
pub unsafe extern "C" fn nuvex_rust_secure_zero(data: *mut u8, length: u64) {
    if data.is_null() { return; }
    let mut index = 0u64;
    while index < length {
        unsafe { core::ptr::write_volatile(data.add(index as usize), 0); }
        index += 1;
    }
    compiler_fence(Ordering::SeqCst);
}

#[no_mangle]
pub unsafe extern "C" fn nuvex_rust_constant_time_equal(
    left: *const u8, right: *const u8, length: u64
) -> u32 {
    if length != 0 && (left.is_null() || right.is_null()) { return 0; }
    let mut difference = 0u8;
    let mut index = 0u64;
    while index < length {
        let a = unsafe { core::ptr::read_volatile(left.add(index as usize)) };
        let b = unsafe { core::ptr::read_volatile(right.add(index as usize)) };
        difference |= a ^ b;
        index += 1;
    }
    compiler_fence(Ordering::SeqCst);
    if difference == 0 { 1 } else { 0 }
}
