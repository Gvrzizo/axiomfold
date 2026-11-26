#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace axiom::io {

class Screenshot {
public:
    // Encodes an RGBA8 pixel buffer into a valid RFC 2083 PNG byte stream (zero external libraries).
    // When `flipVertically` is true, rows are flipped from OpenGL bottom-left origin to top-left PNG order.
    static bool encodePngRgba8(
        int width,
        int height,
        const uint8_t* rgbaPixels,
        bool flipVertically,
        std::vector<uint8_t>& outPngBytes
    );

    // Writes an RGBA8 framebuffer capture directly to a `.png` file on disk.
    static bool savePngRgba8(
        const std::string& filePath,
        int width,
        int height,
        const uint8_t* rgbaPixels,
        bool flipVertically = true
    );
};

} // namespace axiom::io
