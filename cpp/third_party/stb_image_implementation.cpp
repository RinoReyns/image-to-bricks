// The one translation unit that compiles stb_image, a header-only library. Third-party code: it is built without our
// warnings and checks (cmake/ItbThirdParty.cmake). Only the PNG decoder is compiled, from memory, with a size limit.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_MAX_DIMENSIONS 16384
#include <stb_image.h>
