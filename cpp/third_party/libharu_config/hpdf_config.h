/* The settings libharu's CMake writes into hpdf_config.h (hpdf_config.h.cmake), fixed here because cpp/cmake/
   ItbThirdParty.cmake compiles libharu itself: zlib compresses the page streams and pictures, libpng is not used
   (the pictures come in as raw RGB from memory). */
#ifndef ITB_HPDF_CONFIG_H
#define ITB_HPDF_CONFIG_H

#define LIBHPDF_HAVE_ZLIB

#endif
