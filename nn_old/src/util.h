#pragma once

#include <cstdint>
#include <type_traits>
#include <string>
#include <sstream>
#include <bit>

#include <intrin.h>

#define INLINE inline __forceinline

namespace ChessNN {

// https://stackoverflow.com/a/46931770
INLINE std::vector<std::string> split(const std::string &s, char delim) {
    std::vector<std::string> result;
    std::stringstream ss(s);
    std::string item;

    while (getline(ss, item, delim)) {
        result.push_back(item);
    }

    return result;
}

namespace Intrinsics {

// Bit scan forward: returns the index of the least significant bit.
INLINE uint8_t bsf(uint64_t x) {
    assert(x != 0);
    return _tzcnt_u64(x);
}

// Bit scan reverse: returns the index of the most significant bit.
INLINE uint8_t bsr(uint64_t x) {
    assert(x != 0);
    return 63 ^ _lzcnt_u64(x);
}

// Population count: returns the number of set bits in the integer.
INLINE uint8_t popcnt(uint64_t x) { return static_cast<uint8_t>(__popcnt64(x)); }

// Byte swap: reverses the order of the bytes in the integer.
INLINE uint16_t bswap(uint16_t x) { return static_cast<uint16_t>(_byteswap_ushort(x)); }
INLINE uint32_t bswap(uint32_t x) { return static_cast<uint32_t>(_byteswap_ulong(x)); }
INLINE uint64_t bswap(uint64_t x) { return static_cast<uint64_t>(_byteswap_uint64(x)); }
INLINE int16_t bswap(int16_t x) { return static_cast<int16_t>(_byteswap_ushort(static_cast<uint16_t>(x))); }
INLINE int32_t bswap(int32_t x) { return static_cast<int32_t>(_byteswap_ulong(static_cast<uint32_t>(x))); }
INLINE int64_t bswap(int64_t x) { return static_cast<int64_t>(_byteswap_uint64(static_cast<uint64_t>(x))); }

// Rotate left: rotates the bits of the integer to the left.
INLINE uint64_t rol(uint64_t x, uint8_t shift) { return _rotl64(x, shift); }

// Rotate right: rotates the bits of the integer to the right.
INLINE uint64_t ror(uint64_t x, uint8_t shift) { return _rotr64(x, shift); }

// Reset lowest set bit: sets the least significant bit to zero.
// Equivalent to x & (x - 1).
INLINE uint64_t blsr(uint64_t x) { return _blsr_u64(x); }

// Parallel bits deposit: deposits bits from x into the mask.
INLINE uint64_t pdep(uint64_t x, uint64_t mask) { return _pdep_u64(x, mask); }

// Parallel bits extract: extracts bits from x using the mask.
INLINE uint64_t pext(uint64_t x, uint64_t mask) { return _pext_u64(x, mask); }

} // namespace Intrinsics

// Converts a value from big endian to native endian.
template<typename T>
INLINE T convertBigEndianToNativeEndian(T value) {
    static_assert(std::is_integral_v<T>, "convertBigEndianToNativeEndian can only be used with integral types.");
    if constexpr (std::endian::native == std::endian::little) { // NOLINT
        return Intrinsics::bswap(value);
    } else {
        return value;
    }
}

} // namespace PgnParser
