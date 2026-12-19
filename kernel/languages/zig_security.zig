export fn nuvex_zig_language_version() u32 {
    return 1701;
}

export fn nuvex_zig_range_valid(offset: u64, length: u64, total: u64) u32 {
    if (offset > total) return 0;
    if (length > total - offset) return 0;
    return 1;
}

export fn nuvex_zig_crc32(data: ?[*]const u8, length: u64) u32 {
    if (length != 0 and data == null) return 0;
    const bytes = data orelse return 0;
    var crc: u32 = 0xFFFF_FFFF;
    var index: u64 = 0;
    while (index < length) : (index += 1) {
        crc ^= @as(u32, bytes[@intCast(index)]);
        inline for (0..8) |_| {
            if ((crc & 1) != 0) {
                crc = (crc >> 1) ^ 0xEDB8_8320;
            } else {
                crc >>= 1;
            }
        }
    }
    return ~crc;
}

export fn nuvex_zig_secure_zero(data: ?[*]u8, length: u64) void {
    const bytes = data orelse return;
    const volatile_bytes: [*]volatile u8 = @ptrCast(bytes);
    var index: u64 = 0;
    while (index < length) : (index += 1) {
        volatile_bytes[@intCast(index)] = 0;
    }
}

export fn nuvex_zig_constant_time_equal(left: ?[*]const u8, right: ?[*]const u8, length: u64) u32 {
    if (length != 0 and (left == null or right == null)) return 0;
    const a = left orelse return if (length == 0) 1 else 0;
    const b = right orelse return if (length == 0) 1 else 0;
    var difference: u8 = 0;
    var index: u64 = 0;
    while (index < length) : (index += 1) {
        difference |= a[@intCast(index)] ^ b[@intCast(index)];
    }
    return if (difference == 0) 1 else 0;
}

test "Zig range validation rejects overflow and out-of-bounds ranges" {
    const std = @import("std");
    try std.testing.expectEqual(@as(u32, 1), nuvex_zig_range_valid(0, 512, 512));
    try std.testing.expectEqual(@as(u32, 1), nuvex_zig_range_valid(128, 128, 512));
    try std.testing.expectEqual(@as(u32, 0), nuvex_zig_range_valid(513, 0, 512));
    try std.testing.expectEqual(@as(u32, 0), nuvex_zig_range_valid(std.math.maxInt(u64), 2, 512));
}

test "Zig CRC32 matches the standard check value" {
    const std = @import("std");
    const input = "123456789";
    try std.testing.expectEqual(@as(u32, 0xCBF43926), nuvex_zig_crc32(input.ptr, input.len));
    try std.testing.expectEqual(@as(u32, 0), nuvex_zig_crc32(null, 1));
    try std.testing.expectEqual(@as(u32, 0), nuvex_zig_crc32(null, 0));
}

test "Zig constant-time comparison and secure zero" {
    const std = @import("std");
    var a = [_]u8{ 1, 2, 3, 4 };
    const b = [_]u8{ 1, 2, 3, 4 };
    const c = [_]u8{ 1, 2, 3, 5 };
    try std.testing.expectEqual(@as(u32, 1), nuvex_zig_constant_time_equal(&a, &b, 4));
    try std.testing.expectEqual(@as(u32, 0), nuvex_zig_constant_time_equal(&a, &c, 4));
    nuvex_zig_secure_zero(&a, 4);
    for (a) |value| try std.testing.expectEqual(@as(u8, 0), value);
}
