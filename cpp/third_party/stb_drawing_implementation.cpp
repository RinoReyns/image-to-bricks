// The one translation unit that compiles stb_truetype (the letters of the instruction pictures) and stb_image_write
// (their PNG files), header-only libraries. Third-party code: it is built without our warnings and checks
// (cmake/ItbThirdParty.cmake). The PNG writer works on memory only.
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>
