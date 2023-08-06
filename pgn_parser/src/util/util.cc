#include "util.h"

#include <cstdlib>
#include <format>

namespace PgnParser {

FileStringStream::FileStringStream(const std::string &path) : file_(), fileSize_(0), filePos_(0) {
    this->file_ = std::ifstream(path, std::ios::in | std::ios::binary);
    if (!this->file_) {
        throw InvalidPgnException(std::format("Failed to open file: {}.", path));
    }

    // Read the file size.
    this->file_.seekg(0, std::ios::end);
    this->fileSize_ = static_cast<uint64_t>(this->file_.tellg());
    this->file_.seekg(0, std::ios::beg);
}

bool FileStringStream::isEnd() {
    // We can't rely on this->file_.eof() because we don't actually try to read past the end of the file.
    return this->filePos_ >= this->fileSize_;
}

char FileStringStream::peek() {
    return static_cast<char>(this->file_.peek());
}

void FileStringStream::skipUnsafe() {
    this->file_.ignore();
    this->filePos_++;
}

uint64_t FileStringStream::pos() {
    return this->filePos_;
}

void FileStringStream::pos(uint64_t pos) {
    this->file_.seekg(static_cast<std::streamoff>(pos), std::ios::beg);
    this->filePos_ = pos;
}



BufferedFileStringStream::BufferedFileStringStream(const std::string &path) : file_(), fileSize_(0), filePos_(0),
                                                                              buffer_(), bufferPos_(0) {
    this->file_ = std::ifstream(path, std::ios::in | std::ios::binary);
    if (!this->file_) {
        throw InvalidPgnException(std::format("Failed to open file: {}.", path));
    }

    // Read the file size.
    this->file_.seekg(0, std::ios::end);
    this->fileSize_ = static_cast<uint64_t>(this->file_.tellg());
    this->file_.seekg(0, std::ios::beg);
}

bool BufferedFileStringStream::isEnd() {
    // We can't rely on this->file_.eof() because we don't actually try to read past the end of the file.
    return this->filePos_ >= this->fileSize_ && this->bufferPos_ >= this->buffer_.size();
}

char BufferedFileStringStream::peek() {
    this->maybeReadNextChunk();
    return this->buffer_[this->bufferPos_];
}

void BufferedFileStringStream::skipUnsafe() {
    this->maybeReadNextChunk();
    this->bufferPos_++;
}

uint64_t BufferedFileStringStream::pos() {
    return static_cast<uint64_t>(this->filePos_) - this->buffer_.size() + this->bufferPos_;
}

void BufferedFileStringStream::pos(uint64_t pos) {
    // Check if we can seek within the current buffer.
    uint64_t bufferStart = this->pos() - this->bufferPos_;
    uint64_t bufferEnd = bufferStart + this->buffer_.size();
    if (bufferStart <= pos && pos < bufferEnd) {
        this->bufferPos_ = static_cast<uint32_t>(pos - bufferStart);
        return;
    }

    // We can't seek within the current buffer, so we have to seek in the file. This is VERY expensive since we have to read the
    // entire chunk from disk, but luckily it is quite rare.
    this->file_.seekg(static_cast<std::streamoff>(pos), std::ios::beg);
    this->filePos_ = pos;

    this->buffer_.clear();
    this->bufferPos_ = 0;
}

INLINE void BufferedFileStringStream::maybeReadNextChunk() {
    if (this->bufferPos_ < this->buffer_.size()) {
        return;
    }

    uint64_t remaining = this->fileSize_ - this->filePos_;
    uint32_t size = std::min(remaining, static_cast<uint64_t>(ChunkSize));

    this->buffer_.resize(size);

    this->file_.read(this->buffer_.data(), size);

    this->filePos_ += size;
    this->bufferPos_ = 0;
}

} // namespace PgnParser
