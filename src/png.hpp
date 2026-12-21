#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string>
#include <vector>

#include <zlib.h>

namespace yinpanqimen {

// 把窗口捕获的紧密排列 BGRA8（预乘）写成直通 alpha 的 RGBA8 PNG。
// 行序与捕获缓冲一致（自上而下），不做翻转。
inline bool write_png_bgra(const std::string &path, std::uint32_t width,
                           std::uint32_t height,
                           std::span<const std::uint8_t> pixels) {
    const std::size_t row_bytes = static_cast<std::size_t>(width) * 4;
    if (width == 0 || height == 0 || pixels.size() < row_bytes * height) {
        return false;
    }

    std::vector<std::uint8_t> raw;
    raw.reserve((row_bytes + 1) * height);
    for (std::uint32_t y = 0; y < height; ++y) {
        raw.push_back(0); // filter: None
        const std::uint8_t *row = pixels.data() + row_bytes * y;
        for (std::uint32_t x = 0; x < width; ++x) {
            const std::uint8_t b = row[x * 4 + 0];
            const std::uint8_t g = row[x * 4 + 1];
            const std::uint8_t r = row[x * 4 + 2];
            const std::uint8_t a = row[x * 4 + 3];
            if (a == 0) {
                raw.insert(raw.end(), {0, 0, 0, 0});
                continue;
            }
            const auto unpremultiply = [a](std::uint8_t c) {
                const int v = (static_cast<int>(c) * 255 + a / 2) / a;
                return static_cast<std::uint8_t>(std::min(255, v));
            };
            raw.insert(raw.end(), {unpremultiply(r), unpremultiply(g),
                                   unpremultiply(b), a});
        }
    }

    uLongf compressed_size = compressBound(static_cast<uLong>(raw.size()));
    std::vector<std::uint8_t> idat(compressed_size);
    if (compress2(idat.data(), &compressed_size, raw.data(),
                  static_cast<uLong>(raw.size()), 6) != Z_OK) {
        return false;
    }
    idat.resize(compressed_size);

    std::FILE *file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        return false;
    }
    const std::uint8_t signature[8] = {0x89, 'P', 'N', 'G',
                                       0x0D, 0x0A, 0x1A, 0x0A};
    std::fwrite(signature, 1, sizeof(signature), file);

    const auto write_chunk = [file](const char type[4],
                                    const std::vector<std::uint8_t> &data) {
        const auto size = static_cast<std::uint32_t>(data.size());
        const std::uint8_t length[4] = {
            static_cast<std::uint8_t>(size >> 24),
            static_cast<std::uint8_t>(size >> 16),
            static_cast<std::uint8_t>(size >> 8),
            static_cast<std::uint8_t>(size)};
        std::fwrite(length, 1, 4, file);
        std::fwrite(type, 1, 4, file);
        if (!data.empty()) {
            std::fwrite(data.data(), 1, data.size(), file);
        }
        uLong crc = crc32(0L, Z_NULL, 0);
        crc = crc32(crc, reinterpret_cast<const Bytef *>(type), 4);
        if (!data.empty()) {
            crc = crc32(crc, data.data(), static_cast<uInt>(data.size()));
        }
        const std::uint8_t crc_bytes[4] = {
            static_cast<std::uint8_t>(crc >> 24),
            static_cast<std::uint8_t>(crc >> 16),
            static_cast<std::uint8_t>(crc >> 8),
            static_cast<std::uint8_t>(crc)};
        std::fwrite(crc_bytes, 1, 4, file);
    };

    const std::vector<std::uint8_t> ihdr = {
        static_cast<std::uint8_t>(width >> 24),
        static_cast<std::uint8_t>(width >> 16),
        static_cast<std::uint8_t>(width >> 8),
        static_cast<std::uint8_t>(width),
        static_cast<std::uint8_t>(height >> 24),
        static_cast<std::uint8_t>(height >> 16),
        static_cast<std::uint8_t>(height >> 8),
        static_cast<std::uint8_t>(height),
        8, // bit depth
        6, // color type: RGBA
        0, // compression
        0, // filter
        0  // interlace
    };
    write_chunk("IHDR", ihdr);
    write_chunk("IDAT", idat);
    write_chunk("IEND", {});
    const bool ok = std::ferror(file) == 0;
    return std::fclose(file) == 0 && ok;
}

} // namespace yinpanqimen
