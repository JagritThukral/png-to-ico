#ifndef PNG2ICO_H
#define PNG2ICO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PNG2ICO_OK = 0,
    PNG2ICO_ERR_INVALID_ARG,
    PNG2ICO_ERR_NOT_PNG,
    PNG2ICO_ERR_BAD_IHDR,
    PNG2ICO_ERR_BAD_DIMENSIONS,
    PNG2ICO_ERR_UNSUPPORTED_COLOR,
    PNG2ICO_ERR_UNSUPPORTED_BIT_DEPTH,
    PNG2ICO_ERR_DIMENSIONS_TOO_LARGE,
    PNG2ICO_ERR_TOO_LARGE,
    PNG2ICO_ERR_BUFFER_TOO_SMALL
} Png2IcoStatus;

size_t png2ico_required_size(size_t png_len);
Png2IcoStatus png2ico_convert(const uint8_t *png,size_t png_len,
                              uint8_t *out, size_t out_cap,
                              size_t *out_written);

#ifdef __cplusplus
}
#endif

#endif