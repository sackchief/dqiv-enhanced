/* stb_image (reading PNGs: the DS Lite console, texture packs) and stb_image_write (screenshots), for gl_render.c */
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_THREAD_LOCALS                 /* (MinGW: thread-locals would need libwinpthread-1.dll next to the game) */
#include "stb_image.h"
#include "stb_image_write.h"
