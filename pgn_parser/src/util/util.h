#pragma once

#include <cstdint>
#include <type_traits>
#include <string>
#include <cstring>
#include <exception>
#include <cassert>
#include <fstream>
#include <vector>
#include <bit>

#include <intrin.h>

#define INLINE inline __forceinline

namespace PgnParser {

class InvalidPgnException : public std::exception {
public:
    explicit InvalidPgnException(const std::string &message) noexcept : message_("Invalid PGN: " + message) { }

    [[nodiscard]] const char *what() const noexcept override { return this->message_.c_str(); }

private:
    std::string message_;
};



// The standard std::isalpha, std::isdigit, etc. functions are locale-dependent, which is not what we want.
namespace CharacterSet {

INLINE constexpr bool isAlpha(char c) noexcept { return ('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z'); }
INLINE constexpr bool isDigit(char c) noexcept { return '0' <= c && c <= '9'; }
INLINE constexpr bool isSpace(char c) noexcept { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

}



class StringStream {
public:
    virtual ~StringStream() noexcept = default;

    [[nodiscard]] virtual bool isEnd() = 0;
    [[nodiscard]] virtual char peek() = 0;

    // Moves the position without checking if the end of the string has been reached.
    virtual void skipUnsafe() = 0;

    // pos() is not guaranteed to be the index of the character returned by peek().
    //
    // The only guarantee of pos() is that reading the position, moving the stream, then setting the position back to the original
    // value will result in the same character being returned by peek().
    [[nodiscard]] virtual uint64_t pos() = 0;
    virtual void pos(uint64_t pos) = 0;

    // Moves the stream without checking if the end of the string has been reached, and returns the new character.
    INLINE char nextUnsafe();

    // Moves the stream, and returns the new character. Throws an InvalidPgnException if the end of the string has been reached.
    INLINE char next();

    INLINE void skipWhitespace();

    // Returns true if the next characters in the stream are equal to the given string. If the next characters are equal, the
    // stream is moved past the string. If they are not equal, the stream is not moved at all.
    //
    // This function is safe, and will not move the stream past the end of the string.
    INLINE bool nextEquals(const char *other, uint32_t length);

    // Note: This function calls std::strlen, so it is recommended that the string you are comparing to is constexpr so that the
    // compiler can evaluate the std::strlen at compile time.
    INLINE bool nextEquals(const char *other) { return this->nextEquals(other, std::strlen(other)); }

protected:
    INLINE StringStream() = default;
};

// Moves the stream without checking if the end of the string has been reached, and returns the new character.
INLINE char StringStream::nextUnsafe() {
    assert(!this->isEnd());
    char c = this->peek();
    this->skipUnsafe();
    return c;
}

// Moves the stream, and returns the new character. Throws an InvalidPgnException if the end of the string has been reached.
INLINE char StringStream::next() {
    if (this->isEnd()) {
        throw InvalidPgnException("Unexpected end of stream.");
    }

    return this->nextUnsafe();
}

INLINE void StringStream::skipWhitespace() {
    while (!this->isEnd() && CharacterSet::isSpace(this->peek())) {
        this->nextUnsafe();
    }
}

// Returns true if the next characters in the stream are equal to the given string. If the next characters are equal, the stream
// is moved past the string. If they are not equal, the stream is not moved at all.
//
// This function is safe, and will not move the stream past the end of the string.
INLINE bool StringStream::nextEquals(const char *other, uint32_t length) {
    uint64_t originalPos = this->pos();

    for (uint32_t i = 0; i < length; ++i) {
        if (this->isEnd() || this->peek() != other[i]) {
            // Characters do not match, so reset the position and return false.
            this->pos(originalPos);
            return false;
        }

        this->skipUnsafe();
    }

    return true;
}



class MemoryStringStream : public StringStream {
public:
    INLINE explicit MemoryStringStream(const char *string) noexcept : pos_(string) { }
    ~MemoryStringStream() noexcept override = default;

    [[nodiscard]] bool isEnd() override { return *this->pos_ == '\0'; }
    [[nodiscard]] char peek() override { return *this->pos_; }

    void skipUnsafe() override { ++this->pos_; }

    [[nodiscard]] uint64_t pos() override { return reinterpret_cast<uint64_t>(this->pos_); }
    void pos(uint64_t pos) override { this->pos_ = reinterpret_cast<const char *>(pos); }

private:
    const char *pos_;
};



class FileStringStream : public StringStream {
public:
    explicit FileStringStream(const std::string &path);
    ~FileStringStream() noexcept override = default;

    [[nodiscard]] bool isEnd() override;
    [[nodiscard]] char peek() override;

    void skipUnsafe() override;

    [[nodiscard]] uint64_t pos() override;
    void pos(uint64_t pos) override;

private:
    std::ifstream file_;
    uint64_t fileSize_;

    // For some reason, std::ifstream's seekg/tellg are very slow, so we keep track of the position ourselves. We still have to
    // call seekg to change the read position though, but that is very rare.
    uint64_t filePos_;
};



// TODO: Asynchronous file reading.
class BufferedFileStringStream : public StringStream {
public:
    explicit BufferedFileStringStream(const std::string &path);
    ~BufferedFileStringStream() noexcept override = default;

    [[nodiscard]] bool isEnd() override;
    [[nodiscard]] char peek() override;

    void skipUnsafe() override;

    [[nodiscard]] uint64_t pos() override;
    void pos(uint64_t pos) override;

private:
    // Read the file in chunks of 64 MiB.
    constexpr static uint32_t ChunkSize = 64 * 1024 * 1024;

    std::ifstream file_;
    uint64_t fileSize_;

    // For some reason, std::ifstream's seekg/tellg are very slow, so we keep track of the position ourselves. We still have to
    // call seekg to change the read position though, but that is very rare.
    uint64_t filePos_;

    std::vector<char> buffer_;
    uint32_t bufferPos_;

    // Reads the next chunk of the file into the buffer if necessary.
    void maybeReadNextChunk();
};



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

// Swaps the byte order of the given value if necessary to ensure that it is big endian.
template<typename T>
INLINE T ensureBigEndian(T value) {
    static_assert(std::is_integral_v<T>, "ensureBigEndian can only be used with integral types.");
    if constexpr (std::endian::native == std::endian::little) { // NOLINT
        return Intrinsics::bswap(value);
    } else {
        return value;
    }
}

} // namespace PgnParser
