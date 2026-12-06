/* `snprintf` is standard C11; MSVC's CRT only deprecates it in favor of non-portable variants. */
#define _CRT_SECURE_NO_WARNINGS

#include "sagitario_runtime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- Reference counts and thread-local state: in the header -------------------------------- */

/* ---- Panics: in `std::core` (docs/adr/0126-atomic-statics-and-panics-in-the-core.md) ---------- */

/* ---- Formatting floats and `black_box`: C's `printf` and `volatile`, until the core can -------- */

static void *sag_alloc(size_t size) {
  void *memory = malloc(size);
  if (memory == NULL) {
    sag_panic("out of memory");
  }
  return memory;
}

static void sag_push_zeros(sag_sb *sb, int count) {
  for (int i = 0; i < count; i++) {
    sag_sb_push_bytes(sb, "0", 1);
  }
}

/* Finds the fewest significant digits that read back as the same value, then writes them in
 * positional notation (Rust's `Display` for floats). */
static void sag_push_float(sag_sb *sb, double value, int max_digits, bool is_f32) {
  if (value != value) {
    sag_sb_push_bytes(sb, "NaN", 3);
    return;
  }
  if (isinf(value)) {
    if (value < 0) {
      sag_sb_push_bytes(sb, "-inf", 4);
    } else {
      sag_sb_push_bytes(sb, "inf", 3);
    }
    return;
  }
  if (value == 0) {
    if (signbit(value)) {
      sag_sb_push_bytes(sb, "-0", 2);
    } else {
      sag_sb_push_bytes(sb, "0", 1);
    }
    return;
  }

  char text[64];
  for (int digits = 1; digits <= max_digits; digits++) {
    snprintf(text, sizeof text, "%.*e", digits - 1, value);
    double back = strtod(text, NULL);
    if (is_f32 ? (float)back == (float)value : back == value) {
      break;
    }
  }

  /* `text` looks like "-1.2345e+02": collect the digits and the exponent. */
  const char *cursor = text;
  bool negative = false;
  if (*cursor == '-') {
    negative = true;
    cursor++;
  }
  char digits[32];
  int count = 0;
  while (*cursor != '\0' && *cursor != 'e' && count < (int)sizeof digits) {
    if (*cursor >= '0' && *cursor <= '9') {
      digits[count++] = *cursor;
    }
    cursor++;
  }
  int exponent = *cursor == 'e' ? atoi(cursor + 1) : 0;
  while (count > 1 && digits[count - 1] == '0') {
    count--;
  }

  /* The decimal point goes after `point` digits. */
  int point = exponent + 1;
  if (negative) {
    sag_sb_push_bytes(sb, "-", 1);
  }
  if (point <= 0) {
    sag_sb_push_bytes(sb, "0.", 2);
    sag_push_zeros(sb, -point);
    sag_sb_push_bytes(sb, digits, (size_t)count);
  } else if (point >= count) {
    sag_sb_push_bytes(sb, digits, (size_t)count);
    sag_push_zeros(sb, point - count);
  } else {
    sag_sb_push_bytes(sb, digits, (size_t)point);
    sag_sb_push_bytes(sb, ".", 1);
    sag_sb_push_bytes(sb, digits + point, (size_t)(count - point));
  }
}

/* The last value given to `black_box`, written through a `volatile` so the write stays. */
static const void *volatile sag_black_box_sink = NULL;

void sag_black_box(const void *value) {
  sag_black_box_sink = value;
}

sag_string sag_float_format(double value, int32_t precision, bool scientific, bool upper, bool is_f32) {
  sag_sb sb;
  sag_sb_init(&sb);
  if (value != value) {
    sag_sb_push_bytes(&sb, "NaN", 3);
    return sag_sb_finish(&sb);
  }
  double magnitude = fabs(value);
  if (isinf(magnitude)) {
    sag_sb_push_bytes(&sb, "inf", 3);
    return sag_sb_finish(&sb);
  }
  if (!scientific) {
    if (precision < 0) {
      sag_push_float(&sb, magnitude, is_f32 ? 9 : 17, is_f32);
    } else {
      /* C rounds the exact value to the nearest, as Rust does. */
      int count = snprintf(NULL, 0, "%.*f", (int)precision, magnitude);
      char *text = sag_alloc((size_t)count + 1);
      snprintf(text, (size_t)count + 1, "%.*f", (int)precision, magnitude);
      sag_sb_push_bytes(&sb, text, (size_t)count);
      free(text);
    }
    return sag_sb_finish(&sb);
  }
  /* Scientific: the fewest digits that read back as the value, or `precision` decimals. */
  char text[512];
  if (precision < 0) {
    int max_digits = is_f32 ? 9 : 17;
    for (int digits = 1; digits <= max_digits; digits++) {
      snprintf(text, sizeof text, "%.*e", digits - 1, magnitude);
      double back = strtod(text, NULL);
      if (is_f32 ? (float)back == (float)magnitude : back == magnitude) {
        break;
      }
    }
  } else {
    snprintf(text, sizeof text, "%.*e", precision > 400 ? 400 : (int)precision, magnitude);
  }
  /* `text` looks like "1.2340e+02": the mantissa, without trailing zeros unless a precision
   * asks for them, then `e` and the exponent without `+` or leading zeros. */
  char *mark = strchr(text, 'e');
  size_t mantissa = mark != NULL ? (size_t)(mark - text) : strlen(text);
  if (precision < 0 && memchr(text, '.', mantissa) != NULL) {
    while (mantissa > 0 && text[mantissa - 1] == '0') {
      mantissa--;
    }
    if (mantissa > 0 && text[mantissa - 1] == '.') {
      mantissa--;
    }
  }
  sag_sb_push_bytes(&sb, text, mantissa);
  sag_sb_push_bytes(&sb, upper ? "E" : "e", 1);
  long exponent = mark != NULL ? strtol(mark + 1, NULL, 10) : 0;
  char digits[32];
  int written = snprintf(digits, sizeof digits, "%ld", exponent);
  sag_sb_push_bytes(&sb, digits, (size_t)written);
  return sag_sb_finish(&sb);
}

void sag_sb_push_f64(sag_sb *sb, double value) {
  sag_push_float(sb, value, 17, false);
}

void sag_sb_push_f32(sag_sb *sb, float value) {
  sag_push_float(sb, (double)value, 9, true);
}

/* ---- Strings, their API and parsing, `StringBuilder`, and `CString`: in `std::core` ------------ */

/* ---- Class instances --------------------------------------------------------------------- */

/* Class instances, their destruction and weak references, and `reflect`: in `std::core`. */

/* ---- Lists and slices: in `std::core` ------------------------------------------------------ */

/* ---- Hashing and order ------------------------------------------------------------------- */

/* `sag_string_hash`, `sag_f32_total_compare` and `sag_f64_total_compare` are in `std::core`
 * (docs/adr/0110-the-core-in-sagitario.md). */

/* ---- FFI --------------------------------------------------------------------------------- */

/* ---- Standard library: std::process ------------------------------------------------------ */

/* `sag_process_exit` and `sag_process_abort`: in `std::core`. */

/* ---- Tasks, threads, and tasks across threads: in `std::core` ------------------------------- */

/* ---- Statics: in `std::core` ------------------------------------------------------------- */

/* ---- Program lifecycle: in `std::core` ------------------------------------------------------- */
