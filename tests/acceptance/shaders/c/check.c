#include "shader.h"
#include <stdalign.h>

float shader_check(const vs_params_t *params, const wire_t *wire, int *sizes) {
  sizes[0] = (int)sizeof(vs_params_t);
  sizes[1] = (int)alignof(vs_params_t);
  sizes[2] = (int)sizeof(wire_t);
  sizes[3] = (int)wire->size;
  return params->mvp[3][1] + params->tint[2];
}
