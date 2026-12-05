#include "png2ico.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>

int main(const int argc, char *argv[]) {
    int exit_code = 1;

    FILE* ico_file = nullptr;

    uint8_t* png_buffer = nullptr;
    uint8_t* ico_buffer = nullptr;

    size_t ico_bytes_written = 0;

    if (argc < 2) {
        fprintf(stderr, "Specify a file path.\nUsage: %s input.png output.ico\n", argv[0]);
        return 1;
    }

    const char* png_file_name = argv[1];
    const char* ico_file_name = "out.ico";
    if (argc > 2 && argv[2][0] != '\0') {
        ico_file_name = argv[2];
    }

    FILE *png_file = fopen(png_file_name, "rb");
    if (png_file == nullptr) {
        fprintf(stderr, "Failed to open '%s': %s\n", png_file_name, strerror(errno));
        goto cleanup;
    }
    // find size
    if (fseek(png_file, 0, SEEK_END) != 0) {
        perror("error calculating size");
        goto cleanup;
    }
    const long png_size = ftell(png_file);
    const size_t png_len = (size_t)png_size;

    if (png_len <= 0 || png_len > UINT32_MAX) {
        fprintf(stderr, "invalid file size");
        goto cleanup;
    }
    // bring back pointer to start
    rewind(png_file);


    const size_t required_ico_size = png2ico_required_size(png_len);
    if (required_ico_size == 0) {
        fprintf(stderr,"Couldn't calculate ico file size\n");
        goto cleanup;
    }

    ico_buffer = malloc(required_ico_size);
    png_buffer = malloc(png_len);

    if (ico_buffer == nullptr || png_buffer == nullptr) {
        perror("Failed to allocate memory");
        goto cleanup;
    }

    if (fread(png_buffer,1,png_len,png_file) != png_len) {
        perror("Failed to read png file");
        goto cleanup;
    }

    const Png2IcoStatus result = png2ico_convert(png_buffer,png_len,ico_buffer,required_ico_size,&ico_bytes_written);
    if (result != PNG2ICO_OK) {
        fprintf(stderr,"%s", png2ico_strerror(result));
        goto cleanup;
    }
   ico_file = fopen(ico_file_name, "wb");
    if (ico_file == nullptr) {
        fprintf(stderr, "Failed to open '%s': %s\n", ico_file_name, strerror(errno));
        goto cleanup;
    }

    // check if expected number of bytes were not written to buffer
    if (required_ico_size != ico_bytes_written) {
        fprintf(stderr,"WARNING: expected num of bytes were not written, file may be corrupted\n");
        // only a warning
    }

    // final write to the file and check if it was written to
    if (fwrite(ico_buffer,1,ico_bytes_written,ico_file) != ico_bytes_written) {
        perror("Failed to write the output ico file");
        goto cleanup;
    }
    printf("Created ico file successfully");
    exit_code = 0;

cleanup:
    if (png_file != nullptr) fclose(png_file);
    if (ico_file != nullptr) fclose(ico_file);

    free(png_buffer);
    free(ico_buffer);
    // could set the pointers to nullptr to avoid double free or dandling pointer/use after free errors, but they won't occur here
    return exit_code;
}
