#include "yamaps.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_SIMD
#define STBI_NO_THREAD_LOCALS
#define STBI_ASSERT(x) ((void)0)
#define STBI_MAX_DIMENSIONS 1024   // the biggest picture is the background, 800x480: a damaged header asks for no more
#include "stb_image.h"

// 16bpp RGB565 bottom-up DIB section: the unit's screen format, so blits need no
// conversion, and a third less memory than 24bpp. Returns the pixels, NULL on failure.
unsigned short* ImageCreate(int w, int h, Image* out)
{
    struct { BITMAPINFOHEADER h; DWORD masks[3]; } bi;
    memset(&bi, 0, sizeof(bi));
    bi.h.biSize = sizeof(BITMAPINFOHEADER);
    bi.h.biWidth = w;
    bi.h.biHeight = h;          // bottom-up
    bi.h.biPlanes = 1;
    bi.h.biBitCount = 16;
    bi.h.biCompression = BI_BITFIELDS;
    bi.masks[0] = 0xF800;
    bi.masks[1] = 0x07E0;
    bi.masks[2] = 0x001F;

    void* bits = NULL;
    HDC screen = GetDC(NULL);
    out->bmp = CreateDIBSection(screen, (BITMAPINFO*)&bi, DIB_RGB_COLORS, &bits, NULL, 0);
    ReleaseDC(NULL, screen);
    if (!out->bmp || !bits) {
        Log("image: CreateDIBSection %dx%d failed (%lu)", w, h, GetLastError());
        ImageFree(out);
        return NULL;
    }
    out->w = w;
    out->h = h;
    return (unsigned short*)bits;
}

// A PNG's chunks all within the data: stb_image takes IDAT's length on trust and asks for its memory first (the
// tester 2026-11-29: a broken raster cache hung the program - a damaged tile asked for up to 822 MB). Not a PNG: true.
static bool PngFits(const unsigned char* d, int len)
{
    static const unsigned char sig[8] = { 137, 'P', 'N', 'G', 13, 10, 26, 10 };
    if (len < 8 || memcmp(d, sig, 8))
        return true;
    for (int pos = 8; pos + 12 <= len;) {
        unsigned n = (unsigned)d[pos] << 24 | d[pos + 1] << 16 | d[pos + 2] << 8 | d[pos + 3];
        if (n > (unsigned)(len - pos - 12))
            return false;
        if (!memcmp(d + pos + 4, "IEND", 4))
            return true;
        pos += 12 + n;
    }
    return false;   // cut short before its end
}

static unsigned char* Decode(const unsigned char* data, int len, int* w, int* h, int chans)
{
    int comp;
    unsigned char* px = PngFits(data, len) ? stbi_load_from_memory(data, len, w, h, &comp, chans) : NULL;
    if (!px)
        Log("image: decode failed (%d bytes): %s", len, PngFits(data, len) ? stbi_failure_reason() : "a chunk past the end");
    return px;
}

// Decodes PNG/JPEG into a 16bpp DIB section (ImageCreate).
bool ImageFromMemory(const unsigned char* data, int len, Image* out)
{
    int w, h;
    unsigned char* rgb = Decode(data, len, &w, &h, 3);
    if (!rgb)
        return false;

    unsigned short* bits = ImageCreate(w, h, out);
    if (!bits) {
        stbi_image_free(rgb);
        return false;
    }

    int stride = ((w * 2 + 3) & ~3) / 2;
    for (int y = 0; y < h; y++) {
        const unsigned char* src = rgb + y * w * 3;
        unsigned short* dst = bits + (h - 1 - y) * stride;
        for (int x = 0; x < w; x++, src += 3)
            dst[x] = RGB565(src[0], src[1], src[2]);
    }
    stbi_image_free(rgb);
    return true;
}

// tile: a cache's tile - one that is there but does not decode (a write cut short, a card's damage) is deleted, to be
// downloaded again (it stayed: tried again each minute, and an ETag's 304 kept it broken for good)
static bool FromFile(const wchar_t* path, Image* out, bool tile)
{
    unsigned char* data = NULL;
    int len = 0;
    bool ok = ReadWholeFile(path, &data, &len) && ImageFromMemory(data, len, out);
    free(data);
    if (!ok && tile && GetFileAttributes(path) != 0xFFFFFFFF && DeleteFile(path)) {
        CacheCountSaved(0, len);
        Log("cache: a broken tile deleted (%d bytes): %S", len, path);
    }
    return ok;
}

bool ImageFromFile(const wchar_t* path, Image* out)
{
    return FromFile(path, out, false);
}

bool TileFromFile(const wchar_t* path, Image* out)
{
    return FromFile(path, out, true);
}

void ImageFree(Image* im)
{
    if (im->bmp)
        DeleteObject(im->bmp);
    im->bmp = NULL;
    im->w = im->h = 0;
}
