#ifndef VIEWER_H_
#define VIEWER_H_

#include "nob.h"
#include "raygui.h"
#include <mupdf/fitz.h>
#include <raylib.h>

void viewer_init(char* input);
bool viewer_update();
void viewer_close();
#endif
