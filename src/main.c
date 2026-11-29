#include "viewer.h"
#include <mupdf/fitz.h>
#include <mupdf/fitz/context.h>
#include <mupdf/fitz/document.h>
#include <mupdf/fitz/geometry.h>
#include <mupdf/fitz/outline.h>
#include <raylib.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s file.pdf\n", argv[0]);
        return EXIT_FAILURE;
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(1000, 1300, TextFormat("%s", fz_basename(argv[1])));
    EnableEventWaiting();
    SetTargetFPS(60);
    viewer_init(argv[1]);
    bool exitWindow = false;
    while (!exitWindow) {
        exitWindow = !viewer_update();
    }
    viewer_close();
    CloseWindow();
}
