#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// Simple C-linkage wrappers to ensure symbols are available to the C++ program
extern "C" {
    unsigned char* my_stbi_load(const char* filename, int* x, int* y, int* channels_in_file, int desired_channels) {
        return stbi_load(filename, x, y, channels_in_file, desired_channels);
    }
    float* my_stbi_loadf(const char* filename, int* x, int* y, int* channels_in_file, int desired_channels) {
        return stbi_loadf(filename, x, y, channels_in_file, desired_channels);
    }
    void my_stbi_image_free(void* retval_from_stbi_load) {
        stbi_image_free(retval_from_stbi_load);
    }
}
