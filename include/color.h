#ifndef COLOR_H_
#define COLOR_H_
typedef struct {
  float r, g, b;
} RGB;

void get_custom_color(float result[16], RGB bg, RGB fg, float contrast);

#ifdef COLOR_IMPLEMENTATION
/* The input rgb supposed range of [0,1] */
void get_custom_color(float result[16], RGB bg, RGB fg, float contrast) {
  float color[16] = {bg.r,
                     fg.r,
                     1.0f,
                     0.0f,
                     bg.g,
                     fg.g,
                     contrast * (1 - bg.g),
                     contrast * (1 - fg.g),
                     bg.b,
                     fg.b,
                     0,
                     1,
                     1,
                     1,
                     1,
                     1};
  float input_inverse[16] = {0, 1,  0, 0, -1, 1,  -1, 1,
                             1, -1, 0, 0, 0,  -1, 1,  0};
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 4; j++) {
      result[i * 4 + j] = 0;
      for (int k = 0; k < 4; k++) {
        result[i * 4 + j] += color[i * 4 + k] * input_inverse[k * 4 + j];
      }
    }
  }
}
#endif
#endif
