#include "png2ico.h"
#include <stdint.h>
#include <string.h>
// big endian - msB(most significant byte) at low addr
// lit endian - lsB(least significant byte) at low addr

// Reads 4 big-endian bytes into a uint32_t
static uint32_t read_be32(const uint8_t b[4]) {
    return ((uint32_t) b[0] << 24) |
           ((uint32_t) b[1] << 16) |
           ((uint32_t) b[2] << 8) |
           ((uint32_t) b[3]);
}

// write 2 byte little-endian into out
static void write_le16(uint8_t out[2], const uint16_t val) {
    out[0] = val & 0xFF;
    out[1] = val >> 8;
}

// write 4 byte little-endian into out
static void write_le32(uint8_t out[4], const uint32_t val) {
    out[0] = val & 0xFF;
    out[1] = val >> 8;
    out[2] = val >> 16;
    out[3] = val >> 24;
}

static constexpr size_t ICO_HEADER_SIZE = 6 + 16;

// function to get required png len before conversion, so other programs can know how much buffer to allocate
size_t png2ico_required_size(const size_t png_len) {
    if (png_len == 0 || png_len > UINT32_MAX || png_len > SIZE_MAX - ICO_HEADER_SIZE) {
        return 0;
    }
    return ICO_HEADER_SIZE + png_len;
}
// the convertor function
Png2IcoStatus png2ico_convert(const uint8_t *png, const size_t png_len,
                              uint8_t *out, const size_t out_cap,
                              size_t *out_written) {
    if (png == nullptr || out == nullptr || out_written == nullptr) {
        return PNG2ICO_ERR_INVALID_ARG;
    }
    // 8 byte signature + 25 byte IHDR = 33 bytes mandatory to be a valid png
    if (png_len < 33) {
        return PNG2ICO_ERR_NOT_PNG;
    }
    //  SIZE_MAX represents the platform-dependent maximum value of size_t (either 32-bit or 64-bit),
    //  whereas UINT32_MAX is always a fixed 32-bit unsigned maximum (4,294,967,295).
    // check if ong size is not bigger than platform max or possible max
    // in wasm size_t is 32bit,
    if (png_len > UINT32_MAX || png_len > SIZE_MAX - ICO_HEADER_SIZE) return PNG2ICO_ERR_TOO_LARGE;
    // check signature
    const uint8_t png_signature[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    if (memcmp(png, png_signature, 8) != 0) {
        return PNG2ICO_ERR_NOT_PNG;
    }
    // chunks - chunk data size 4 bytes, chunk type 4 bytes, chunk data(13 bytes for IHDR data), CRC32 checksum 4bytes
    // for IHDR chunk, chunk data length is always 13
    // IHDR chunk data - width(4Bytes), height(4B),bit depth(1B), color type(1B), compression method(1B), filter method(1B), interlace method(1B)
    // 13 + 4(3) = 25 total bytes of IHDR chunk
    const uint8_t *ihdr_chunk = &png[8];

    // check IHDR chunk length and type
    if (read_be32(&ihdr_chunk[0]) != 13 || memcmp(&ihdr_chunk[4], "IHDR", 4) != 0) {
        return PNG2ICO_ERR_BAD_IHDR;
    }


    const uint32_t png_width = read_be32(&ihdr_chunk[8]);
    const uint32_t png_height = read_be32(&ihdr_chunk[12]);
    if (png_width > 256 || png_height > 256) {
        return PNG2ICO_ERR_DIMENSIONS_TOO_LARGE;
    }
    if (png_width == 0 || png_height == 0) {
        return PNG2ICO_ERR_BAD_DIMENSIONS;
    }
    // ico signature
    // ICONDIR  - 6 bytes
    // idReserved - 2 bytes, value must be 0
    // idType - 2 bytes, value 1 for ICO image 2 for CUR
    // idCount - 2 bytes, number of images
    const uint8_t icondir[6] = {0x00, 0x00, 0x01, 0x00, 0x01, 0x00};
    // ICONDIRENTRY - 16 bytes
    // bWidth - 1 byte
    // bHeight - 1 byte
    // bColorCount - 1 byte
    // bReserved - 1 byte, must be 0
    // wPlanes - 2 bytes, for ico specifies color planes, should be 0 or 1
    // wBitCount - 2 bytes, bits per pixel
    // dwBytesInRes - 4 bytes, image data size in bytes
    // dwImageOffset - 4 bytes,Specifies the offset of the DIB or PNG data from the beginning of the ICO/CUR file.
    uint8_t icondirentry[16];


    // read IHDR chunk from png and set the ICONDIRENTRY values
    // png is in big endian while ico is in little endian
    // set bWidth, bHeight, bColorCount, bReserved
    icondirentry[0] = (png_width == 256) ? 0 : (uint8_t) png_width;
    icondirentry[1] = (png_height == 256) ? 0 : (uint8_t) png_height;
    icondirentry[2] = 0; // 0 when using png or >= 256 colors
    icondirentry[3] = 0;
    // write little idean value into wPlanes
    write_le16(&icondirentry[4], 1);
    // calculate bits per pixel with bit depth by color type and set wBitCount
    // bit per pixel = bit depth x number of samples per pixel
    const uint8_t bit_depth = ihdr_chunk[16];
    const uint8_t color_type = ihdr_chunk[17];
    uint8_t allowed_mask;
    switch (color_type) {
        case 0: // greyscale
            allowed_mask = 1 | 2 | 4 | 8 | 16;
            write_le16(&icondirentry[6], bit_depth);
            break;
        case 2: // truecolor / RGB
            allowed_mask = 8 | 16;
            write_le16(&icondirentry[6], bit_depth * 3);
            break;
        case 3: // indexed / palette
            allowed_mask = 1 | 2 | 4 | 8;
            write_le16(&icondirentry[6], bit_depth);
            break;
        case 4: // greyscale + alpha
            allowed_mask = 8 | 16;
            write_le16(&icondirentry[6], bit_depth * 2);
            break;
        case 6: // truecolor + alpha /RGBA
            allowed_mask = 8 | 16;
            write_le16(&icondirentry[6], bit_depth * 4);
            break;
        default:
            return PNG2ICO_ERR_UNSUPPORTED_COLOR;
    }
    // check bit depth
    // Verify bit_depth is a non-zero power of 2 AND inside the mask
    if (bit_depth == 0 || (bit_depth & (bit_depth - 1)) != 0 || !(allowed_mask & bit_depth)) {
        return PNG2ICO_ERR_UNSUPPORTED_BIT_DEPTH;
    }

    // write dwBytesInRes
    write_le32(&icondirentry[8], (uint32_t) png_len);

    // write dwImageOffset: icondir + icondirentry
    write_le32(&icondirentry[12], ICO_HEADER_SIZE);

    if (out_cap < ICO_HEADER_SIZE + png_len) {
        return PNG2ICO_ERR_BUFFER_TOO_SMALL;
    }

    // finally copy ico into out buffer
    memcpy(out, icondir, 6);
    memcpy(&out[6], icondirentry, 16);

    // copy image bits
    memcpy(&out[ICO_HEADER_SIZE], png, png_len);

    *out_written = ICO_HEADER_SIZE + png_len;
    return PNG2ICO_OK;
}
