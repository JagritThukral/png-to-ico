# png2ico

A lightweight, fast PNG-to-ICO converter written in C, modularized into a **zero-allocation core library** (`png2ico.h` / `png2ico.c`) and a standalone **command-line interface**.

Instead of decoding and re-encoding pixel data, `png2ico` validates the PNG header and wraps the original PNG payload directly inside a standard Windows ICO container—preserving lossless compression and alpha transparency.

## Human made

No AI used in writing code for this project, AI was only used to help draft parts of this `README.md`.

---

## Features

- **Zero Dynamic Allocation:** The core module never calls `malloc`, `calloc`, or `realloc`. Callers control all memory (stack, static arena, heap, or WebAssembly linear memory).
- **Lossless & Fast:** Embeds valid PNG images directly into the ICO container without re-encoding pixels.
- **Strict Validation:** Verifies the PNG signature, `IHDR` chunk integrity, image dimensions (`1×1` up to `256×256`), color types, and bit depths before writing.
- **Portable & Embeddable:** Depends only on `<stddef.h>`, `<stdint.h>`, and `<string.h>`—ready for desktop, embedded systems, or WebAssembly (`wasm32`).
- **C++ Friendly:** Public header wrapped with `extern "C"` guards and Doxygen documentation.

---

## Project Structure

```text
.
├── include/
│   └── png2ico.h      # Public API and Doxygen documentation
├── src/
│   ├── png2ico.c      # Zero-allocation core converter
│   └── cli.c         # CLI wrapper (file I/O and argument handling)
├── .gitignore
├── CMakeLists.txt # Cmake config file
├── LICENSE
└── README.md # the thing you are reading right now
```
*(Adjust paths above if your files live in the root directory.)*

---

## Building

### Using a C Compiler Directly (MinGW / GCC / Clang)

#### Option A: CMake
```bash
# Configure once
cmake -B build -DCMAKE_BUILD_TYPE=Release

# Build both the core library and the CLI executable
cmake --build build

# Or build ONLY the static core library (png2ico_core)
cmake --build build --target png2ico_core
```
#### Option B: GCC/Clang directly
```bash
# 1. Compile core to an object file (.o)
gcc -std=c23 -O2 -Wall -Wextra -Wconversion -Werror -c src/png2ico.c -Iinclude -o png2ico.o

# 2. Bundle into a static library (libpng2ico_core.a)
ar rcs libpng2ico_core.a png2ico.o
```

*(Note: If targeting C11/C17 instead of C23, replace `nullptr` with `NULL` in both `png2ico.c` and `cli.c`, add `assert.h` and compile with `-std=c11`.)*

---

## CLI Usage

```bash
png2ico <input.png> [output.ico]
```

### Example

```bash
./png2ico icon.png favicon.ico
```

---

## Core Library Usage

The core module requires only two function calls: query the required output buffer size, then write into your own buffer.

```c
#include "png2ico.h"
#include <stdio.h>
#include <stdlib.h>

int convert_buffer(const uint8_t *png_data, size_t png_len) {
    // 1. Calculate exact output size (22-byte ICO header + PNG size)
    size_t required = png2ico_required_size(png_len);
    if (required == 0) {
        fprintf(stderr, "Invalid or oversized PNG input\n");
        return -1;
    }

    // 2. Allocate buffer using your preferred strategy (heap, stack, or arena)
    uint8_t *ico_buf = malloc(required);
    if (!ico_buf) {
        return -1;
    }

    // 3. Convert
    size_t written = 0;
    Png2IcoStatus status = png2ico_convert(png_data, png_len, ico_buf, required, &written);
    if (status != PNG2ICO_OK) {
        fprintf(stderr, "Conversion failed: %s\n", png2ico_strerror(status));
        free(ico_buf);
        return -1;
    }

    // ico_buf[0 .. written - 1] now contains a valid .ico file
    free(ico_buf);
    return 0;
}
```

---

## API Reference

### `size_t png2ico_required_size(size_t png_len)`
Returns the exact byte size required to store the resulting `.ico` file (`22 + png_len`), or `0` if `png_len` is `0` or exceeds `UINT32_MAX`.

### `Png2IcoStatus png2ico_convert(...)`
Validates the input PNG buffer and serializes the little-endian `ICONDIR` and `ICONDIRENTRY` headers followed by the PNG payload into `out`.

#### Status Codes (`Png2IcoStatus`)

| Code | Description |
| :--- | :--- |
| `PNG2ICO_OK` | Conversion succeeded. |
| `PNG2ICO_ERR_INVALID_ARG` | One or more pointer arguments were `NULL`. |
| `PNG2ICO_ERR_NOT_PNG` | Input is smaller than a minimal PNG or lacks the 8-byte PNG signature. |
| `PNG2ICO_ERR_BAD_IHDR` | Missing or malformed `IHDR` chunk. |
| `PNG2ICO_ERR_BAD_DIMENSIONS` | Image width or height is `0`. |
| `PNG2ICO_ERR_DIMENSIONS_TOO_LARGE` | Image width or height exceeds `256` pixels. |
| `PNG2ICO_ERR_UNSUPPORTED_COLOR` | PNG color type is not supported (`0`, `2`, `3`, `4`, or `6`). |
| `PNG2ICO_ERR_UNSUPPORTED_BIT_DEPTH` | Bit depth is invalid for the specified color type. |
| `PNG2ICO_ERR_TOO_LARGE` | Input exceeds 32-bit ICO size limits (`UINT32_MAX`). |
| `PNG2ICO_ERR_BUFFER_TOO_SMALL` | Provided `out_cap` is smaller than `png2ico_required_size(png_len)`. |

---

## Limitations

- **Dimensions:** Windows ICO format supports icons up to `256×256` pixels. Larger PNGs must be resized before conversion.
- **Single Image:** Currently generates single-entry `.ico` files (one PNG per ICO container).
- **PNG Payload Format:** Supported by Windows Vista and later, as well as all modern web browsers. Legacy Windows XP tools that require uncompressed BMP-encoded icons are not targeted.

---

## License

MIT License — see [LICENSE](LICENSE) for details.
