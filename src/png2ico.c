#include "png2ico.h"
#include <stdint.h>
#include <string.h>

/* Note:
 * big endian - msB (most significant byte) at low addr
 * lit endian - lsB (least significant byte) at low addr
 */

// ICO file header / ICONDIR (6 bytes)
typedef struct {
    uint16_t idReserved; // Must be 0
    uint16_t idType; // 1 = ICO, 2 = CUR
    uint16_t idCount; // Number of images in the file
} IconDir;

// ICONDIRENTRY (16 bytes)
typedef struct {
    uint8_t bWidth; // 0 means 256px
    uint8_t bHeight; // 0 means 256px
    uint8_t bColorCount; // 0 when using PNG or >= 256 colors
    uint8_t bReserved; // Must be 0
    uint16_t wPlanes; // Color planes (should be 0 or 1 for ICO)
    uint16_t wBitCount; // Bits per pixel
    uint32_t dwBytesInRes; // Image data size in bytes
    uint32_t dwImageOffset; // Offset of image data from beginning of file
} IconDirEntry;

static_assert(sizeof(IconDir) == 6, "IconDir must be 6 bytes");
static_assert(sizeof(IconDirEntry) == 16, "IconDirEntry must be 16 bytes");

enum {
    PNG_SIG_SIZE = 8,
    IHDR_CHUNK_SIZE = 25, // 4 (len) + 4 (type) + 13 (data) + 4 (CRC)
    MIN_PNG_SIZE = PNG_SIG_SIZE + IHDR_CHUNK_SIZE,
    ICO_HEADER_SIZE = sizeof(IconDir) + sizeof(IconDirEntry)
};

// PNG stores multibyte integers in big-endian; read safely without unaligned access
static uint32_t read_be32(const uint8_t b[4]) {
    return ((uint32_t) b[0] << 24) |
           ((uint32_t) b[1] << 16) |
           ((uint32_t) b[2] << 8) |
           ((uint32_t) b[3]);
}

// Write 2-byte little-endian into out
static void write_le16(uint8_t out[2], const uint16_t val) {
       out[0] = (uint8_t)(val & 0xFF);
    out[1] = (uint8_t)((val >> 8) & 0xFF);
}

// Write 4-byte little-endian into out
static void write_le32(uint8_t out[4], const uint32_t val) {
    out[0] = (uint8_t)(val & 0xFF);
    out[1] = (uint8_t)((val >> 8) & 0xFF);
    out[2] = (uint8_t)((val >> 16) & 0xFF);
    out[3] = (uint8_t)((val >> 24) & 0xFF);
}

// Serialize IconDir in little-endian wire format
static void serialize_icondir(uint8_t out[6], const IconDir *dir) {
    write_le16(&out[0], dir->idReserved);
    write_le16(&out[2], dir->idType);
    write_le16(&out[4], dir->idCount);
}

// Serialize IconDirEntry in little-endian wire format
static void serialize_icondirentry(uint8_t out[16], const IconDirEntry *e) {
    out[0] = e->bWidth;
    out[1] = e->bHeight;
    out[2] = e->bColorCount;
    out[3] = e->bReserved;
    write_le16(&out[4], e->wPlanes);
    write_le16(&out[6], e->wBitCount);
    write_le32(&out[8], e->dwBytesInRes);
    write_le32(&out[12], e->dwImageOffset);
}

size_t png2ico_required_size(const size_t png_len) {
    if (png_len == 0 || png_len > UINT32_MAX || png_len > SIZE_MAX - ICO_HEADER_SIZE) {
        return 0;
    }
    return ICO_HEADER_SIZE + png_len;
}

Png2IcoStatus png2ico_convert(const uint8_t *png, const size_t png_len,
                              uint8_t *out, const size_t out_cap,
                              size_t *out_written) {
    if (png == nullptr || out == nullptr || out_written == nullptr) {
        return PNG2ICO_ERR_INVALID_ARG;
    }
    *out_written = 0;

    if (png_len < MIN_PNG_SIZE) {
        return PNG2ICO_ERR_NOT_PNG;
    }
    // In WASM size_t is 32-bit; guard against both platform size_t and ICO 32-bit overflow
    if (png_len > UINT32_MAX || png_len > SIZE_MAX - ICO_HEADER_SIZE) {
        return PNG2ICO_ERR_TOO_LARGE;
    }

    static const uint8_t png_signature[PNG_SIG_SIZE] = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A
    };
    if (memcmp(png, png_signature, PNG_SIG_SIZE) != 0) {
        return PNG2ICO_ERR_NOT_PNG;
    }

    // IHDR chunk: length (4B) + "IHDR" (4B) + data (13B) + CRC32 (4B) = 25B
    const uint8_t *ihdr_chunk = &png[PNG_SIG_SIZE];
    if (read_be32(&ihdr_chunk[0]) != 13 || memcmp(&ihdr_chunk[4], "IHDR", 4) != 0) {
        return PNG2ICO_ERR_BAD_IHDR;
    }

    // IHDR data: width (4B), height (4B), bit_depth (1B), color_type (1B)
    const uint32_t png_width = read_be32(&ihdr_chunk[8]);
    const uint32_t png_height = read_be32(&ihdr_chunk[12]);
    if (png_width > 256 || png_height > 256) {
        return PNG2ICO_ERR_DIMENSIONS_TOO_LARGE;
    }
    if (png_width == 0 || png_height == 0) {
        return PNG2ICO_ERR_BAD_DIMENSIONS;
    }

    const uint8_t bit_depth = ihdr_chunk[16];
    const uint8_t color_type = ihdr_chunk[17];
    // as all allowed bit depth values are in power of 2, we can use bit mask and check if bit depth is valid
    // bit masking is packing multiple boolean values in a single byte
    uint8_t allowed_mask;
    uint16_t bpp;

    // Bits per pixel = bit_depth * samples_per_pixel
    switch (color_type) {
        case 0: // greyscale
            allowed_mask = 1 | 2 | 4 | 8 | 16;
            bpp = bit_depth;
            break;
        case 2: // truecolor / RGB
            allowed_mask = 8 | 16;
            bpp = bit_depth * 3;
            break;
        case 3: // indexed / palette
            allowed_mask = 1 | 2 | 4 | 8;
            bpp = bit_depth;
            break;
        case 4: // greyscale + alpha
            allowed_mask = 8 | 16;
            bpp = bit_depth * 2;
            break;
        case 6: // truecolor + alpha / RGBA
            allowed_mask = 8 | 16;
            bpp = bit_depth * 4;
            break;
        default:
            return PNG2ICO_ERR_UNSUPPORTED_COLOR;
    }

    // Verify bit_depth is a non-zero power of 2 allowed for this color_type
    if (bit_depth == 0 || (bit_depth & (bit_depth - 1)) != 0 || !(allowed_mask & bit_depth)) {
        return PNG2ICO_ERR_UNSUPPORTED_BIT_DEPTH;
    }

    if (out_cap < ICO_HEADER_SIZE + png_len) {
        return PNG2ICO_ERR_BUFFER_TOO_SMALL;
    }

    const IconDir dir = {
        .idReserved = 0,
        .idType = 1,
        .idCount = 1
    };

    const IconDirEntry entry = {
        .bWidth = (png_width == 256) ? 0 : (uint8_t) png_width,
        .bHeight = (png_height == 256) ? 0 : (uint8_t) png_height,
        .bColorCount = 0,
        .bReserved = 0,
        .wPlanes = 1,
        .wBitCount = bpp,
        .dwBytesInRes = (uint32_t) png_len,
        .dwImageOffset = ICO_HEADER_SIZE
    };

    serialize_icondir(&out[0], &dir);
    serialize_icondirentry(&out[sizeof(IconDir)], &entry);
    memcpy(&out[ICO_HEADER_SIZE], png, png_len);

    *out_written = ICO_HEADER_SIZE + png_len;
    return PNG2ICO_OK;
}

const char *png2ico_strerror(Png2IcoStatus status) {
    switch (status) {
        case PNG2ICO_OK:
            return "ok";
        case PNG2ICO_ERR_INVALID_ARG:
            return "Invalid arguments given";
        case PNG2ICO_ERR_NOT_PNG:
            return "Not a valid png file";
        case PNG2ICO_ERR_BAD_IHDR:
            return "Issue with image encoding (IHDR chunk specifically)";
        case PNG2ICO_ERR_BAD_DIMENSIONS:
            return "Image has invalid dimensions - 0x0";
        case PNG2ICO_ERR_UNSUPPORTED_COLOR:
            return "Image has invalid color type";
        case PNG2ICO_ERR_UNSUPPORTED_BIT_DEPTH:
            return "Image has invalid bit depth";
        case PNG2ICO_ERR_DIMENSIONS_TOO_LARGE:
            return "Image width or height exceeds 256 pixels";
        case PNG2ICO_ERR_TOO_LARGE:
            return "The image is too big to work with";
        case PNG2ICO_ERR_BUFFER_TOO_SMALL:
            return "The buffer size was insufficient";
    }
    return "Unknown Error";
}
