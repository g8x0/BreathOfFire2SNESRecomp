/* stb_image for Android. On Windows the engine's GLSL shader code compiles it; that code is not in the Android build. */
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_THREAD_LOCALS
#define STBI_ONLY_PNG
#define STBI_MAX_DIMENSIONS 4096
#define STBI_NO_FAILURE_STRINGS
#include "../snesrecomp/third_party/stb/stb_image.h"
