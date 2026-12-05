/**
 * @file png2ico.h
 * @brief Lightweight, zero-allocation PNG-to-ICO container wrapper.
 *
 * Wraps a valid PNG image buffer (up to 256x256 pixels) inside a single-image
 * Windows ICO container without re-encoding or decompressing pixel data.
 */

#ifndef PNG2ICO_H
#define PNG2ICO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Status codes returned by png2ico functions.
 */
typedef enum {
    PNG2ICO_OK = 0,                    /**< Conversion succeeded. */
    PNG2ICO_ERR_INVALID_ARG,           /**< A required pointer argument was NULL. */
    PNG2ICO_ERR_NOT_PNG,               /**< Input is too short or lacks a valid PNG signature. */
    PNG2ICO_ERR_BAD_IHDR,              /**< Missing or malformed IHDR chunk. */
    PNG2ICO_ERR_BAD_DIMENSIONS,        /**< Image width or height is zero. */
    PNG2ICO_ERR_UNSUPPORTED_COLOR,     /**< Invalid or unsupported PNG color type. */
    PNG2ICO_ERR_UNSUPPORTED_BIT_DEPTH, /**< Bit depth is invalid for the given color type. */
    PNG2ICO_ERR_DIMENSIONS_TOO_LARGE,  /**< Image width or height exceeds 256 pixels. */
    PNG2ICO_ERR_TOO_LARGE,             /**< Input buffer size exceeds 32-bit ICO format limits. */
    PNG2ICO_ERR_BUFFER_TOO_SMALL       /**< Provided output buffer capacity is insufficient. */
} Png2IcoStatus;

/**
 * @brief Calculates the exact buffer size required to hold the resulting ICO file.
 *
 * Adds the 22-byte ICO header overhead (ICONDIR + ICONDIRENTRY) to the input
 * PNG length, checking for 32-bit ICO format and @c size_t overflow limits.
 *
 * @param[in] png_len Size of the input PNG data in bytes.
 *
 * @return Required output buffer size in bytes, or @c 0 if @p png_len is 0
 *         or exceeds the maximum supported ICO payload size (@c UINT32_MAX).
 */
size_t png2ico_required_size(size_t png_len);

/**
 * @brief Wraps a PNG image buffer into a single-entry ICO file buffer.
 *
 * Validates the PNG signature, IHDR header, dimensions (1x1 to 256x256), color
 * type, and bit depth before serializing the little-endian ICO headers and
 * copying the PNG payload into @p out.
 *
 * @param[in]  png         Pointer to the source PNG byte buffer. Must not be NULL.
 * @param[in]  png_len     Size of the source PNG buffer in bytes.
 * @param[out] out         Pointer to the destination buffer. Must not be NULL.
 * @param[in]  out_cap     Maximum capacity of @p out in bytes (see png2ico_required_size()).
 * @param[out] out_written Pointer where the total bytes written will be stored.
 *                         Set to @c 0 if an error occurs (assuming @p out_written is non-NULL).
 *
 * @return @ref PNG2ICO_OK on success, or a descriptive @ref Png2IcoStatus error code.
 * @retval PNG2ICO_OK                      Conversion succeeded.
 * @retval PNG2ICO_ERR_INVALID_ARG         @p png, @p out, or @p out_written is NULL.
 * @retval PNG2ICO_ERR_NOT_PNG             @p png_len is smaller than a minimal PNG or lacks the 8-byte PNG signature.
 * @retval PNG2ICO_ERR_BAD_IHDR            First chunk is not a valid 13-byte IHDR chunk.
 * @retval PNG2ICO_ERR_BAD_DIMENSIONS      Image width or height is 0.
 * @retval PNG2ICO_ERR_DIMENSIONS_TOO_LARGE Image width or height exceeds 256 pixels.
 * @retval PNG2ICO_ERR_UNSUPPORTED_COLOR   PNG color type is not one of {0, 2, 3, 4, 6}.
 * @retval PNG2ICO_ERR_UNSUPPORTED_BIT_DEPTH PNG bit depth is invalid for its color type.
 * @retval PNG2ICO_ERR_TOO_LARGE           @p png_len exceeds @c UINT32_MAX or overflows @c size_t.
 * @retval PNG2ICO_ERR_BUFFER_TOO_SMALL    @p out_cap is less than @c png2ico_required_size(png_len).
 *
 * @note This function is stateless and thread-safe, provided @p png and @p out
 *       do not overlap in memory.
 */
Png2IcoStatus png2ico_convert(const uint8_t *png, size_t png_len,
                              uint8_t *out, size_t out_cap,
                              size_t *out_written);

/**
 * @brief tiny helper to get error messages for status codes
 *
 * @param status The status enum
 * @return Error message based on status code
 */
const char *png2ico_strerror(Png2IcoStatus status);
#ifdef __cplusplus
}
#endif

#endif /* PNG2ICO_H */
