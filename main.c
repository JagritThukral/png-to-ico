#include <stdint.h>
#include <stdio.h>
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

int main(const int argc, char **argv) {
    int exit_code = 1;
    FILE *png_file = nullptr;
    FILE *ico_file = nullptr;
    if (argc < 2) {
        fprintf(stderr, "Specify a file path");
        return 1;
    }
    png_file = fopen(argv[1], "rb");
    if (png_file == nullptr) {
        perror("Couldn't open that file");
        goto cleanup;
    }
    uint8_t file_signature[8];
    const uint8_t png_signature[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    if (fread(file_signature, 1, 8, png_file) != 8) {
        if (ferror(png_file)) {
            perror("error reading file");
        } else {
            fprintf(stderr, "unexpected end of file\n");
        }
        goto cleanup;
    }
    if (memcmp(file_signature, png_signature, 8) != 0) {
        fprintf(stderr, "not a png file");
        goto cleanup;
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


    // IHDR chunk - chunk data size(value always 13 for IHDR data)4 bytes, chunk type 4 bytes, chunk data(13 bytes for IHDR data), CRC32 checksum 4bytes

    // IHDR chunk data - width(4Bytes), height(4B),bit depth(1B), color type(1B), compression method(1B), filter method(1B), interlace method(1B)
    // 13 + 4(3) = 25 total bytes of IHDR chunk
    uint8_t IHDR_chunk[25];
    if (fread(IHDR_chunk, 1, 25, png_file) != 25) {
        if (ferror(png_file)) {
            perror("error reading file");
        } else {
            fprintf(stderr, "unexpected end of file\n");
        }
        goto cleanup;
    }
    // read IHDR chunk from png and set the ICONDIRENTRY values
    // png is in big endian while ico is in little endian

    const uint32_t png_width = read_be32(&IHDR_chunk[8]);
    const uint32_t png_height = read_be32(&IHDR_chunk[12]);
    if (png_width > 256 || png_height > 256) {
        fprintf(stderr, "Image should not exceed dimensions 256x256");
        goto cleanup;
    }
    if (png_width == 0 || png_height == 0) {
        fprintf(stderr, "Invalid image dimensions 0x0");
        goto cleanup;
    }
    // set bWidth, bHeight, bColorCount, bReserved
    icondirentry[0] = (png_width == 256) ? 0 : (uint8_t) png_width;
    icondirentry[1] = (png_height == 256) ? 0 : (uint8_t) png_height;
    icondirentry[2] = 0; // 0 when using png or >= 256 colors
    icondirentry[3] = 0;
    // write little idean value into wPlanes
    write_le16(&icondirentry[4], 1);
    // calculate bits per pixel with bit depth by color type and set wBitCount
    // bit per pixel = bit depth x number of samples per pixel
    const uint8_t bit_depth = IHDR_chunk[16];
    const uint8_t color_type = IHDR_chunk[17];
    switch (color_type) {
        case 0: // greyscale
            write_le16(&icondirentry[6], bit_depth);
            break;
        case 2: // truecolor / RGB
            write_le16(&icondirentry[6], bit_depth * 3);
            break;
        case 3: // indexed / palette
            write_le16(&icondirentry[6], bit_depth);
            break;
        case 4: // greyscale + alpha
            write_le16(&icondirentry[6], bit_depth * 2);
            break;
        case 6: // truecolor + alpha /RGBA
            write_le16(&icondirentry[6], bit_depth * 4);
            break;
        default:
            fprintf(stderr, "invalid color type in IHDR chunk");
            goto cleanup;
            break;
    }
    // find size
    if (fseek(png_file, 0, SEEK_END) != 0) {
        perror("error calculating size");
        goto cleanup;
    }
    const long png_size = ftell(png_file);
    if (png_size < 0 || png_size > UINT32_MAX) {
        fprintf(stderr, "invalid file size");
        goto cleanup;
    }
    // write dwBytesInRes
    write_le32(&icondirentry[8], (uint32_t) png_size);

    // move back to start for copying bytes
    rewind(png_file);

    // write dwImageOffset: icondir + icondirentry
    write_le32(&icondirentry[12], 22);

    // finally write the ico file
    ico_file = fopen("out.ico", "wb");
    if (ico_file == nullptr) {
        perror("Couldn't open out.ico");
        goto cleanup;
    }

    if (fwrite(icondir, 1, 6, ico_file) != 6) {
        perror("error writing file");
    }
    if (fwrite(icondirentry, 1, 16, ico_file) != 16) {
        perror("error writing file");
    }
    // png into ico
    uint8_t buf[4096];
    size_t bytes_read;
    while ((bytes_read = fread(buf, 1, sizeof(buf), png_file)) > 0) {
        if (fwrite(buf, 1, bytes_read, ico_file) != bytes_read) {
            perror("the bytes read were not written");
        }
    }
    if (ferror(png_file)) {
        perror("error reading file");
        goto cleanup;
    }
    printf("Done.");
    exit_code = 0;
cleanup:
    if (png_file != nullptr) fclose(png_file);
    if (ico_file != nullptr) fclose(ico_file);
    return exit_code;
}
