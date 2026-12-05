#include <stdio.h>

int main(const int argc, char *argv[]) {
    int exit_code = 1;
    FILE *ico_file = nullptr;
    if (argc < 2) {
        fprintf(stderr, "Specify a file path");
        return 1;
    }
    FILE *png_file = fopen(argv[1], "rb");
    if (png_file == nullptr) {
        perror("Couldn't open that file");
        goto cleanup;
    }

    exit_code = 0;
    cleanup:
        if (png_file != nullptr) fclose(png_file);
    if (ico_file != nullptr) fclose(ico_file);
    return exit_code;
}