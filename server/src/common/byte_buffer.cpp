#include "common/byte_buffer.hpp"

#include <bit>
#include <limits>

static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559, "f32 must be IEEE 754 single precision");

namespace tf {

template <typename T>
void ByteBuffer::write_le(T value) {
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        data_.push_back(static_cast<std::uint8_t>((static_cast<std::uint64_t>(value) >> (8 * i)) & 0xFF));
    }
}

template <typename T>
std::optional<T> ByteBuffer::read_le() {
    if (remaining() < sizeof(T)) return std::nullopt;
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        value |= static_cast<std::uint64_t>(data_[read_pos_ + i]) << (8 * i);
    }
    read_pos_ += sizeof(T);
    return static_cast<T>(value);
}

void ByteBuffer::write_u8(std::uint8_t value) { write_le(value); }
void ByteBuffer::write_u16(std::uint16_t value) { write_le(value); }
void ByteBuffer::write_u32(std::uint32_t value) { write_le(value); }
void ByteBuffer::write_u64(std::uint64_t value) { write_le(value); }
void ByteBuffer::write_i32(std::int32_t value) { write_le(static_cast<std::uint32_t>(value)); }
void ByteBuffer::write_f32(float value) { write_le(std::bit_cast<std::uint32_t>(value)); }

std::optional<float> ByteBuffer::read_f32() {
    const auto raw = read_le<std::uint32_t>();
    if (!raw) return std::nullopt;
    return std::bit_cast<float>(*raw);
}

void ByteBuffer::write_string(std::string_view value) {
    const auto length = value.size() > std::numeric_limits<std::uint16_t>::max()
                            ? std::numeric_limits<std::uint16_t>::max()
                            : static_cast<std::uint16_t>(value.size());
    write_u16(length);
    data_.insert(data_.end(), value.begin(), value.begin() + length);
}

std::optional<std::uint8_t> ByteBuffer::read_u8() { return read_le<std::uint8_t>(); }
std::optional<std::uint16_t> ByteBuffer::read_u16() { return read_le<std::uint16_t>(); }
std::optional<std::uint32_t> ByteBuffer::read_u32() { return read_le<std::uint32_t>(); }
std::optional<std::uint64_t> ByteBuffer::read_u64() { return read_le<std::uint64_t>(); }

std::optional<std::int32_t> ByteBuffer::read_i32() {
    const auto raw = read_le<std::uint32_t>();
    if (!raw) return std::nullopt;
    return static_cast<std::int32_t>(*raw);
}

std::optional<std::string> ByteBuffer::read_string(std::size_t max_length) {
    const std::size_t start = read_pos_;
    const auto length = read_u16();
    if (!length || *length > max_length || remaining() < *length) {
        read_pos_ = start;  // a failed read consumes nothing
        return std::nullopt;
    }
    std::string value(data_.begin() + static_cast<std::ptrdiff_t>(read_pos_),
                      data_.begin() + static_cast<std::ptrdiff_t>(read_pos_ + *length));
    read_pos_ += *length;
    return value;
}

void ByteBuffer::write_bytes(std::span<const std::uint8_t> value) {
    const auto length = value.size() > std::numeric_limits<std::uint16_t>::max()
                            ? std::numeric_limits<std::uint16_t>::max()
                            : static_cast<std::uint16_t>(value.size());
    write_u16(length);
    data_.insert(data_.end(), value.begin(), value.begin() + length);
}

std::optional<std::vector<std::uint8_t>> ByteBuffer::read_bytes(std::size_t max_length) {
    const std::size_t start = read_pos_;
    const auto length = read_u16();
    if (!length || *length > max_length || remaining() < *length) {
        read_pos_ = start;  // a failed read consumes nothing
        return std::nullopt;
    }
    std::vector<std::uint8_t> value(data_.begin() + static_cast<std::ptrdiff_t>(read_pos_),
                                    data_.begin() + static_cast<std::ptrdiff_t>(read_pos_ + *length));
    read_pos_ += *length;
    return value;
}

}  // namespace tf
