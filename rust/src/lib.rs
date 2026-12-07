//! `no_std` Rust component linked into Iskra (Windows and Android).
//!
//! The crate intentionally avoids the Rust standard library so the static
//! library stays tiny. Everything here is a pure function over C buffers.

#![no_std]

use core::ffi::c_char;
use core::panic::PanicInfo;

static VERSION: &[u8] = b"0.2.0\0";

#[inline]
unsafe fn as_bytes<'a>(data: *const u8, length: usize) -> &'a [u8] {
    if data.is_null() || length == 0 {
        &[]
    } else {
        core::slice::from_raw_parts(data, length)
    }
}

#[inline]
unsafe fn as_bytes_mut<'a>(data: *mut u8, length: usize) -> &'a mut [u8] {
    if data.is_null() || length == 0 {
        &mut []
    } else {
        core::slice::from_raw_parts_mut(data, length)
    }
}

fn gcd_u(mut a: u64, mut b: u64) -> u64 {
    while b != 0 {
        let t = a % b;
        a = b;
        b = t;
    }
    a
}

fn hex_value(byte: u8) -> Option<u8> {
    match byte {
        b'0'..=b'9' => Some(byte - b'0'),
        b'a'..=b'f' => Some(byte - b'a' + 10),
        b'A'..=b'F' => Some(byte - b'A' + 10),
        _ => None,
    }
}

fn base64_value(byte: u8) -> Option<u8> {
    match byte {
        b'A'..=b'Z' => Some(byte - b'A'),
        b'a'..=b'z' => Some(byte - b'a' + 26),
        b'0'..=b'9' => Some(byte - b'0' + 52),
        b'+' => Some(62),
        b'/' => Some(63),
        _ => None,
    }
}

const BASE64: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

fn sift_down(values: &mut [i64], mut root: usize, end: usize) {
    loop {
        let mut child = root * 2 + 1;
        if child > end {
            break;
        }
        if child + 1 <= end && values[child] < values[child + 1] {
            child += 1;
        }
        if values[root] < values[child] {
            values.swap(root, child);
            root = child;
        } else {
            break;
        }
    }
}

/* ---------------- version and hashes ---------------- */

#[no_mangle]
pub extern "C" fn iskra_rust_version() -> *const c_char {
    VERSION.as_ptr() as *const c_char
}

/* Some compiler-builtins objects reference this even with panic=abort. */
#[no_mangle]
pub extern "C" fn rust_eh_personality() {}

#[no_mangle]
pub extern "C" fn iskra_rust_sum(a: i64, b: i64) -> i64 {
    a.wrapping_add(b)
}

#[no_mangle]
pub extern "C" fn iskra_rust_hash(data: *const u8, length: usize) -> u64 {
    let mut hash: u64 = 1469598103934665603;
    for &byte in unsafe { as_bytes(data, length) } {
        hash ^= byte as u64;
        hash = hash.wrapping_mul(1099511628211);
    }
    hash
}

#[no_mangle]
pub extern "C" fn iskra_rust_crc32(data: *const u8, length: usize) -> u32 {
    let mut crc: u32 = 0xFFFF_FFFF;
    for &byte in unsafe { as_bytes(data, length) } {
        crc ^= byte as u32;
        for _ in 0..8 {
            let mask = 0u32.wrapping_sub(crc & 1);
            crc = (crc >> 1) ^ (0xEDB8_8320 & mask);
        }
    }
    !crc
}

#[no_mangle]
pub extern "C" fn iskra_rust_djb2(data: *const u8, length: usize) -> u64 {
    let mut hash: u64 = 5381;
    for &byte in unsafe { as_bytes(data, length) } {
        hash = hash.wrapping_mul(33).wrapping_add(byte as u64);
    }
    hash
}

#[no_mangle]
pub extern "C" fn iskra_rust_sdbm(data: *const u8, length: usize) -> u64 {
    let mut hash: u64 = 0;
    for &byte in unsafe { as_bytes(data, length) } {
        hash = (byte as u64)
            .wrapping_add(hash << 6)
            .wrapping_add(hash << 16)
            .wrapping_sub(hash);
    }
    hash
}

/* ---------------- integer math ---------------- */

#[no_mangle]
pub extern "C" fn iskra_rust_gcd(a: i64, b: i64) -> i64 {
    gcd_u(a.unsigned_abs(), b.unsigned_abs()) as i64
}

#[no_mangle]
pub extern "C" fn iskra_rust_lcm(a: i64, b: i64) -> i64 {
    let g = gcd_u(a.unsigned_abs(), b.unsigned_abs());
    if g == 0 {
        return 0;
    }
    let value = (a.unsigned_abs() / g) as u128 * b.unsigned_abs() as u128;
    if value > i64::MAX as u128 { i64::MAX } else { value as i64 }
}

#[no_mangle]
pub extern "C" fn iskra_rust_factorial(n: u64) -> u64 {
    let mut result: u64 = 1;
    let mut i: u64 = 2;
    while i <= n {
        result = match result.checked_mul(i) {
            Some(value) => value,
            None => return u64::MAX,
        };
        i += 1;
    }
    result
}

#[no_mangle]
pub extern "C" fn iskra_rust_fib(n: u64) -> u64 {
    let mut a: u64 = 0;
    let mut b: u64 = 1;
    let mut i: u64 = 0;
    while i < n {
        let next = match a.checked_add(b) {
            Some(value) => value,
            None => return u64::MAX,
        };
        a = b;
        b = next;
        i += 1;
    }
    a
}

#[no_mangle]
pub extern "C" fn iskra_rust_is_prime(n: u64) -> i32 {
    if n < 2 {
        return 0;
    }
    if n % 2 == 0 {
        return if n == 2 { 1 } else { 0 };
    }
    let mut i: u64 = 3;
    while i <= n / i {
        if n % i == 0 {
            return 0;
        }
        i += 2;
    }
    1
}

#[no_mangle]
pub extern "C" fn iskra_rust_popcount(value: u64) -> u32 {
    value.count_ones()
}

#[no_mangle]
pub extern "C" fn iskra_rust_clz(value: u64) -> u32 {
    value.leading_zeros()
}

#[no_mangle]
pub extern "C" fn iskra_rust_ctz(value: u64) -> u32 {
    value.trailing_zeros()
}

#[no_mangle]
pub extern "C" fn iskra_rust_next_pow2(value: u64) -> u64 {
    if value <= 1 {
        return 1;
    }
    match value.checked_next_power_of_two() {
        Some(next) => next,
        None => 0,
    }
}

#[no_mangle]
pub extern "C" fn iskra_rust_mulmod(a: i64, b: i64, modulus: i64) -> i64 {
    if modulus == 0 {
        return 0;
    }
    let m = (modulus as i128).abs();
    if m == 0 {
        return 0;
    }
    let value = (a as i128 * b as i128).rem_euclid(m);
    value as i64
}

#[no_mangle]
pub extern "C" fn iskra_rust_powmod(base: i64, exponent: u64, modulus: i64) -> i64 {
    if modulus == 0 {
        return 0;
    }
    let m = (modulus as i128).abs() as u128;
    if m == 0 {
        return 0;
    }
    let mut b = (base as i128).rem_euclid(m as i128) as u128;
    let mut e = exponent;
    let mut result: u128 = 1;
    while e > 0 {
        if e & 1 == 1 {
            result = (result * b) % m;
        }
        b = (b * b) % m;
        e >>= 1;
    }
    result as i64
}

/* ---------------- strings ---------------- */

#[no_mangle]
pub extern "C" fn iskra_rust_reverse(
    data: *const u8,
    length: usize,
    output: *mut u8,
    capacity: usize,
) -> i64 {
    if length > capacity {
        return -1;
    }
    let input = unsafe { as_bytes(data, length) };
    let output = unsafe { as_bytes_mut(output, capacity) };
    for i in 0..length {
        output[i] = input[length - 1 - i];
    }
    length as i64
}

#[no_mangle]
pub extern "C" fn iskra_rust_upper(
    data: *const u8,
    length: usize,
    output: *mut u8,
    capacity: usize,
) -> i64 {
    if length > capacity {
        return -1;
    }
    let input = unsafe { as_bytes(data, length) };
    let output = unsafe { as_bytes_mut(output, capacity) };
    for i in 0..length {
        output[i] = input[i].to_ascii_uppercase();
    }
    length as i64
}

#[no_mangle]
pub extern "C" fn iskra_rust_lower(
    data: *const u8,
    length: usize,
    output: *mut u8,
    capacity: usize,
) -> i64 {
    if length > capacity {
        return -1;
    }
    let input = unsafe { as_bytes(data, length) };
    let output = unsafe { as_bytes_mut(output, capacity) };
    for i in 0..length {
        output[i] = input[i].to_ascii_lowercase();
    }
    length as i64
}

fn is_ascii_space(byte: u8) -> bool {
    matches!(byte, b' ' | b'\t' | b'\n' | b'\r' | 0x0B | 0x0C)
}

#[no_mangle]
pub extern "C" fn iskra_rust_trim(
    data: *const u8,
    length: usize,
    output: *mut u8,
    capacity: usize,
) -> i64 {
    let input = unsafe { as_bytes(data, length) };
    let mut start = 0;
    let mut end = length;
    while start < end && is_ascii_space(input[start]) {
        start += 1;
    }
    while end > start && is_ascii_space(input[end - 1]) {
        end -= 1;
    }
    let count = end - start;
    if count > capacity {
        return -1;
    }
    let output = unsafe { as_bytes_mut(output, capacity) };
    for i in 0..count {
        output[i] = input[start + i];
    }
    count as i64
}

#[no_mangle]
pub extern "C" fn iskra_rust_capitalize(
    data: *const u8,
    length: usize,
    output: *mut u8,
    capacity: usize,
) -> i64 {
    if length > capacity {
        return -1;
    }
    let input = unsafe { as_bytes(data, length) };
    let output = unsafe { as_bytes_mut(output, capacity) };
    for i in 0..length {
        output[i] = if i == 0 {
            input[i].to_ascii_uppercase()
        } else {
            input[i].to_ascii_lowercase()
        };
    }
    length as i64
}

#[no_mangle]
pub extern "C" fn iskra_rust_is_palindrome(data: *const u8, length: usize) -> i32 {
    let input = unsafe { as_bytes(data, length) };
    let mut left = 0;
    let mut right = length;
    while left < right {
        while left < right && is_ascii_space(input[left]) {
            left += 1;
        }
        while right > left && is_ascii_space(input[right - 1]) {
            right -= 1;
        }
        if left < right {
            if input[left].to_ascii_lowercase() != input[right - 1].to_ascii_lowercase() {
                return 0;
            }
            left += 1;
            right -= 1;
        }
    }
    1
}

#[no_mangle]
pub extern "C" fn iskra_rust_count_byte(data: *const u8, length: usize, needle: u8) -> i64 {
    let mut count: i64 = 0;
    for &byte in unsafe { as_bytes(data, length) } {
        if byte == needle {
            count += 1;
        }
    }
    count
}

/* ---------------- encodings ---------------- */

#[no_mangle]
pub extern "C" fn iskra_rust_base64_encode(
    data: *const u8,
    length: usize,
    output: *mut u8,
    capacity: usize,
) -> i64 {
    let input = unsafe { as_bytes(data, length) };
    let output = unsafe { as_bytes_mut(output, capacity) };
    let mut i = 0;
    let mut o = 0;
    while i + 3 <= length {
        if o + 4 > capacity {
            return -1;
        }
        let chunk = ((input[i] as u32) << 16) | ((input[i + 1] as u32) << 8) | input[i + 2] as u32;
        output[o] = BASE64[((chunk >> 18) & 63) as usize];
        output[o + 1] = BASE64[((chunk >> 12) & 63) as usize];
        output[o + 2] = BASE64[((chunk >> 6) & 63) as usize];
        output[o + 3] = BASE64[(chunk & 63) as usize];
        o += 4;
        i += 3;
    }
    let remaining = length - i;
    if remaining == 1 {
        if o + 4 > capacity {
            return -1;
        }
        let chunk = (input[i] as u32) << 16;
        output[o] = BASE64[((chunk >> 18) & 63) as usize];
        output[o + 1] = BASE64[((chunk >> 12) & 63) as usize];
        output[o + 2] = b'=';
        output[o + 3] = b'=';
        o += 4;
    } else if remaining == 2 {
        if o + 4 > capacity {
            return -1;
        }
        let chunk = ((input[i] as u32) << 16) | ((input[i + 1] as u32) << 8);
        output[o] = BASE64[((chunk >> 18) & 63) as usize];
        output[o + 1] = BASE64[((chunk >> 12) & 63) as usize];
        output[o + 2] = BASE64[((chunk >> 6) & 63) as usize];
        output[o + 3] = b'=';
        o += 4;
    }
    o as i64
}

#[no_mangle]
pub extern "C" fn iskra_rust_base64_decode(
    data: *const u8,
    length: usize,
    output: *mut u8,
    capacity: usize,
) -> i64 {
    let input = unsafe { as_bytes(data, length) };
    let output = unsafe { as_bytes_mut(output, capacity) };
    let mut accumulator: u32 = 0;
    let mut bits: u32 = 0;
    let mut written: usize = 0;
    let mut padding: u32 = 0;
    for &byte in input {
        if byte == b'=' {
            padding += 1;
            continue;
        }
        if byte.is_ascii_whitespace() {
            continue;
        }
        let value = match base64_value(byte) {
            Some(value) => value as u32,
            None => return -1,
        };
        accumulator = (accumulator << 6) | value;
        bits += 6;
        if bits >= 8 {
            bits -= 8;
            if written >= capacity {
                return -1;
            }
            output[written] = ((accumulator >> bits) & 0xFF) as u8;
            written += 1;
        }
    }
    if padding > 2 {
        return -1;
    }
    written as i64
}

#[no_mangle]
pub extern "C" fn iskra_rust_hex_encode(
    data: *const u8,
    length: usize,
    output: *mut u8,
    capacity: usize,
) -> i64 {
    if length.saturating_mul(2) > capacity {
        return -1;
    }
    let input = unsafe { as_bytes(data, length) };
    let output = unsafe { as_bytes_mut(output, capacity) };
    const DIGITS: &[u8; 16] = b"0123456789abcdef";
    for i in 0..length {
        output[i * 2] = DIGITS[(input[i] >> 4) as usize];
        output[i * 2 + 1] = DIGITS[(input[i] & 15) as usize];
    }
    (length * 2) as i64
}

#[no_mangle]
pub extern "C" fn iskra_rust_hex_decode(
    data: *const u8,
    length: usize,
    output: *mut u8,
    capacity: usize,
) -> i64 {
    let input = unsafe { as_bytes(data, length) };
    let output = unsafe { as_bytes_mut(output, capacity) };
    let mut written = 0;
    let mut high: Option<u8> = None;
    for &byte in input {
        if byte.is_ascii_whitespace() {
            continue;
        }
        let value = match hex_value(byte) {
            Some(value) => value,
            None => return -1,
        };
        match high {
            None => high = Some(value),
            Some(upper) => {
                if written >= capacity {
                    return -1;
                }
                output[written] = (upper << 4) | value;
                written += 1;
                high = None;
            }
        }
    }
    if high.is_some() {
        return -1;
    }
    written as i64
}

/* ---------------- sequences ---------------- */

#[no_mangle]
pub extern "C" fn iskra_rust_sort_i64(pointer: *mut i64, length: usize) {
    if pointer.is_null() || length < 2 {
        return;
    }
    let values = unsafe { core::slice::from_raw_parts_mut(pointer, length) };
    let mut start = length / 2;
    while start > 0 {
        start -= 1;
        sift_down(values, start, length - 1);
    }
    let mut end = length - 1;
    while end > 0 {
        values.swap(0, end);
        sift_down(values, 0, end - 1);
        end -= 1;
    }
}

#[no_mangle]
pub extern "C" fn iskra_rust_binary_search_i64(
    pointer: *const i64,
    length: usize,
    target: i64,
) -> i64 {
    if pointer.is_null() {
        return -1;
    }
    let values = unsafe { core::slice::from_raw_parts(pointer, length) };
    let mut low = 0;
    let mut high = length;
    while low < high {
        let mid = (low + high) / 2;
        if values[mid] < target {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    if low < length && values[low] == target {
        low as i64
    } else {
        -1
    }
}

#[no_mangle]
pub extern "C" fn iskra_rust_reverse_i64(pointer: *mut i64, length: usize) {
    if pointer.is_null() || length < 2 {
        return;
    }
    let values = unsafe { core::slice::from_raw_parts_mut(pointer, length) };
    let mut left = 0;
    let mut right = length - 1;
    while left < right {
        values.swap(left, right);
        left += 1;
        right -= 1;
    }
}

#[panic_handler]
fn panic(_info: &PanicInfo) -> ! {
    loop {}
}
