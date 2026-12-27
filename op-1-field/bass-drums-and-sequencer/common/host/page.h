// The base's paint helpers on a PC, for the tests: they write down what a page paints. A page file is a list of shapes
// that common/host/preview.py turns into a picture. Include it after the engine.
#pragma once
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

static FILE* page_file = 0;
static int page_calls = 0;                      // paint calls so far
static std::vector<std::string> page_texts;     // every text painted, until cleared

extern "C" void op1f_paint_box(void*, int x, int y, int w, int h, unsigned colour) {
    ++page_calls;
    if (page_file) fprintf(page_file, "box %d %d %d %d %u\n", x, y, w, h, colour);
}
extern "C" void op1f_paint_line(void*, int x0, int y0, int x1, int y1, int width, unsigned colour) {
    ++page_calls;
    if (page_file) fprintf(page_file, "line %d %d %d %d %d %u\n", x0, y0, x1, y1, width, colour);
}
extern "C" int op1f_paint_text(void*, int x, int y, const char* text, unsigned colour, int scale) {
    ++page_calls;
    page_texts.push_back(text);
    if (page_file) fprintf(page_file, "text %d %d %d %u %s\n", x, y, scale, colour, text);
    const int n = (int)strlen(text);
    return n ? (6 * n - 1) * scale : 0;
}
extern "C" void op1f_paint_block(void*, int x, int y, int w, int h, const unsigned short* pixels, int stride, int key) {
    ++page_calls;
    if (!page_file) return;
    fprintf(page_file, "block %d %d %d %d %d ", x, y, w, h, key);
    for (int r = 0; r < h; ++r)
        for (int c = 0; c < w; ++c) fprintf(page_file, "%04x", pixels[r * stride + c]);
    fprintf(page_file, "\n");
}

static bool page_says(const char* text) {       // one of the texts painted holds this
    for (size_t i = 0; i < page_texts.size(); ++i)
        if (page_texts[i].find(text) != std::string::npos) return true;
    return false;
}

// One picture of the page, into a page file when given a name.
static void page_shot(void (*frame)(const Op1fFrame*), const Op1fFrame& f, const char* path) {
    page_file = path ? fopen(path, "w") : 0;
    frame(&f);
    if (page_file) fclose(page_file);
    page_file = 0;
}

// The most paint calls any of `pictures` pictures takes, 16 ms apart, half of them with the clock about to wrap.
static int page_worst(void (*frame)(const Op1fFrame*), Op1fFrame f, int pictures) {
    int worst = 0;
    for (int k = 0; k < pictures; ++k) {
        f.ms = (k & 1 ? 0u : 0xffffff00u) + (unsigned)(k >> 1) * 16u;
        f.shift = (k >> 2) & 1;
        const int before = page_calls;
        frame(&f);
        if (page_calls - before > worst) worst = page_calls - before;
    }
    return worst;
}
enum { PAGE_CALLS_MOST = 900 };
