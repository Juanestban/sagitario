/* Sagitario runtime: support code linked into every program. Strict, portable C11.
 * Defining SAG_RELEASE selects release semantics: integer overflow wraps instead of panicking. */
#ifndef SAGITARIO_RUNTIME_H
#define SAGITARIO_RUNTIME_H

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- Panics ---------------------------------------------------------------------------- */

/* Prints `panic: message` to stderr and exits with code 101. */
_Noreturn void sag_panic(const char *message);
/* Prints `panic at file:line: message` to stderr and exits with code 101. */
_Noreturn void sag_panic_at(const char *message, const char *file, int line);

/* ---- Reference counts ------------------------------------------------------------------ */

/* The operations of `std::sys::Atomic`, in every program: the core's statics use them
 * (docs/adr/0126-atomic-statics-and-panics-in-the-core.md, Q875). */
#include <stdatomic.h>
/* With an ordering of `std::sync::Ordering` as a number:
 * 0 `Relaxed`, 1 `Release`, 2 `Acquire`, 3 `AcqRel`, 4 `SeqCst`; `std::sync` rejects those an
 * operation does not allow (docs/adr/0098-locks-orderings-and-threads.md, Q676). */
#define SAG_MEMORY_ORDER(order)                                                                \
  ((order) == 0   ? memory_order_relaxed                                                       \
   : (order) == 1 ? memory_order_release                                                       \
   : (order) == 2 ? memory_order_acquire                                                       \
   : (order) == 3 ? memory_order_acq_rel                                                       \
                  : memory_order_seq_cst)
#define sag_atomic_load(object, order) atomic_load_explicit((object), SAG_MEMORY_ORDER(order))
#define sag_atomic_store(object, value, order) atomic_store_explicit((object), (value), SAG_MEMORY_ORDER(order))
#define sag_atomic_exchange(object, value, order) atomic_exchange_explicit((object), (value), SAG_MEMORY_ORDER(order))
#define sag_atomic_fetch_add(object, value, order) atomic_fetch_add_explicit((object), (value), SAG_MEMORY_ORDER(order))
#define sag_atomic_fetch_sub(object, value, order) atomic_fetch_sub_explicit((object), (value), SAG_MEMORY_ORDER(order))
#define sag_atomic_fetch_and(object, value, order) atomic_fetch_and_explicit((object), (value), SAG_MEMORY_ORDER(order))
#define sag_atomic_fetch_or(object, value, order) atomic_fetch_or_explicit((object), (value), SAG_MEMORY_ORDER(order))
#define sag_atomic_fetch_xor(object, value, order) atomic_fetch_xor_explicit((object), (value), SAG_MEMORY_ORDER(order))
#define sag_atomic_compare_exchange_strong(object, expected, desired, success, failure)             \
  atomic_compare_exchange_strong_explicit((object), (expected), (desired), SAG_MEMORY_ORDER(success), \
                                          SAG_MEMORY_ORDER(failure))
#define sag_atomic_compare_exchange_weak(object, expected, desired, success, failure)               \
  atomic_compare_exchange_weak_explicit((object), (expected), (desired), SAG_MEMORY_ORDER(success),   \
                                        SAG_MEMORY_ORDER(failure))
#define sag_atomic_thread_fence(order) atomic_thread_fence(SAG_MEMORY_ORDER(order))

/* A reference count, atomic or plain by object (docs/adr/0128-counts-by-object.md): an object
 * uses `shared`, initialized with `atomic_init`, or `plain`, for its whole life (Q880). */
typedef union sag_count {
  size_t plain;
  atomic_size_t shared;
} sag_count;

/* A program using threads is compiled with SAG_THREADS: strings and `CString`, always `Send`,
 * count atomically there (Q881). Without it every count is plain and the kind is ignored. */
#ifdef SAG_THREADS
#define SAG_SEND_SHARED true
#define SAG_THREAD_LOCAL _Thread_local
#else
#define SAG_SEND_SHARED false
#define SAG_THREAD_LOCAL
#endif

static inline void sag_count_init(sag_count *count, size_t value, bool shared) {
#ifdef SAG_THREADS
  if (shared) {
    atomic_init(&count->shared, value);
    return;
  }
#endif
  (void)shared;
  count->plain = value;
}

static inline void sag_count_inc(sag_count *count, bool shared) {
#ifdef SAG_THREADS
  if (shared) {
    atomic_fetch_add_explicit(&count->shared, 1, memory_order_relaxed);
    return;
  }
#endif
  (void)shared;
  count->plain++;
}

/* The new count. The release ordering publishes this thread's writes to the object; the acquire
 * ordering lets the thread that drops it see the writes of every other one. */
static inline size_t sag_count_dec(sag_count *count, bool shared) {
#ifdef SAG_THREADS
  if (shared) {
    return atomic_fetch_sub_explicit(&count->shared, 1, memory_order_acq_rel) - 1;
  }
#endif
  (void)shared;
  return --count->plain;
}

static inline size_t sag_count_get(sag_count *count, bool shared) {
#ifdef SAG_THREADS
  if (shared) {
    return atomic_load_explicit(&count->shared, memory_order_acquire);
  }
#endif
  (void)shared;
  return count->plain;
}

/* Adds one unless the count is zero: a weak reference upgraded while another thread drops the
 * last strong one. */
static inline bool sag_count_inc_nonzero(sag_count *count, bool shared) {
#ifdef SAG_THREADS
  if (shared) {
    size_t value = atomic_load_explicit(&count->shared, memory_order_relaxed);
    while (value != 0) {
      if (atomic_compare_exchange_weak_explicit(&count->shared, &value, value + 1, memory_order_acquire, memory_order_relaxed)) {
        return true;
      }
    }
    return false;
  }
#endif
  (void)shared;
  if (count->plain == 0) {
    return false;
  }
  count->plain++;
  return true;
}

/* ---- Strings (ARC) --------------------------------------------------------------------- */

typedef struct sag_string_buf sag_string_buf;

/* An immutable UTF-8 string. `buf` owns the bytes and is reference counted; it is NULL for
 * static literals and the empty string, which are never freed. */
typedef struct sag_string {
  const uint8_t *ptr;
  size_t len;
  sag_string_buf *buf;
} sag_string;

/* The bytes of a string, after its count and length. */
struct sag_string_buf {
  sag_count refcount;
  size_t len;
  uint8_t bytes[];
};

/* Whether the counts of `Send` objects are atomic: in a program using threads. */
static inline bool sag_send_shared(void) {
  return SAG_SEND_SHARED;
}

sag_string sag_string_from_static(const char *bytes, size_t len);
sag_string sag_string_empty(void);
/* Frees a buffer whose last reference went away. */
void sag_string_buf_free(sag_string_buf *buf);

/* Inline, as `sag_object_retain`: the generated code retains and releases strings everywhere
 * (docs/adr/0128-counts-by-object.md, Q882). */
static inline void sag_string_retain(sag_string s) {
  if (s.buf != NULL) {
    sag_count_inc(&s.buf->refcount, SAG_SEND_SHARED);
  }
}

static inline void sag_string_release(sag_string s) {
  if (s.buf != NULL && sag_count_dec(&s.buf->refcount, SAG_SEND_SHARED) == 0) {
    sag_string_buf_free(s.buf);
  }
}

/* Builds a new string; `sag_sb_finish` returns it with one reference. */
typedef struct sag_sb {
  uint8_t *data;
  size_t len;
  size_t cap;
} sag_sb;

void sag_sb_init(sag_sb *sb);
void sag_sb_push_bytes(sag_sb *sb, const char *bytes, size_t len);
void sag_sb_push_str(sag_sb *sb, sag_string s);
void sag_sb_push_i64(sag_sb *sb, int64_t value);
void sag_sb_push_u64(sag_sb *sb, uint64_t value);
/* Shortest decimal that converts back to the same value, without exponent. */
void sag_sb_push_f64(sag_sb *sb, double value);
void sag_sb_push_f32(sag_sb *sb, float value);
void sag_sb_push_bool(sag_sb *sb, bool value);
void sag_sb_push_char(sag_sb *sb, uint32_t c);

/* The debug form of values, `{x:?}` (docs/adr/0089-display-debug-and-format-specifiers.md, Q588):
 * the C of each type calls these. A string or character between quotes with Rust's escapes; an
 * address in hexadecimal; before an element, a separator, or a line indented by `indent` levels
 * of four spaces when `pretty` (`{x:#?}`), `spaced` putting a space after an opening brace; after
 * the last one, the closing text. `sag_debug_enter` returns false for an object whose form is
 * being written already, a cycle, and `sag_debug_leave` ends the last one entered. */
void sag_sb_push_debug_str(sag_sb *sb, sag_string s);
void sag_sb_push_debug_char(sag_sb *sb, uint32_t c);
void sag_sb_push_address(sag_sb *sb, const void *address);
void sag_debug_next(sag_sb *sb, bool first, int32_t indent, bool pretty, bool spaced);
void sag_debug_end(sag_sb *sb, bool any, int32_t indent, bool pretty, bool spaced, const char *close);
bool sag_debug_enter(const void *object);
void sag_debug_leave(void);
sag_string sag_sb_finish(sag_sb *sb);

/* ---- Printing (prelude) ---------------------------------------------------------------- */

void sag_print(sag_string s);
void sag_println(sag_string s);
void sag_eprintln(sag_string s);
void sag_eprint(sag_string s);

/* Like `sag_panic_at`, with a message held in a `String` (`expect`). */
_Noreturn void sag_panic_str_at(sag_string message, const char *file, int line);
/* Prints the error returned by `main` (`error: ...`) to stderr. */
void sag_report_main_error(sag_string message);

/* ---- String API (docs/spec/02-types.md#string-f1) -------------------------------------
 * Byte indices; strings are always valid UTF-8. Functions returning `sag_string` return it
 * with one reference owned by the caller. */

static inline size_t sag_string_len(sag_string s) {
  return s.len;
}
static inline bool sag_string_is_empty(sag_string s) {
  return s.len == 0;
}
sag_string sag_string_concat(sag_string a, sag_string b);
/* Byte-wise lexicographic order: negative, zero or positive. */
int sag_string_cmp(sag_string a, sag_string b);
bool sag_string_contains(sag_string s, sag_string pattern);
bool sag_string_starts_with(sag_string s, sag_string prefix);
bool sag_string_ends_with(sag_string s, sag_string suffix);
/* The byte index of the first occurrence, or SIZE_MAX. */
size_t sag_string_find(sag_string s, sag_string pattern);
sag_string sag_string_trim(sag_string s);
sag_string sag_string_trim_start(sag_string s);
sag_string sag_string_trim_end(sag_string s);
sag_string sag_string_to_ascii_uppercase(sag_string s);
sag_string sag_string_to_ascii_lowercase(sag_string s);
sag_string sag_string_replace(sag_string s, sag_string from, sag_string to);
sag_string sag_string_repeat_at(sag_string s, size_t count, const char *file, int line);
sag_string sag_string_substring_at(sag_string s, size_t start, size_t end, const char *file, int line);
/* Decodes the character at `*index` and advances `*index` past it. */
uint32_t sag_utf8_next(sag_string s, size_t *index);
/* The length of the UTF-8 sequence at the start of the `len` bytes at `b`: the whole character
 * when `*valid`, or the ill-formed prefix one U+FFFD replaces. */
size_t sag_utf8_sequence(const uint8_t *b, size_t len, bool *valid);

/* Parsing: on success the value is stored and `*error` is the empty string; otherwise
 * `*error` holds Rust's message (owned by the caller). */
bool sag_parse_signed(sag_string s, int64_t min, int64_t max, int64_t *value, sag_string *error);
bool sag_parse_unsigned(sag_string s, uint64_t max, uint64_t *value, sag_string *error);
bool sag_parse_float(sag_string s, double *value, sag_string *error);

/* ---- char (ASCII) ------------------------------------------------------------------------ */

static inline bool sag_char_is_ascii_digit(uint32_t c) {
  return c >= '0' && c <= '9';
}
static inline bool sag_char_is_ascii_uppercase(uint32_t c) {
  return c >= 'A' && c <= 'Z';
}
static inline bool sag_char_is_ascii_lowercase(uint32_t c) {
  return c >= 'a' && c <= 'z';
}
static inline bool sag_char_is_ascii_alphabetic(uint32_t c) {
  return sag_char_is_ascii_uppercase(c) || sag_char_is_ascii_lowercase(c);
}
static inline bool sag_char_is_ascii_alphanumeric(uint32_t c) {
  return sag_char_is_ascii_alphabetic(c) || sag_char_is_ascii_digit(c);
}
/* Rust's definition: space, tab, line feed, form feed, carriage return. */
static inline bool sag_char_is_ascii_whitespace(uint32_t c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r';
}
static inline uint32_t sag_char_to_ascii_uppercase(uint32_t c) {
  return sag_char_is_ascii_lowercase(c) ? c - 32 : c;
}
static inline uint32_t sag_char_to_ascii_lowercase(uint32_t c) {
  return sag_char_is_ascii_uppercase(c) ? c + 32 : c;
}
/* `code` if it is a Unicode scalar value (not a surrogate, at most 0x10FFFF), or UINT32_MAX:
 * `char::from_u32`. */
static inline uint32_t sag_char_from_u32(uint32_t code) {
  return code <= 0x10FFFFu && (code < 0xD800u || code > 0xDFFFu) ? code : UINT32_MAX;
}
/* The digit's value in `radix` (2 to 36), or UINT32_MAX; panics on an invalid radix. */
uint32_t sag_char_to_digit_at(uint32_t c, uint32_t radix, const char *file, int line);

/* ---- StringBuilder (ARC reference) -------------------------------------------------------- */

typedef struct sag_builder_obj *sag_builder;

sag_builder sag_builder_new(void);
void sag_builder_retain(sag_builder builder);
void sag_builder_release(sag_builder builder);
void sag_builder_append(sag_builder builder, sag_string s);
void sag_builder_append_char(sag_builder builder, uint32_t c);
size_t sag_builder_len(sag_builder builder);
bool sag_builder_is_empty(sag_builder builder);
void sag_builder_clear(sag_builder builder);
sag_string sag_builder_to_string(sag_builder builder);
/* `insert`, `truncate`, `pop`, `capacity` and `reserve` (docs/adr/0093-everyday-methods.md, Q620):
 * an index inside a character panics, as Rust's; `pop` gives 0x110000 when the text is empty. */
void sag_builder_insert_at(sag_builder builder, size_t index, sag_string text, const char *file, int line);
void sag_builder_truncate_at(sag_builder builder, size_t len, const char *file, int line);
uint32_t sag_builder_pop(sag_builder builder);
size_t sag_builder_capacity(sag_builder builder);
void sag_builder_reserve(sag_builder builder, size_t additional);

/* ---- Class instances (ARC, docs/spec/03-memory.md) ---------------------------------------- */

/* An entry of a vtable: a method, converted back to its own type before it is called. */
typedef void (*sag_method)(void);

/* What an instance knows of its class: its `TypeId`, made of its name so that every binary
 * agrees on it, its parent and its name. `is` and `as` walk the parents, also for instances
 * created by a plugin (docs/adr/0123-plugins.md). */
/* A field of a class for `reflect::fields`: its name, the `TypeId`s of its class and of its
 * type, the name of its type, and the functions reading and writing it (docs/adr/0123-plugins.md). */
typedef bool (*sag_field_access)(void *instance, uint64_t type, void *value);

typedef struct sag_field_info {
  const char *name;
  uint64_t owner;
  uint64_t type;
  const char *type_name;
  bool writable;
  sag_field_access get;
  sag_field_access set;
} sag_field_info;

typedef struct sag_class {
  uint64_t id;
  const struct sag_class *parent;
  const char *name;
  /* Its own fields, when the program reflects them: inherited ones are its parent's. */
  size_t field_count;
  const sag_field_info *fields;
} sag_class;

/* The header every class instance starts with. `strong` counts the references to the object;
 * when it reaches zero, `drop` releases the object's fields. `weak` counts the weak references,
 * plus one held by all the strong ones together; the memory is freed when it reaches zero.
 * `vtable` lists the methods called with dynamic dispatch, or is NULL when the class has
 * none. */
typedef struct sag_object {
  sag_count strong;
  sag_count weak;
  /* Whether its counts are atomic (docs/adr/0128-counts-by-object.md, Q881). */
  bool shared;
  void (*drop)(struct sag_object *object);
  const sag_method *vtable;
  /* NULL for the objects that are not class instances: lists, closures, boxes. */
  const sag_class *class_info;
} sag_object;

/* Allocates `size` bytes for an object; panics when out of memory. */
void *sag_object_alloc(size_t size);
/* Gives a new object one reference, its drop function and its vtable, and the kind of its counts. */
void sag_object_init(sag_object *object, void (*drop)(sag_object *object), const sag_method *vtable, const sag_class *class_info, bool shared);
/* Whether `object`, an instance, is of the class whose `TypeId` is `id` or of a subclass. */
bool sag_class_is(const sag_object *object, uint64_t id);
/* `reflect::class_of` and `reflect::fields` of an instance: its class, and its fields, those of
 * its parents first. */
uint64_t sag_reflect_class_id(void *object);
const char *sag_reflect_class_name(void *object);
size_t sag_reflect_field_count(void *object);
const char *sag_reflect_field_name(void *object, size_t index);
uint64_t sag_reflect_field_owner(void *object, size_t index);
uint64_t sag_reflect_field_type(void *object, size_t index);
const char *sag_reflect_field_type_name(void *object, size_t index);
bool sag_reflect_field_writable(void *object, size_t index);
sag_field_access sag_reflect_field_getter(void *object, size_t index);
sag_field_access sag_reflect_field_setter(void *object, size_t index);
/* Both take a pointer to an object (whose first member is its `sag_object`), or NULL. */
/* Destroys an object whose last strong reference went away (`sag_object_release`). Objects whose
 * last reference goes away while another is being destroyed are destroyed after it, in a loop,
 * so long chains of objects do not exhaust the stack. */
void sag_object_destroy(sag_object *object);
/* Around the `drop` of a class implementing `Drop`, while its object is destroyed
 * (docs/adr/0096-streams-files-and-drop.md, Q655): the object has one strong reference while it
 * runs, so a copy of `self` taken and released there does not destroy it again; when it returns,
 * a reference left besides that one is `self` kept alive, and panics. */
bool sag_object_drop_begin(sag_object *object);
void sag_object_drop_end(sag_object *object, bool dropping);

static inline void sag_object_retain(void *object) {
  if (object != NULL) {
    sag_object *header = (sag_object *)object;
    sag_count_inc(&header->strong, header->shared);
  }
}

static inline void sag_object_release(void *object) {
  if (object != NULL && sag_count_dec(&((sag_object *)object)->strong, ((sag_object *)object)->shared) == 0) {
    sag_object_destroy((sag_object *)object);
  }
}
/* Runs the drop function of `object`, with the type C gives it, for `std::core`. */
static inline void sag_object_run_drop(void *object) {
  ((sag_object *)object)->drop((sag_object *)object);
}
/* The stack of objects being destroyed, per thread: `sag_drop_own` marks a thread the runtime
 * started, which calls `sag_drop_free` when it ends. */
void sag_drop_own(void);
void sag_drop_free(void);
/* The count of live objects, for the leak check. */
void sag_live_object_added(void);
void sag_live_object_removed(void);
/* Weak references: they keep the memory of an object, not the object, alive. */
void sag_object_weak_release(sag_object *object);
/* Makes `*slot` refer weakly to `object` (or NULL), dropping its previous weak reference. */
void sag_object_weak_set(sag_object **slot, sag_object *object);
/* A new strong reference to `object` while it is alive, or NULL. */
sag_object *sag_object_upgrade(sag_object *object);

/* ---- Interface values (docs/spec/05-interfaces-generics.md) ------------------------------ */

/* The entries of an interface for one type: thunks calling its methods, default methods and
 * field getters and setters, and the itables of the interface's parents for the same type. */
typedef struct sag_itable {
  const struct sag_itable *const *parents;
  const sag_method *methods;
  /* Writes the debug form of the object's value, of the itable's type, or NULL when the program
   * writes no interface value with `{:?}` (docs/adr/0101-the-rest-of-s2.md, Q712). */
  void (*debug)(sag_sb *sb, sag_object *object, int32_t indent, bool pretty);
} sag_itable;

/* A value of an interface type: a reference to an object (an instance, or a box holding a
 * struct or enum) with its itable. */
typedef struct sag_dyn {
  sag_object *object;
  const sag_itable *itable;
} sag_dyn;

static inline void sag_dyn_retain(sag_dyn value) {
  sag_object_retain(value.object);
}
static inline void sag_dyn_release(sag_dyn value) {
  sag_object_release(value.object);
}

/* ---- Function values (docs/spec/08-closures.md) ----------------------------------------- */

/* A function or closure: the function, called with `env` first, and its environment (an ARC
 * object holding the captures), or NULL. */
typedef struct sag_fnval {
  sag_method fn;
  sag_object *env;
} sag_fnval;

static inline void sag_fnval_retain(sag_fnval value) {
  sag_object_retain(value.env);
}
static inline void sag_fnval_release(sag_fnval value) {
  sag_object_release(value.env);
}

/* ---- FFI (docs/spec/10-ffi.md) ----------------------------------------------------------- */

/* C's `char`, the type `std::ffi::c_char` stands for. */
#if CHAR_MIN < 0
typedef int8_t sag_c_char;
#else
typedef uint8_t sag_c_char;
#endif

/* A NUL-terminated copy of a string (`CString`), reference counted. */
typedef struct sag_cstring_obj *sag_cstring;

/* Copies `text` into `*out` and returns true, or returns false with Rust's message in `*error`
 * when the text contains a NUL byte. Both outputs are always written (NULL or ""). */
bool sag_cstring_new(sag_string text, sag_cstring *out, sag_string *error);
void sag_cstring_retain(sag_cstring c);
void sag_cstring_release(sag_cstring c);
const sag_c_char *sag_cstring_ptr(sag_cstring c);
/* Copies a NUL-terminated C string, replacing invalid UTF-8 with U+FFFD; panics on NULL. */
sag_string sag_string_from_c_at(const sag_c_char *p, const char *file, int line);
_Noreturn void sag_null_pointer_at(const char *file, int line);

static inline const uint8_t *sag_string_ptr(sag_string s) {
  return s.ptr;
}

/* Raw pointer operations; offsets and dereferences only happen inside `unsafe`. A null pointer
 * is checked before every dereference. */
#define SAG_PTR_IS_NULL(p) ((p) == NULL)
#define SAG_PTR_ADD(p, n) ((p) + (n))
#define SAG_ARRAY_PTR(a) ((a).data)
#define SAG_ARRAY_MUT_PTR(a) ((a).data)
/* The first element of a list, until its length changes (docs/adr/0078-ffi-without-c-shims.md). */
#define SAG_LIST_PTR(list) ((void *)((sag_list *)(list))->data)
#define SAG_CHECK_PTR(p, file, line) ((p) != NULL ? (p) : (sag_null_pointer_at(file, line), (p)))

/* ---- Arrays ------------------------------------------------------------------------------ */

_Noreturn void sag_index_out_of_bounds(size_t index, size_t len, const char *file, int line);

/* Returns `index` if it is below `len`; panics otherwise, in every build mode. */
static inline size_t sag_index_at(size_t index, size_t len, const char *file, int line) {
  if (index >= len) {
    sag_index_out_of_bounds(index, len, file, line);
  }
  return index;
}

/* ---- Integer arithmetic -----------------------------------------------------------------
 * Results are computed modulo 2^64 through uint64_t, so they never overflow in C; converting
 * back to a signed type keeps the low bits (two's complement on every supported target). The
 * checks only decide whether debug builds panic. */

static inline void sag_overflow(const char *message, const char *file, int line) {
#ifdef SAG_RELEASE
  (void)message;
  (void)file;
  (void)line;
#else
  sag_panic_at(message, file, line);
#endif
}

#define SAG_DIVISION_BY_ZERO(b, file, line, message) \
  if ((b) == 0) {                                     \
    sag_panic_at(message, file, line);                \
  }

#define SAG_SIGNED_OPS(NAME, T, MIN, MAX)                                                                 \
  static inline T sag_add_##NAME##_at(T a, T b, const char *file, int line) {                           \
    if ((b > 0 && a > (T)(MAX - b)) || (b < 0 && a < (T)(MIN - b))) {                                    \
      sag_overflow("attempt to add with overflow", file, line);                                         \
    }                                                                                                   \
    return (T)((uint64_t)a + (uint64_t)b);                                                              \
  }                                                                                                     \
  static inline T sag_sub_##NAME##_at(T a, T b, const char *file, int line) {                           \
    if ((b < 0 && a > (T)(MAX + b)) || (b > 0 && a < (T)(MIN + b))) {                                    \
      sag_overflow("attempt to subtract with overflow", file, line);                                    \
    }                                                                                                   \
    return (T)((uint64_t)a - (uint64_t)b);                                                              \
  }                                                                                                     \
  static inline T sag_mul_##NAME##_at(T a, T b, const char *file, int line) {                           \
    bool overflow = false;                                                                              \
    if (a > 0) {                                                                                        \
      overflow = b > 0 ? a > (T)(MAX / b) : b < (T)(MIN / a);                                           \
    } else if (a < 0) {                                                                                 \
      overflow = b > 0 ? a < (T)(MIN / b) : (b != 0 && b < (T)(MAX / a));                               \
    }                                                                                                   \
    if (overflow) {                                                                                     \
      sag_overflow("attempt to multiply with overflow", file, line);                                    \
    }                                                                                                   \
    return (T)((uint64_t)a * (uint64_t)b);                                                              \
  }                                                                                                     \
  static inline T sag_div_##NAME##_at(T a, T b, const char *file, int line) {                           \
    SAG_DIVISION_BY_ZERO(b, file, line, "attempt to divide by zero")                                    \
    if (a == MIN && b == -1) {                                                                          \
      sag_overflow("attempt to divide with overflow", file, line);                                      \
      return MIN;                                                                                       \
    }                                                                                                   \
    return (T)(a / b);                                                                                  \
  }                                                                                                     \
  static inline T sag_rem_##NAME##_at(T a, T b, const char *file, int line) {                           \
    SAG_DIVISION_BY_ZERO(b, file, line, "attempt to calculate the remainder with a divisor of zero")    \
    if (a == MIN && b == -1) {                                                                          \
      sag_overflow("attempt to calculate the remainder with overflow", file, line);                     \
      return 0;                                                                                         \
    }                                                                                                   \
    return (T)(a % b);                                                                                  \
  }                                                                                                     \
  static inline T sag_neg_##NAME##_at(T a, const char *file, int line) {                                \
    if (a == MIN) {                                                                                     \
      sag_overflow("attempt to negate with overflow", file, line);                                      \
      return MIN;                                                                                       \
    }                                                                                                   \
    return (T)(-a);                                                                                     \
  }

#define SAG_UNSIGNED_OPS(NAME, T, MAX)                                                                    \
  static inline T sag_add_##NAME##_at(T a, T b, const char *file, int line) {                           \
    if (a > (T)(MAX - b)) {                                                                             \
      sag_overflow("attempt to add with overflow", file, line);                                         \
    }                                                                                                   \
    return (T)((uint64_t)a + (uint64_t)b);                                                              \
  }                                                                                                     \
  static inline T sag_sub_##NAME##_at(T a, T b, const char *file, int line) {                           \
    if (a < b) {                                                                                        \
      sag_overflow("attempt to subtract with overflow", file, line);                                    \
    }                                                                                                   \
    return (T)((uint64_t)a - (uint64_t)b);                                                              \
  }                                                                                                     \
  static inline T sag_mul_##NAME##_at(T a, T b, const char *file, int line) {                           \
    if (b != 0 && a > (T)(MAX / b)) {                                                                   \
      sag_overflow("attempt to multiply with overflow", file, line);                                    \
    }                                                                                                   \
    return (T)((uint64_t)a * (uint64_t)b);                                                              \
  }                                                                                                     \
  static inline T sag_div_##NAME##_at(T a, T b, const char *file, int line) {                           \
    SAG_DIVISION_BY_ZERO(b, file, line, "attempt to divide by zero")                                    \
    return (T)(a / b);                                                                                  \
  }                                                                                                     \
  static inline T sag_rem_##NAME##_at(T a, T b, const char *file, int line) {                           \
    SAG_DIVISION_BY_ZERO(b, file, line, "attempt to calculate the remainder with a divisor of zero")    \
    return (T)(a % b);                                                                                  \
  }

SAG_SIGNED_OPS(i8, int8_t, INT8_MIN, INT8_MAX)
SAG_SIGNED_OPS(i16, int16_t, INT16_MIN, INT16_MAX)
SAG_SIGNED_OPS(i32, int32_t, INT32_MIN, INT32_MAX)
SAG_SIGNED_OPS(i64, int64_t, INT64_MIN, INT64_MAX)
SAG_SIGNED_OPS(isize, intptr_t, INTPTR_MIN, INTPTR_MAX)
SAG_UNSIGNED_OPS(u8, uint8_t, UINT8_MAX)
SAG_UNSIGNED_OPS(u16, uint16_t, UINT16_MAX)
SAG_UNSIGNED_OPS(u32, uint32_t, UINT32_MAX)
SAG_UNSIGNED_OPS(u64, uint64_t, UINT64_MAX)
SAG_UNSIGNED_OPS(usize, size_t, SIZE_MAX)

/* Shifts (docs/adr/0088-bitwise-operators-and-integer-methods.md, Q577): an amount of the width
 * or more panics in debug builds and is reduced modulo the width in release ones. They compute
 * through `uint64_t`, so a negative number shifted left, or a bit shifted into the sign, is never
 * undefined behavior; `>>` of a negative number flips it twice, so its sign bits come in. */
#define SAG_SIGNED_SHIFTS(NAME, T, UT)                                                                      static inline T sag_shl_##NAME##_at(T a, uint64_t n, const char *file, int line) {                        if (n >= sizeof(T) * 8u) {                                                                                sag_overflow("attempt to shift left with overflow", file, line);                                        n %= sizeof(T) * 8u;                                                                                  }                                                                                                       return (T)(UT)((uint64_t)(UT)a << n);                                                                 }                                                                                                       static inline T sag_shr_##NAME##_at(T a, uint64_t n, const char *file, int line) {                        if (n >= sizeof(T) * 8u) {                                                                                sag_overflow("attempt to shift right with overflow", file, line);                                       n %= sizeof(T) * 8u;                                                                                  }                                                                                                       if (a < 0) {                                                                                              return (T)~(T)((T)~a >> n);                                                                           }                                                                                                       return (T)(a >> n);                                                                                   }

#define SAG_UNSIGNED_SHIFTS(NAME, T)                                                                        static inline T sag_shl_##NAME##_at(T a, uint64_t n, const char *file, int line) {                        if (n >= sizeof(T) * 8u) {                                                                                sag_overflow("attempt to shift left with overflow", file, line);                                        n %= sizeof(T) * 8u;                                                                                  }                                                                                                       return (T)((uint64_t)a << n);                                                                         }                                                                                                       static inline T sag_shr_##NAME##_at(T a, uint64_t n, const char *file, int line) {                        if (n >= sizeof(T) * 8u) {                                                                                sag_overflow("attempt to shift right with overflow", file, line);                                       n %= sizeof(T) * 8u;                                                                                  }                                                                                                       return (T)((uint64_t)a >> n);                                                                         }

SAG_SIGNED_SHIFTS(i8, int8_t, uint8_t)
SAG_SIGNED_SHIFTS(i16, int16_t, uint16_t)
SAG_SIGNED_SHIFTS(i32, int32_t, uint32_t)
SAG_SIGNED_SHIFTS(i64, int64_t, uint64_t)
SAG_SIGNED_SHIFTS(isize, intptr_t, uintptr_t)
SAG_UNSIGNED_SHIFTS(u8, uint8_t)
SAG_UNSIGNED_SHIFTS(u16, uint16_t)
SAG_UNSIGNED_SHIFTS(u32, uint32_t)
SAG_UNSIGNED_SHIFTS(u64, uint64_t)
SAG_UNSIGNED_SHIFTS(usize, size_t)

/* ---- Integer methods that never panic, and bits ------------------------------------------
 * `wrapping_*`, `checked_*`, `saturating_*`, the counts of bits, rotations and byte swaps
 * (docs/adr/0088-bitwise-operators-and-integer-methods.md, Q580). As above, values are computed
 * through `uint64_t` and the unsigned type `UT` of the same width; a `checked_*` function writes
 * its result to `*out` and returns whether there is one. */

#define SAG_INT_BITS(NAME, T, UT)                                                                         \
  static inline T sag_wrapping_add_##NAME(T a, T b) {                                                   \
    return (T)(UT)((uint64_t)a + (uint64_t)b);                                                          \
  }                                                                                                     \
  static inline T sag_wrapping_sub_##NAME(T a, T b) {                                                   \
    return (T)(UT)((uint64_t)a - (uint64_t)b);                                                          \
  }                                                                                                     \
  static inline T sag_wrapping_mul_##NAME(T a, T b) {                                                   \
    return (T)(UT)((uint64_t)a * (uint64_t)b);                                                          \
  }                                                                                                     \
  static inline T sag_wrapping_shl_##NAME(T a, uint32_t n) {                                            \
    return (T)(UT)((uint64_t)(UT)a << (n % (sizeof(T) * 8u)));                                          \
  }                                                                                                     \
  static inline bool sag_checked_shl_##NAME(T a, uint32_t n, T *out) {                                  \
    if (n >= sizeof(T) * 8u) {                                                                          \
      return false;                                                                                     \
    }                                                                                                   \
    *out = (T)(UT)((uint64_t)(UT)a << n);                                                               \
    return true;                                                                                        \
  }                                                                                                     \
  static inline uint32_t sag_count_ones_##NAME(T a) {                                                   \
    uint64_t x = (UT)a;                                                                                 \
    uint32_t count = 0;                                                                                 \
    while (x != 0) {                                                                                    \
      count += (uint32_t)(x & 1u);                                                                      \
      x >>= 1;                                                                                          \
    }                                                                                                   \
    return count;                                                                                       \
  }                                                                                                     \
  static inline uint32_t sag_count_zeros_##NAME(T a) {                                                  \
    return (uint32_t)(sizeof(T) * 8u) - sag_count_ones_##NAME(a);                                       \
  }                                                                                                     \
  static inline uint32_t sag_leading_zeros_##NAME(T a) {                                                \
    uint64_t x = (UT)a;                                                                                 \
    uint32_t count = 0;                                                                                 \
    for (uint32_t bit = (uint32_t)(sizeof(T) * 8u); bit > 0 && ((x >> (bit - 1)) & 1u) == 0; bit--) {   \
      count++;                                                                                          \
    }                                                                                                   \
    return count;                                                                                       \
  }                                                                                                     \
  static inline uint32_t sag_trailing_zeros_##NAME(T a) {                                               \
    uint64_t x = (UT)a;                                                                                 \
    uint32_t count = 0;                                                                                 \
    if (x == 0) {                                                                                       \
      return (uint32_t)(sizeof(T) * 8u);                                                                \
    }                                                                                                   \
    while ((x & 1u) == 0) {                                                                             \
      x >>= 1;                                                                                          \
      count++;                                                                                          \
    }                                                                                                   \
    return count;                                                                                       \
  }                                                                                                     \
  static inline T sag_rotate_left_##NAME(T a, uint32_t n) {                                             \
    uint32_t bits = (uint32_t)(sizeof(T) * 8u);                                                         \
    uint64_t x = (UT)a;                                                                                 \
    n %= bits;                                                                                          \
    if (n == 0) {                                                                                       \
      return a;                                                                                         \
    }                                                                                                   \
    return (T)(UT)((x << n) | (x >> (bits - n)));                                                       \
  }                                                                                                     \
  static inline T sag_rotate_right_##NAME(T a, uint32_t n) {                                            \
    uint32_t bits = (uint32_t)(sizeof(T) * 8u);                                                         \
    uint64_t x = (UT)a;                                                                                 \
    n %= bits;                                                                                          \
    if (n == 0) {                                                                                       \
      return a;                                                                                         \
    }                                                                                                   \
    return (T)(UT)((x >> n) | (x << (bits - n)));                                                       \
  }                                                                                                     \
  static inline T sag_swap_bytes_##NAME(T a) {                                                          \
    uint64_t x = (UT)a;                                                                                 \
    uint64_t swapped = 0;                                                                               \
    for (size_t byte = 0; byte < sizeof(T); byte++) {                                                   \
      swapped = (swapped << 8) | (x & 0xFFu);                                                           \
      x >>= 8;                                                                                          \
    }                                                                                                   \
    return (T)(UT)swapped;                                                                              \
  }

#define SAG_SIGNED_EXTRAS(NAME, T, UT, MIN, MAX)                                                          \
  SAG_INT_BITS(NAME, T, UT)                                                                             \
  static inline bool sag_add_overflows_##NAME(T a, T b) {                                               \
    return (b > 0 && a > (T)(MAX - b)) || (b < 0 && a < (T)(MIN - b));                                   \
  }                                                                                                     \
  static inline bool sag_sub_overflows_##NAME(T a, T b) {                                               \
    return (b < 0 && a > (T)(MAX + b)) || (b > 0 && a < (T)(MIN + b));                                   \
  }                                                                                                     \
  static inline bool sag_mul_overflows_##NAME(T a, T b) {                                               \
    if (a > 0) {                                                                                        \
      return b > 0 ? a > (T)(MAX / b) : b < (T)(MIN / a);                                               \
    }                                                                                                   \
    if (a < 0) {                                                                                        \
      return b > 0 ? a < (T)(MIN / b) : (b != 0 && b < (T)(MAX / a));                                   \
    }                                                                                                   \
    return false;                                                                                       \
  }                                                                                                     \
  static inline T sag_wrapping_neg_##NAME(T a) {                                                        \
    return (T)(UT)(UINT64_C(0) - (uint64_t)a);                                                          \
  }                                                                                                     \
  static inline T sag_wrapping_shr_##NAME(T a, uint32_t n) {                                            \
    n %= (uint32_t)(sizeof(T) * 8u);                                                                    \
    return a < 0 ? (T)~(T)((T)~a >> n) : (T)(a >> n);                                                   \
  }                                                                                                     \
  static inline bool sag_checked_add_##NAME(T a, T b, T *out) {                                         \
    if (sag_add_overflows_##NAME(a, b)) {                                                               \
      return false;                                                                                     \
    }                                                                                                   \
    *out = sag_wrapping_add_##NAME(a, b);                                                               \
    return true;                                                                                        \
  }                                                                                                     \
  static inline bool sag_checked_sub_##NAME(T a, T b, T *out) {                                         \
    if (sag_sub_overflows_##NAME(a, b)) {                                                               \
      return false;                                                                                     \
    }                                                                                                   \
    *out = sag_wrapping_sub_##NAME(a, b);                                                               \
    return true;                                                                                        \
  }                                                                                                     \
  static inline bool sag_checked_mul_##NAME(T a, T b, T *out) {                                         \
    if (sag_mul_overflows_##NAME(a, b)) {                                                               \
      return false;                                                                                     \
    }                                                                                                   \
    *out = sag_wrapping_mul_##NAME(a, b);                                                               \
    return true;                                                                                        \
  }                                                                                                     \
  static inline bool sag_checked_div_##NAME(T a, T b, T *out) {                                         \
    if (b == 0 || (a == MIN && b == -1)) {                                                              \
      return false;                                                                                     \
    }                                                                                                   \
    *out = (T)(a / b);                                                                                  \
    return true;                                                                                        \
  }                                                                                                     \
  static inline bool sag_checked_rem_##NAME(T a, T b, T *out) {                                         \
    if (b == 0 || (a == MIN && b == -1)) {                                                              \
      return false;                                                                                     \
    }                                                                                                   \
    *out = (T)(a % b);                                                                                  \
    return true;                                                                                        \
  }                                                                                                     \
  static inline bool sag_checked_neg_##NAME(T a, T *out) {                                              \
    if (a == MIN) {                                                                                     \
      return false;                                                                                     \
    }                                                                                                   \
    *out = (T)(-a);                                                                                     \
    return true;                                                                                        \
  }                                                                                                     \
  static inline bool sag_checked_shr_##NAME(T a, uint32_t n, T *out) {                                  \
    if (n >= sizeof(T) * 8u) {                                                                          \
      return false;                                                                                     \
    }                                                                                                   \
    *out = sag_wrapping_shr_##NAME(a, n);                                                               \
    return true;                                                                                        \
  }                                                                                                     \
  static inline T sag_saturating_add_##NAME(T a, T b) {                                                 \
    if (sag_add_overflows_##NAME(a, b)) {                                                               \
      return b > 0 ? MAX : MIN;                                                                         \
    }                                                                                                   \
    return sag_wrapping_add_##NAME(a, b);                                                               \
  }                                                                                                     \
  static inline T sag_saturating_sub_##NAME(T a, T b) {                                                 \
    if (sag_sub_overflows_##NAME(a, b)) {                                                               \
      return b < 0 ? MAX : MIN;                                                                         \
    }                                                                                                   \
    return sag_wrapping_sub_##NAME(a, b);                                                               \
  }                                                                                                     \
  static inline T sag_saturating_mul_##NAME(T a, T b) {                                                 \
    if (sag_mul_overflows_##NAME(a, b)) {                                                               \
      return (a < 0) != (b < 0) ? MIN : MAX;                                                            \
    }                                                                                                   \
    return sag_wrapping_mul_##NAME(a, b);                                                               \
  }

#define SAG_UNSIGNED_EXTRAS(NAME, T, MAX)                                                                 \
  SAG_INT_BITS(NAME, T, T)                                                                              \
  static inline T sag_wrapping_shr_##NAME(T a, uint32_t n) {                                            \
    return (T)((uint64_t)a >> (n % (sizeof(T) * 8u)));                                                  \
  }                                                                                                     \
  static inline bool sag_checked_add_##NAME(T a, T b, T *out) {                                         \
    if (a > (T)(MAX - b)) {                                                                             \
      return false;                                                                                     \
    }                                                                                                   \
    *out = (T)(a + b);                                                                                  \
    return true;                                                                                        \
  }                                                                                                     \
  static inline bool sag_checked_sub_##NAME(T a, T b, T *out) {                                         \
    if (a < b) {                                                                                        \
      return false;                                                                                     \
    }                                                                                                   \
    *out = (T)(a - b);                                                                                  \
    return true;                                                                                        \
  }                                                                                                     \
  static inline bool sag_checked_mul_##NAME(T a, T b, T *out) {                                         \
    if (b != 0 && a > (T)(MAX / b)) {                                                                   \
      return false;                                                                                     \
    }                                                                                                   \
    *out = sag_wrapping_mul_##NAME(a, b);                                                               \
    return true;                                                                                        \
  }                                                                                                     \
  static inline bool sag_checked_div_##NAME(T a, T b, T *out) {                                         \
    if (b == 0) {                                                                                       \
      return false;                                                                                     \
    }                                                                                                   \
    *out = (T)(a / b);                                                                                  \
    return true;                                                                                        \
  }                                                                                                     \
  static inline bool sag_checked_rem_##NAME(T a, T b, T *out) {                                         \
    if (b == 0) {                                                                                       \
      return false;                                                                                     \
    }                                                                                                   \
    *out = (T)(a % b);                                                                                  \
    return true;                                                                                        \
  }                                                                                                     \
  static inline bool sag_checked_shr_##NAME(T a, uint32_t n, T *out) {                                  \
    if (n >= sizeof(T) * 8u) {                                                                          \
      return false;                                                                                     \
    }                                                                                                   \
    *out = (T)((uint64_t)a >> n);                                                                       \
    return true;                                                                                        \
  }                                                                                                     \
  static inline T sag_saturating_add_##NAME(T a, T b) {                                                 \
    return a > (T)(MAX - b) ? MAX : (T)(a + b);                                                         \
  }                                                                                                     \
  static inline T sag_saturating_sub_##NAME(T a, T b) {                                                 \
    return a < b ? (T)0 : (T)(a - b);                                                                   \
  }                                                                                                     \
  static inline T sag_saturating_mul_##NAME(T a, T b) {                                                 \
    return b != 0 && a > (T)(MAX / b) ? MAX : sag_wrapping_mul_##NAME(a, b);                            \
  }                                                                                                     \
  static inline bool sag_is_power_of_two_##NAME(T a) {                                                  \
    return a != 0 && (a & (T)(a - 1u)) == 0;                                                            \
  }

SAG_SIGNED_EXTRAS(i8, int8_t, uint8_t, INT8_MIN, INT8_MAX)
SAG_SIGNED_EXTRAS(i16, int16_t, uint16_t, INT16_MIN, INT16_MAX)
SAG_SIGNED_EXTRAS(i32, int32_t, uint32_t, INT32_MIN, INT32_MAX)
SAG_SIGNED_EXTRAS(i64, int64_t, uint64_t, INT64_MIN, INT64_MAX)
SAG_SIGNED_EXTRAS(isize, intptr_t, uintptr_t, INTPTR_MIN, INTPTR_MAX)
SAG_UNSIGNED_EXTRAS(u8, uint8_t, UINT8_MAX)
SAG_UNSIGNED_EXTRAS(u16, uint16_t, UINT16_MAX)
SAG_UNSIGNED_EXTRAS(u32, uint32_t, UINT32_MAX)
SAG_UNSIGNED_EXTRAS(u64, uint64_t, UINT64_MAX)
SAG_UNSIGNED_EXTRAS(usize, size_t, SIZE_MAX)

/* ---- Methods of numbers (docs/adr/0076-std-math-and-methods-of-numbers.md) ---------------
 * `pow` multiplies through the checked helpers above, so it panics (debug) or wraps (release)
 * as `*` does. It squares the base only while bits of the exponent remain: a square that
 * overflows then means that the result overflows too. */

#define SAG_INT_METHODS(NAME, T)                                                                          \
  static inline T sag_min_##NAME(T a, T b) {                                                              \
    return a < b ? a : b;                                                                                 \
  }                                                                                                       \
  static inline T sag_max_##NAME(T a, T b) {                                                              \
    return a > b ? a : b;                                                                                 \
  }                                                                                                       \
  static inline T sag_clamp_##NAME##_at(T x, T lo, T hi, const char *file, int line) {                    \
    if (lo > hi) {                                                                                        \
      sag_panic_at("`clamp` needs min <= max", file, line);                                               \
    }                                                                                                     \
    return x < lo ? lo : (x > hi ? hi : x);                                                               \
  }                                                                                                       \
  static inline T sag_pow_##NAME##_at(T base, uint32_t exp, const char *file, int line) {                 \
    T result = (T)1;                                                                                      \
    while (exp > 0) {                                                                                     \
      if ((exp & 1u) != 0) {                                                                              \
        result = sag_mul_##NAME##_at(result, base, file, line);                                           \
      }                                                                                                   \
      exp >>= 1;                                                                                          \
      if (exp > 0) {                                                                                      \
        base = sag_mul_##NAME##_at(base, base, file, line);                                               \
      }                                                                                                   \
    }                                                                                                     \
    return result;                                                                                        \
  }

#define SAG_SIGNED_METHODS(NAME, T)                                                                       \
  SAG_INT_METHODS(NAME, T)                                                                                \
  static inline T sag_abs_##NAME##_at(T a, const char *file, int line) {                                  \
    return a < 0 ? sag_neg_##NAME##_at(a, file, line) : a;                                                \
  }                                                                                                       \
  static inline T sag_signum_##NAME(T a) {                                                                \
    return (T)((a > 0) - (a < 0));                                                                        \
  }

SAG_SIGNED_METHODS(i8, int8_t)
SAG_SIGNED_METHODS(i16, int16_t)
SAG_SIGNED_METHODS(i32, int32_t)
SAG_SIGNED_METHODS(i64, int64_t)
SAG_SIGNED_METHODS(isize, intptr_t)
SAG_INT_METHODS(u8, uint8_t)
SAG_INT_METHODS(u16, uint16_t)
SAG_INT_METHODS(u32, uint32_t)
SAG_INT_METHODS(u64, uint64_t)
SAG_INT_METHODS(usize, size_t)

/* F is the suffix of the <math.h> functions of T: `f` for float, nothing for double. `min` and
 * `max` ignore a NaN (fmin, fmax); `round` rounds halves away from zero; `powi` computes in double,
 * where every `i32` exponent is exact; `mul_add` rounds once (fma); the receiver of `atan2` is `y`. */
#define SAG_FLOAT_METHODS(NAME, T, F)                                                                     \
  static inline T sag_##NAME##_abs(T x) {                                                                 \
    return fabs##F(x);                                                                                    \
  }                                                                                                       \
  static inline T sag_##NAME##_signum(T x) {                                                              \
    return isnan(x) ? x : copysign##F((T)1, x);                                                           \
  }                                                                                                       \
  static inline T sag_##NAME##_copysign(T x, T sign) {                                                    \
    return copysign##F(x, sign);                                                                          \
  }                                                                                                       \
  static inline T sag_##NAME##_min(T a, T b) {                                                            \
    return fmin##F(a, b);                                                                                 \
  }                                                                                                       \
  static inline T sag_##NAME##_max(T a, T b) {                                                            \
    return fmax##F(a, b);                                                                                 \
  }                                                                                                       \
  static inline T sag_##NAME##_clamp_at(T x, T lo, T hi, const char *file, int line) {                    \
    if (!(lo <= hi)) {                                                                                    \
      sag_panic_at("`clamp` needs min <= max, and neither of them NaN", file, line);                      \
    }                                                                                                     \
    return x < lo ? lo : (x > hi ? hi : x);                                                               \
  }                                                                                                       \
  static inline T sag_##NAME##_lerp(T a, T b, T t) {                                                      \
    return ((T)1 - t) * a + t * b;                                                                        \
  }                                                                                                       \
  static inline T sag_##NAME##_floor(T x) {                                                               \
    return floor##F(x);                                                                                   \
  }                                                                                                       \
  static inline T sag_##NAME##_ceil(T x) {                                                                \
    return ceil##F(x);                                                                                    \
  }                                                                                                       \
  static inline T sag_##NAME##_round(T x) {                                                               \
    return round##F(x);                                                                                   \
  }                                                                                                       \
  static inline T sag_##NAME##_trunc(T x) {                                                               \
    return trunc##F(x);                                                                                   \
  }                                                                                                       \
  static inline T sag_##NAME##_fract(T x) {                                                               \
    return x - trunc##F(x);                                                                               \
  }                                                                                                       \
  static inline bool sag_##NAME##_is_nan(T x) {                                                           \
    return isnan(x) != 0;                                                                                 \
  }                                                                                                       \
  static inline bool sag_##NAME##_is_infinite(T x) {                                                      \
    return isinf(x) != 0;                                                                                 \
  }                                                                                                       \
  static inline bool sag_##NAME##_is_finite(T x) {                                                        \
    return isfinite(x) != 0;                                                                              \
  }                                                                                                       \
  static inline T sag_##NAME##_sqrt(T x) {                                                                \
    return sqrt##F(x);                                                                                    \
  }                                                                                                       \
  static inline T sag_##NAME##_cbrt(T x) {                                                                \
    return cbrt##F(x);                                                                                    \
  }                                                                                                       \
  static inline T sag_##NAME##_powi(T x, int32_t n) {                                                     \
    return (T)pow((double)x, (double)n);                                                                  \
  }                                                                                                       \
  static inline T sag_##NAME##_powf(T x, T y) {                                                           \
    return pow##F(x, y);                                                                                  \
  }                                                                                                       \
  static inline T sag_##NAME##_exp(T x) {                                                                 \
    return exp##F(x);                                                                                     \
  }                                                                                                       \
  static inline T sag_##NAME##_exp2(T x) {                                                                \
    return exp2##F(x);                                                                                    \
  }                                                                                                       \
  static inline T sag_##NAME##_ln(T x) {                                                                  \
    return log##F(x);                                                                                     \
  }                                                                                                       \
  static inline T sag_##NAME##_log2(T x) {                                                                \
    return log2##F(x);                                                                                    \
  }                                                                                                       \
  static inline T sag_##NAME##_log10(T x) {                                                               \
    return log10##F(x);                                                                                   \
  }                                                                                                       \
  static inline T sag_##NAME##_log(T x, T base) {                                                         \
    return log##F(x) / log##F(base);                                                                      \
  }                                                                                                       \
  static inline T sag_##NAME##_hypot(T x, T y) {                                                          \
    return hypot##F(x, y);                                                                                \
  }                                                                                                       \
  static inline T sag_##NAME##_mul_add(T x, T a, T b) {                                                   \
    return fma##F(x, a, b);                                                                               \
  }                                                                                                       \
  static inline T sag_##NAME##_sin(T x) {                                                                 \
    return sin##F(x);                                                                                     \
  }                                                                                                       \
  static inline T sag_##NAME##_cos(T x) {                                                                 \
    return cos##F(x);                                                                                     \
  }                                                                                                       \
  static inline T sag_##NAME##_tan(T x) {                                                                 \
    return tan##F(x);                                                                                     \
  }                                                                                                       \
  static inline T sag_##NAME##_asin(T x) {                                                                \
    return asin##F(x);                                                                                    \
  }                                                                                                       \
  static inline T sag_##NAME##_acos(T x) {                                                                \
    return acos##F(x);                                                                                    \
  }                                                                                                       \
  static inline T sag_##NAME##_atan(T x) {                                                                \
    return atan##F(x);                                                                                    \
  }                                                                                                       \
  static inline T sag_##NAME##_sinh(T x) {                                                                \
    return sinh##F(x);                                                                                    \
  }                                                                                                       \
  static inline T sag_##NAME##_cosh(T x) {                                                                \
    return cosh##F(x);                                                                                    \
  }                                                                                                       \
  static inline T sag_##NAME##_tanh(T x) {                                                                \
    return tanh##F(x);                                                                                    \
  }                                                                                                       \
  static inline T sag_##NAME##_atan2(T y, T x) {                                                          \
    return atan2##F(y, x);                                                                                \
  }

SAG_FLOAT_METHODS(f32, float, f)
SAG_FLOAT_METHODS(f64, double, )

/* Degrees and radians multiply by a constant, as Rust does (docs/adr/0080-std-math-trigonometry.md,
 * Q503): for f32, the float nearest to 180/pi, and (float)pi / 180. */
static inline float sag_f32_to_degrees(float x) {
  return x * 57.2957795130823208767981548141051703f;
}

static inline float sag_f32_to_radians(float x) {
  return x * (3.14159265358979323846264338327950288f / 180.0f);
}

static inline double sag_f64_to_degrees(double x) {
  return x * (180.0 / 3.14159265358979323846264338327950288);
}

static inline double sag_f64_to_radians(double x) {
  return x * (3.14159265358979323846264338327950288 / 180.0);
}

/* ---- Conversions (`as`) -----------------------------------------------------------------
 * Float to integer saturates and maps NaN to 0; LIMIT is 2^(bits-1) for signed types and 2^bits
 * for unsigned ones, both exact in a double. */

#define SAG_F2I_SIGNED(NAME, T, MIN, MAX, LIMIT) \
  static inline T sag_f2i_##NAME(double x) {     \
    if (x != x) {                                \
      return 0;                                  \
    }                                            \
    if (x <= -(LIMIT)) {                         \
      return MIN;                                \
    }                                            \
    if (x >= (LIMIT)) {                          \
      return MAX;                                \
    }                                            \
    return (T)x;                                 \
  }

#define SAG_F2I_UNSIGNED(NAME, T, MAX, LIMIT) \
  static inline T sag_f2i_##NAME(double x) {  \
    if (x != x || x <= -1.0) {                \
      return 0;                               \
    }                                         \
    if (x >= (LIMIT)) {                       \
      return MAX;                             \
    }                                         \
    return (T)x;                              \
  }

SAG_F2I_SIGNED(i8, int8_t, INT8_MIN, INT8_MAX, 128.0)
SAG_F2I_SIGNED(i16, int16_t, INT16_MIN, INT16_MAX, 32768.0)
SAG_F2I_SIGNED(i32, int32_t, INT32_MIN, INT32_MAX, 2147483648.0)
SAG_F2I_SIGNED(i64, int64_t, INT64_MIN, INT64_MAX, 9223372036854775808.0)
SAG_F2I_SIGNED(isize, intptr_t, INTPTR_MIN, INTPTR_MAX, 9223372036854775808.0)
SAG_F2I_UNSIGNED(u8, uint8_t, UINT8_MAX, 256.0)
SAG_F2I_UNSIGNED(u16, uint16_t, UINT16_MAX, 65536.0)
SAG_F2I_UNSIGNED(u32, uint32_t, UINT32_MAX, 4294967296.0)
SAG_F2I_UNSIGNED(u64, uint64_t, UINT64_MAX, 18446744073709551616.0)
SAG_F2I_UNSIGNED(usize, size_t, SIZE_MAX, 18446744073709551616.0)

/* Rounds to nearest: values beyond FLT_MAX round down to it until halfway to 2^128
 * (2^128 - 2^103), where they become infinity, instead of being undefined behavior. */
static inline float sag_f64_to_f32(double x) {
  const double overflow = 340282356779733661637539395458142568448.0;
  if (x >= overflow) {
    return HUGE_VALF;
  }
  if (x <= -overflow) {
    return -HUGE_VALF;
  }
  if (x > FLT_MAX) {
    return FLT_MAX;
  }
  if (x < -FLT_MAX) {
    return -FLT_MAX;
  }
  return (float)x;
}

/* The division of two constants: MSVC rejects a constant division by zero, which IEEE 754
 * defines as an infinity or NaN (docs/adr/0044-c-toolchains.md). */
static inline float sag_div_f32(float a, float b) {
  return a / b;
}
static inline double sag_div_f64(double a, double b) {
  return a / b;
}

/* ---- Lists (docs/spec/02-types.md#arrays-and-lists) -------------------------------------- */

/* A `List<T>`: an object holding `len` elements of `size` bytes in `data`, which has room for
 * `cap` elements plus one, where `sag_list_remove` leaves the removed element. `release`
 * releases one element, or is NULL when elements hold no references. */
typedef struct sag_list {
  sag_object header;
  size_t len;
  size_t cap;
  size_t size;
  unsigned char *data;
  void (*release)(void *element);
  /* The slices lent from the list: while there are any, its length cannot change
   * (docs/adr/0079-references-and-borrowing.md, Q495). */
  size_t lent;
} sag_list;

/* In `std::core`: releases the elements of a list being destroyed and frees them. */
void sag_list_drop_elements(void *list);
/* The C side of a list's header, so that its drop function has the type C calls it with. */
static inline void sag_list_drop(sag_object *object) {
  sag_list_drop_elements(object);
}
static inline void sag_list_init_header(void *list) {
  sag_object_init(&((sag_list *)list)->header, sag_list_drop, NULL, NULL, false);
}

sag_object *sag_list_new(size_t size, void (*release)(void *element));
/* A list with a copy of `len` elements, whose references the list takes over. */
sag_object *sag_list_from(size_t size, void (*release)(void *element), const void *elements, size_t len);

static inline size_t sag_list_len(sag_object *list) {
  return ((sag_list *)list)->len;
}

/* The element at `index`; panics if it is out of bounds. */
static inline void *sag_list_at(sag_object *list, size_t index, const char *file, int line) {
  sag_list *self = (sag_list *)list;
  return self->data + sag_index_at(index, self->len, file, line) * self->size;
}

/* The same for a list whose elements have `size` bytes, a constant of the generated C: the
 * address costs no multiplication by a field read at run time, so the C compiler can optimize
 * the loops around it. */
static inline void *sag_list_at_sized(sag_object *list, size_t index, size_t size, const char *file, int line) {
  sag_list *self = (sag_list *)list;
  return self->data + sag_index_at(index, self->len, file, line) * size;
}

/* The slot of a new last element, which the caller fills. Inline while the list has room and
 * lends no slice; `sag_list_push_slow` grows it or panics. */
void *sag_list_push_slow(sag_object *list);
static inline void *sag_list_push(sag_object *object) {
  sag_list *list = (sag_list *)object;
  if (list->len < list->cap && list->lent == 0) {
    return list->data + list->len++ * list->size;
  }
  return sag_list_push_slow(object);
}
/* The slot of a new element at `index` (after moving the following ones), which the caller
 * fills; panics if `index` is past the end. */
void *sag_list_insert(sag_object *list, size_t index, const char *file, int line);
/* Removes the last element, which must exist, and returns where it is until the list changes. */
void *sag_list_pop(sag_object *list);
/* Removes the element at `index` and returns where it is until the list changes; panics if it
 * is out of bounds. */
void *sag_list_remove(sag_object *list, size_t index, const char *file, int line);
void sag_list_clear(sag_object *list);
void sag_list_reverse(sag_object *list);
/* `capacity()` and `reserve(additional)` (docs/adr/0093-everyday-methods.md, Q622): room for at
 * least `additional` more elements, which a lent list cannot make, since its elements would move. */
size_t sag_list_capacity(sag_object *list);
void sag_list_reserve_more(sag_object *list, size_t additional);

/* ---- Slices (docs/adr/0079-references-and-borrowing.md, Q494) ----------------------------- */

/* `&[T]` and `&mut [T]`: `len` elements at `data`. A slice of a list holds a reference to the list
 * in `owner` and counts in its `lent`; a slice of an array has no owner. */
typedef struct sag_slice {
  void *data;
  size_t len;
  sag_object *owner;
} sag_slice;

/* The elements `start..end` (`start..=end` with `inclusive`), or all of them with `whole`, of a
 * list, of `len` elements of `size` bytes at `data`, or of another slice; panics if the range is
 * out of bounds. */
sag_slice sag_slice_list(sag_object *list, bool whole, size_t start, size_t end, bool inclusive, const char *file, int line);
sag_slice sag_slice_array(void *data, size_t len, size_t size, bool whole, size_t start, size_t end, bool inclusive, const char *file, int line);
sag_slice sag_slice_sub(sag_slice slice, size_t size, bool whole, size_t start, size_t end, bool inclusive, const char *file, int line);
void sag_slice_retain(sag_slice slice);
void sag_slice_release(sag_slice slice);

static inline size_t sag_slice_len(sag_slice slice) {
  return slice.len;
}

static inline bool sag_slice_is_empty(sag_slice slice) {
  return slice.len == 0;
}

#define SAG_SLICE_PTR(slice) ((slice).data)

/* The element at `index`, of `size` bytes; panics if it is out of bounds. */
static inline void *sag_slice_at(sag_slice slice, size_t index, size_t size, const char *file, int line) {
  size_t checked = sag_index_at(index, slice.len, file, line);
  return (unsigned char *)slice.data + checked * size;
}

/* ---- Hashing and order (docs/spec/05-interfaces-generics.md) ------------------------------ */

/* SplitMix64's finalizer; inline, so the hash of an integer key costs no call (`Map`,
 * docs/adr/0090-benchmarks.md). */
static inline uint64_t sag_hash_u64(uint64_t value) {
  value += UINT64_C(0x9e3779b97f4a7c15);
  value = (value ^ (value >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
  value = (value ^ (value >> 27)) * UINT64_C(0x94d049bb133111eb);
  return value ^ (value >> 31);
}
uint64_t sag_string_hash(sag_string text);
/* -1, 0 or 1 by the IEEE 754 total order: -NaN < -inf < ... < -0 < +0 < ... < inf < NaN. */
int32_t sag_f32_total_compare(float a, float b);
int32_t sag_f64_total_compare(double a, double b);

/* The integer at an offset computed modulo 2^N by `for` loops over ranges with steps; like the
 * arithmetic above, converting to a signed type keeps the low bits. */
#define SAG_FROM_UINTMAX(NAME, T)                         \
  static inline T sag_from_uintmax_##NAME(uintmax_t value) { \
    return (T)value;                                        \
  }

SAG_FROM_UINTMAX(i8, int8_t)
SAG_FROM_UINTMAX(i16, int16_t)
SAG_FROM_UINTMAX(i32, int32_t)
SAG_FROM_UINTMAX(i64, int64_t)
SAG_FROM_UINTMAX(isize, intptr_t)
SAG_FROM_UINTMAX(u8, uint8_t)
SAG_FROM_UINTMAX(u16, uint16_t)
SAG_FROM_UINTMAX(u32, uint32_t)
SAG_FROM_UINTMAX(u64, uint64_t)
SAG_FROM_UINTMAX(usize, size_t)

/* ---- Standard library: std::env, std::process ------------------------------------------- *
 * Declared in Sagitario by the standard library modules (docs/spec/11-standard-library.md).
 * They borrow their string arguments and return new references. */

/* The digits of `|value|` for a format specifier (docs/adr/0089-display-debug-and-format-specifiers.md):
 * with `precision` decimals (all that read back as the same value when it is negative), or in
 * scientific notation as Rust writes it (`1.5e3`, `E` when `upper`); `NaN` and `inf` as they are.
 * `std` adds the sign. */
sag_string sag_float_format(double value, int32_t precision, bool scientific, bool upper, bool is_f32);
/* `std::hint::black_box`: the value at `value` escapes into C that the program's translation unit
 * cannot see, so the C compiler assumes it read and may change it (docs/adr/0090-benchmarks.md). */
void sag_black_box(const void *value);
/* Gives `std::env`, written in Sagitario, what C's `main` received: the arguments on Unix
 * (docs/adr/0085-conditional-compilation-and-std-time.md, Q552). */
void sag_env_init(int argc, const char *const *argv);
/* Flushes output and ends the program without running pending releases. */
_Noreturn void sag_process_exit(int32_t code);
/* Ends the program at once, as C's `abort`. */
_Noreturn void sag_process_abort(void);

/* Nanoseconds of a monotonic clock, and sleeping at least `nanos` nanoseconds: written in
 * Sagitario in `std::time`, which every program compiles, for the timers of the core
 * (docs/adr/0085-conditional-compilation-and-std-time.md, Q552). */
uint64_t sag_time_monotonic(void);
void sag_time_sleep(uint64_t nanos);

/* ---- Threads (compiled with SAG_THREADS) ------------------------------------------------ */

/* What the core does for each thread of `std::thread`, which `std::sys` starts and joins with the
 * system (docs/adr/0087-atomic-storage-and-std-sync.md, Q571): a thread that will run `body`,
 * holding a reference to it; running it, which the thread's entry does; and freeing it once
 * joined. */
void *sag_thread_prepare(sag_fnval body);
void sag_thread_run(void *thread);
void sag_thread_finish(void *thread);
/* Frees a thread the system could not start, which never ran `body`. */
void sag_thread_abandon(void *thread);
/* A thread the core starts itself, for the jobs of `task::spawn_blocking`; panics if the system
 * cannot start one. Joining it also frees it. */
void *sag_core_thread_start(sag_fnval body);
void sag_core_thread_join(void *thread);
/* The threads of `std::thread` and of the core still running: the leak check is only meaningful
 * without them. */
size_t sag_threads_running(void);
/* Calls the function value at `value`, a `sag_fnval` taking no argument, for `std::core`. */
static inline void sag_fnval_call(void *value) {
  sag_fnval *function = (sag_fnval *)value;
  ((void (*)(sag_object *))function->fn)(function->env);
}

/* ---- Tasks (docs/spec/12-async.md) ----------------------------------------------------- */

/* The executor of each thread: the ready functions, which resume tasks, in order; the timers,
 * by deadline and then by order of creation; and the frames of the suspended tasks. */

/* Queues `resume` (retained) to run after the functions already ready. */
void sag_task_schedule(sag_fnval resume);
/* Queues `resume` (retained) to become ready at least `nanos` nanoseconds from now. */
void sag_task_timer(uint64_t nanos, sag_fnval resume);
/* Runs the next ready function, or waits for the next timer and makes the timers due ready.
 * Returns false when there is nothing to run or wait for. */
bool sag_task_step(void);
/* Without waiting: runs the next ready function, or makes ready the timers due at `until` (a time
 * of `sag_time_monotonic`). Returns false when neither is there. */
bool sag_task_poll(uint64_t until);
/* Whether a task of this thread is suspended, or a timer or a `spawn_blocking` job pending. */
bool sag_task_pending(void);
/* Around the code of a task, which `sag_task_inside` reports. */
void sag_task_enter(void);
void sag_task_leave(void);
bool sag_task_inside(void);
/* `frame` is suspended (not retained) until `sag_task_resumed`; `drop` releases the values it
 * owns in its state, if the program ends first. */
void sag_task_suspended(sag_object *frame, void (*drop)(sag_object *));
void sag_task_resumed(sag_object *frame);
/* Releases what the executor of this thread holds, without running it. */
void sag_task_shutdown(void);
/* Runs `body` on a new thread and then, once that thread is joined, `done` on the executor of the
 * calling thread (docs/adr/0073-spawn-blocking.md). Both are retained. Needs SAG_THREADS. */
void sag_task_spawn_blocking(sag_fnval body, sag_fnval done);

/* For `std::core`, which keeps the executor: calling its functions through their C types. */
typedef struct sag_task_frame {
  sag_object *frame;
  void (*drop)(sag_object *);
} sag_task_frame;

static inline void sag_task_frame_drop(void *frame) {
  sag_task_frame *suspended = (sag_task_frame *)frame;
  suspended->drop(suspended->frame);
}

/* A job of `spawn_blocking`: an object whose drop and body are in `std::core`. */
void sag_task_job_drop_members(void *job);
void sag_task_job_body(void *job);

static inline void sag_task_job_drop(sag_object *job) {
  sag_task_job_drop_members(job);
}

static inline void sag_task_job_run(sag_object *job) {
  sag_task_job_body(job);
}

static inline void sag_task_job_init_header(void *job) {
  sag_object_init((sag_object *)job, sag_task_job_drop, NULL, NULL, SAG_SEND_SHARED);
}

static inline void *sag_task_job_start(void *job) {
  sag_fnval run;
  run.fn = (sag_method)sag_task_job_run;
  run.env = (sag_object *)job;
  return sag_core_thread_start(run);
}

/* ---- Statics (docs/adr/0083-global-state.md) ------------------------------------------ */

/* Where the computation of the value of a `static` stands: 0 before it, 1 while a thread computes
 * it, 2 once it is stored. Zero-initialized, as the storage of statics is. */
typedef struct sag_static_state {
#ifdef SAG_THREADS
  atomic_int stage;
  /* The marker of the thread computing it. */
  atomic_uintptr_t owner;
#else
  int stage;
#endif
} sag_static_state;

/* Whether the value of the static is stored. */
static inline bool sag_static_ready(sag_static_state *state) {
#ifdef SAG_THREADS
  return atomic_load_explicit(&state->stage, memory_order_acquire) == 2;
#else
  return state->stage == 2;
#endif
}

/* For `std::core`, which cannot name the atomic members: the stage and the owner of a static, and
 * storing both (the owner first). */
static inline int sag_static_stage(void *state) {
#ifdef SAG_THREADS
  return atomic_load(&((sag_static_state *)state)->stage);
#else
  return ((sag_static_state *)state)->stage;
#endif
}

static inline uintptr_t sag_static_owner(void *state) {
#ifdef SAG_THREADS
  return atomic_load(&((sag_static_state *)state)->owner);
#else
  (void)state;
  return 0;
#endif
}

static inline void sag_static_set(void *state, int stage, uintptr_t owner) {
#ifdef SAG_THREADS
  atomic_store(&((sag_static_state *)state)->owner, owner);
  atomic_store(&((sag_static_state *)state)->stage, stage);
#else
  (void)owner;
  ((sag_static_state *)state)->stage = stage;
#endif
}

/* Whether the calling thread must compute the value of the static `name`, used at `file:line`.
 * It waits while another thread computes it, and panics if this thread already is. */
bool sag_static_begin(sag_static_state *state, const char *name, const char *file, int line);
/* Marks the value stored; `release`, if not NULL, releases it at exit for the leak check. */
void sag_static_end(sag_static_state *state, void (*release)(void));
/* The same for a `@thread_local static var`, whose `stage` belongs to the calling thread: no
 * other thread waits, and `release`, if not NULL, releases this thread's value when it ends. */
bool sag_static_local_begin(int *stage, const char *name, const char *file, int line);
void sag_static_local_end(int *stage, void (*release)(void));
/* Release the values of the `@thread_local` statics of the calling thread when it ends, and those
 * of the statics at exit for the leak check, the last computed first. */
void sag_static_locals_finish(void);
void sag_statics_finish(void);

/* ---- Program lifecycle ----------------------------------------------------------------- */

void sag_rt_init(int argc, char **argv);
/* At the start of an `extern "C" fn` of a program whose counts are not atomic: panics when C
 * calls it from a thread the program did not start, unless it is marked `@any_thread`
 * (docs/adr/0122-callbacks-protected-simd-and-packages.md). A library without `main` checks
 * nothing. */
void sag_callback_enter(const char *name);
/* Flushes output and returns the exit code of a normal exit. If the environment variable
 * SAG_LEAK_CHECK is set and ARC objects are still alive, reports them and returns 102. */
int sag_rt_finish(void);

#endif
