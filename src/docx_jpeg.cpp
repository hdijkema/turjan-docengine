// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_MAX_DIMENSIONS 8192
#include "stb_image.h"

namespace turjan::docx {
// Inspect before allocation. The optional DOCX target owns the decoder and
// returns independent straight-alpha pixels; no OS codecs/files/network exist.
std::shared_ptr<const ImageData> jpeg_pixels(std::span<const std::uint8_t> bytes) {
    int width=0,height=0,channels=0;
    if(bytes.size()>maximum_bytes || !stbi_info_from_memory(bytes.data(),static_cast<int>(bytes.size()),&width,&height,&channels) ||
        width<=0 || height<=0 || width>8192 || height>8192 || std::uint64_t(width)*height>16000000)
        throw std::invalid_argument("Invalid or oversized embedded JPEG");
    std::unique_ptr<stbi_uc,decltype(&stbi_image_free)> pixels(stbi_load_from_memory(bytes.data(),static_cast<int>(bytes.size()),&width,&height,&channels,4),stbi_image_free);
    if(!pixels) throw std::invalid_argument("Embedded JPEG decoding failed");
    return std::make_shared<const ImageData>(static_cast<std::uint32_t>(width),static_cast<std::uint32_t>(height),std::span<const std::uint8_t>(pixels.get(),std::size_t(width)*height*4));
}
}
