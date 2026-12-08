// Little-endian binary buffer for packet payloads.
// Reads return std::nullopt (and consume nothing) when there is not enough data:
// a malformed packet from a client can never read past the end.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

class ByteBuffer {
public:
    static constexpr std::size_t kDefaultMaxString = 1024;

    ByteBuffer() = default;
    explicit ByteBuffer(std::span<const std::uint8_t> bytes) : data_(bytes.begin(), bytes.end()) {}

    void write_u8(std::uint8_t value);
    void write_u16(std::uint16_t value);
    void write_u32(std::uint32_t value);
    void write_u64(std::uint64_t value);
    void write_i32(std::int32_t value);
    void write_f32(float value);  // IEEE 754, little-endian
    // Strings: u16 length followed by the UTF-8 bytes.
    void write_string(std::string_view value);
    // Bytes: u16 length followed by the raw bytes (type "bytes" in opcodes.json).
    void write_bytes(std::span<const std::uint8_t> value);

    std::optional<std::uint8_t> read_u8();
    std::optional<std::uint16_t> read_u16();
    std::optional<std::uint32_t> read_u32();
    std::optional<std::uint64_t> read_u64();
    std::optional<std::int32_t> read_i32();
    std::optional<float> read_f32();
    std::optional<std::string> read_string(std::size_t max_length = kDefaultMaxString);
    std::optional<std::vector<std::uint8_t>> read_bytes(std::size_t max_length = 16 * 1024);

    const std::vector<std::uint8_t>& data() const { return data_; }
    std::size_t size() const { return data_.size(); }
    std::size_t remaining() const { return data_.size() - read_pos_; }

private:
    template <typename T>
    void write_le(T value);
    template <typename T>
    std::optional<T> read_le();

    std::vector<std::uint8_t> data_;
    std::size_t read_pos_ = 0;
};

}  // namespace tf
