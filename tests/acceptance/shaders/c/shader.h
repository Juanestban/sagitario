/* What `sokol-shdc --format sokol` writes, reduced: a uniform block packed and aligned to 16
 * bytes, and the description of a shader as a `static inline` function. */
#ifndef SHADER_H
#define SHADER_H
#include <stdint.h>

#if defined(_MSC_VER)
#define SOKOL_SHDC_ALIGN(a) __declspec(align(a))
#else
#define SOKOL_SHDC_ALIGN(a) __attribute__((aligned(a)))
#endif

typedef struct shader_desc { const char *label; int backend; int uniform_size; } shader_desc;

#pragma pack(push, 1)
SOKOL_SHDC_ALIGN(16) typedef struct vs_params_t {
  float mvp[4][4];
  float tint[3];
  uint8_t _pad_76[4];
} vs_params_t;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct wire_t {
  uint8_t tag;
  uint32_t size;
} wire_t;
#pragma pack(pop)

static inline const shader_desc *triangle_shader_desc(int backend) {
  static shader_desc desc;
  desc.label = "triangle";
  desc.backend = backend;
  desc.uniform_size = (int)sizeof(vs_params_t);
  return &desc;
}

static inline void wire_init(wire_t *wire, uint32_t size) {
  wire->tag = 7;
  wire->size = size;
}

/* Checks the layout C gives against the values written by Sagitario. */
float shader_check(const vs_params_t *params, const wire_t *wire, int *sizes);
#endif
