#include "engine/io/Screenshot.h"

#include <algorithm>
#include <cstdint>
#include <fstream>

namespace axiom::io {

namespace {

void pushBE32(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
    buf.push_back(static_cast<uint8_t>(v & 0xFFu));
}

uint32_t computeCrc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            const uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

uint32_t computeAdler32(const uint8_t* data, size_t len) {
    constexpr uint32_t kModAdler = 65521u;
    uint32_t s1 = 1u;
    uint32_t s2 = 0u;
    size_t offset = 0;
    while (offset < len) {
        const size_t block = std::min<size_t>(len - offset, 5552u);
        for (size_t i = 0; i < block; ++i) {
            s1 += data[offset + i];
            s2 += s1;
        }
        s1 %= kModAdler;
        s2 %= kModAdler;
        offset += block;
    }
    return (s2 << 16) | s1;
}

void appendChunk(
    std::vector<uint8_t>& png,
    const char type[4],
    const uint8_t* payload,
    size_t payloadLen
) {
    pushBE32(png, static_cast<uint32_t>(payloadLen));
    const size_t typeOffset = png.size();
    png.push_back(static_cast<uint8_t>(type[0]));
    png.push_back(static_cast<uint8_t>(type[1]));
    png.push_back(static_cast<uint8_t>(type[2]));
    png.push_back(static_cast<uint8_t>(type[3]));
    if (payloadLen > 0 && payload) {
        png.insert(png.end(), payload, payload + payloadLen);
    }
    const uint32_t crc = computeCrc32(png.data() + typeOffset, 4 + payloadLen);
    pushBE32(png, crc);
}

} // namespace

bool Screenshot::encodePngRgba8(
    int width,
    int height,
    const uint8_t* rgbaPixels,
    bool flipVertically,
    std::vector<uint8_t>& outPngBytes
) {
    outPngBytes.clear();
    if (width <= 0 || height <= 0 || !rgbaPixels) {
        return false;
    }

    // 1. Build RGB8 filtered scanlines (filter byte 0 = None per row; opaque screenshots don't need alpha bloat).
    const size_t rowStrideRgb = static_cast<size_t>(width) * 3u;
    const size_t rawLen = static_cast<size_t>(height) * (1u + rowStrideRgb);
    std::vector<uint8_t> rawScanlines;
    rawScanlines.reserve(rawLen);

    for (int y = 0; y < height; ++y) {
        const int srcRow = flipVertically ? (height - 1 - y) : y;
        const uint8_t* src = rgbaPixels + static_cast<size_t>(srcRow) * static_cast<size_t>(width) * 4u;
        rawScanlines.push_back(0x00u); // Filter type 0 (None)
        for (int x = 0; x < width; ++x) {
            rawScanlines.push_back(src[x * 4 + 0]);
            rawScanlines.push_back(src[x * 4 + 1]);
            rawScanlines.push_back(src[x * 4 + 2]);
        }
    }

    // 2. Wrap scanlines in RFC 1950 zlib + RFC 1951 stored deflate blocks.
    std::vector<uint8_t> zlibStream;
    const size_t maxBlock = 65535u;
    const size_t numBlocks = (rawScanlines.size() + maxBlock - 1u) / maxBlock;
    zlibStream.reserve(2u + numBlocks * 5u + rawScanlines.size() + 4u);
    zlibStream.push_back(0x78u); // CMF: Deflate, 32K window
    zlibStream.push_back(0x01u); // FLG: FCHECK so (0x78*256 + 0x01) % 31 == 0

    size_t pos = 0;
    while (pos < rawScanlines.size()) {
        const size_t chunk = std::min<size_t>(rawScanlines.size() - pos, maxBlock);
        const bool isFinal = (pos + chunk == rawScanlines.size());
        zlibStream.push_back(isFinal ? 0x01u : 0x00u); // BFINAL | BTYPE=00 (stored)
        const uint16_t len16 = static_cast<uint16_t>(chunk);
        const uint16_t nlen16 = static_cast<uint16_t>(~len16);
        zlibStream.push_back(static_cast<uint8_t>(len16 & 0xFFu));
        zlibStream.push_back(static_cast<uint8_t>((len16 >> 8) & 0xFFu));
        zlibStream.push_back(static_cast<uint8_t>(nlen16 & 0xFFu));
        zlibStream.push_back(static_cast<uint8_t>((nlen16 >> 8) & 0xFFu));
        zlibStream.insert(zlibStream.end(), rawScanlines.data() + pos, rawScanlines.data() + pos + chunk);
        pos += chunk;
    }

    const uint32_t adler = computeAdler32(rawScanlines.data(), rawScanlines.size());
    pushBE32(zlibStream, adler);

    // 3. Emit PNG signature + IHDR + IDAT + IEND.
    static constexpr uint8_t kPngSig[8] = {0x89u, 'P', 'N', 'G', 0x0Du, 0x0Au, 0x1Au, 0x0Au};
    outPngBytes.reserve(64u + zlibStream.size());
    outPngBytes.insert(outPngBytes.end(), kPngSig, kPngSig + 8);

    std::vector<uint8_t> ihdr;
    ihdr.reserve(13);
    pushBE32(ihdr, static_cast<uint32_t>(width));
    pushBE32(ihdr, static_cast<uint32_t>(height));
    ihdr.push_back(8u); // 8 bits per channel
    ihdr.push_back(2u); // Color type 2 = Truecolor RGB
    ihdr.push_back(0u); // Compression method 0
    ihdr.push_back(0u); // Filter method 0
    ihdr.push_back(0u); // Interlace method 0

    appendChunk(outPngBytes, "IHDR", ihdr.data(), ihdr.size());
    appendChunk(outPngBytes, "IDAT", zlibStream.data(), zlibStream.size());
    appendChunk(outPngBytes, "IEND", nullptr, 0);
    return true;
}

bool Screenshot::savePngRgba8(
    const std::string& filePath,
    int width,
    int height,
    const uint8_t* rgbaPixels,
    bool flipVertically
) {
    std::vector<uint8_t> pngBytes;
    if (!encodePngRgba8(width, height, rgbaPixels, flipVertically, pngBytes)) {
        return false;
    }
    std::ofstream out(filePath, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    out.write(reinterpret_cast<const char*>(pngBytes.data()), static_cast<std::streamsize>(pngBytes.size()));
    return out.good();
}

} // namespace axiom::io
