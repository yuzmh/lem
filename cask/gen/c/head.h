#define ALIAS __attribute__ ((may_alias))
typedef __UINT8_TYPE__ ALIAS u8;
typedef __INT8_TYPE__ ALIAS i8;
typedef __UINT16_TYPE__ ALIAS u16;
typedef __INT16_TYPE__ ALIAS i16;
typedef __UINT32_TYPE__ ALIAS u32;
typedef __INT32_TYPE__ ALIAS i32;
typedef __UINT64_TYPE__ ALIAS u64;
typedef __INT64_TYPE__ ALIAS i64;
typedef __UINTPTR_TYPE__ ALIAS usize;
typedef float ALIAS f32;
typedef double ALIAS f64;
typedef u8 *ALIAS p;
typedef struct ALIAS { p a; usize n; } fat;

#pragma GCC diagnostic ignored "-Wtautological-compare"

#define TEXT_(x) #x
#define TEXT(x) TEXT_ (x)
#define NAMED(x) __asm__ (TEXT (__USER_LABEL_PREFIX__) x)
#define BAD(x) __builtin_expect (!!(x), 0)
#define GOOD(x) __builtin_expect (!!(x), 1)

#if defined __x86_64__ || defined __i386__
#define PAUSE __builtin_ia32_pause ()
#define BREAK __asm__ volatile ("int3")
#define CYCLES __builtin_ia32_rdtsc ()
#elif defined __aarch64__
#define PAUSE __asm__ volatile ("yield")
#define BREAK __asm__ volatile ("brk #0")
#define CYCLES ({ u64 v; __asm__ volatile ("mrs %0, cntvct_el0" : "=r" (v)); v; })
#else
#define PAUSE ((void) 0)
#define BREAK __builtin_trap ()
#define CYCLES ((u64) 0)
#endif
