#include "image.hpp"
#include <cstring>
bool isImage(const uint8_t* d, size_t n) {
    return n > 8 && (!memcmp(d, "\xFF\xD8\xFF", 3) || !memcmp(d, "\x89PNG\r\n\x1A\n", 8));
}
#ifdef __SWITCH__
#include <algorithm>
#include <csetjmp>
#include <cstdio>
#include <jpeglib.h>
#include <png.h>

static const uint64_t MAX_PIXELS = 32000000; // 128 Mo en mémoire, tient aussi en mode applet

static void shrink(Pixels& p, int maxW, int maxH) {
    double s = std::min((double)maxW / p.w, (double)maxH / p.h);
    if (s >= 1) return;
    Pixels o;
    o.w = std::max(1, (int)(p.w * s));
    o.h = std::max(1, (int)(p.h * s));
    o.rgba.resize((size_t)o.w * o.h * 4);
    for (int y = 0; y < o.h; y++) {
        int y0 = (int64_t)y * p.h / o.h, y1 = std::max<int>(y0 + 1, (int64_t)(y + 1) * p.h / o.h);
        for (int x = 0; x < o.w; x++) {
            int x0 = (int64_t)x * p.w / o.w, x1 = std::max<int>(x0 + 1, (int64_t)(x + 1) * p.w / o.w);
            uint32_t c[4] = {}, n = (y1 - y0) * (x1 - x0);
            for (int j = y0; j < y1; j++)
                for (int i = x0; i < x1; i++)
                    for (int k = 0; k < 4; k++) c[k] += p.rgba[((size_t)j * p.w + i) * 4 + k];
            for (int k = 0; k < 4; k++) o.rgba[((size_t)y * o.w + x) * 4 + k] = c[k] / n;
        }
    }
    p = std::move(o);
}

struct JpegErr { jpeg_error_mgr m; jmp_buf j; };

static bool jpeg(const uint8_t* d, size_t n, int maxW, int maxH, Pixels& out) {
    jpeg_decompress_struct c;
    JpegErr e;
    c.err = jpeg_std_error(&e.m);
    e.m.error_exit = [](j_common_ptr p) { longjmp(((JpegErr*)p->err)->j, 1); };
    e.m.output_message = [](j_common_ptr) {};
    if (setjmp(e.j)) { jpeg_destroy_decompress(&c); return false; }
    jpeg_create_decompress(&c);
    jpeg_mem_src(&c, d, n);
    jpeg_read_header(&c, TRUE);
    c.out_color_space = JCS_EXT_RGBA;
    c.scale_num = 1;
    c.scale_denom = 1;
    while (c.scale_denom < 8 && ((int)(c.image_width / c.scale_denom / 2) >= maxW || (int)(c.image_height / c.scale_denom / 2) >= maxH)) c.scale_denom *= 2;
    jpeg_calc_output_dimensions(&c);
    if ((uint64_t)c.output_width * c.output_height > MAX_PIXELS) { jpeg_destroy_decompress(&c); return false; }
    jpeg_start_decompress(&c);
    out.w = c.output_width;
    out.h = c.output_height;
    out.rgba.resize((size_t)out.w * out.h * 4);
    while (c.output_scanline < c.output_height) {
        JSAMPROW row = out.rgba.data() + (size_t)c.output_scanline * out.w * 4;
        jpeg_read_scanlines(&c, &row, 1);
    }
    jpeg_finish_decompress(&c);
    jpeg_destroy_decompress(&c);
    return true;
}

static bool png(const uint8_t* d, size_t n, Pixels& out) {
    png_image i{};
    i.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&i, d, n)) return false;
    if ((uint64_t)i.width * i.height > MAX_PIXELS) { png_image_free(&i); return false; }
    i.format = PNG_FORMAT_RGBA;
    out.w = i.width;
    out.h = i.height;
    out.rgba.resize(PNG_IMAGE_SIZE(i));
    return png_image_finish_read(&i, nullptr, out.rgba.data(), 0, nullptr);
}

bool decodeImage(const uint8_t* d, size_t n, int maxW, int maxH, Pixels& out) {
    if (!isImage(d, n) || !(d[0] == 0xFF ? jpeg(d, n, maxW, maxH, out) : png(d, n, out))) return false;
    shrink(out, maxW, maxH);
    return true;
}
#endif
