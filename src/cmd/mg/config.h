/* Tell snprintf.c to build all four functions */
#define HAVE_SNPRINTF 0
#define HAVE_VSNPRINTF 0
#define HAVE_ASPRINTF 0
#define HAVE_VASPRINTF 0

/* C89 headers available in 2.11BSD */
#define HAVE_STDARG_H 1
#define HAVE_STDDEF_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_CTYPE_H 1
#define HAVE_ERRNO_H 1
#define HAVE_LIMITS_H 1
#define HAVE_LOCALE_H 0      /* 2.11BSD predates <locale.h> */
#define HAVE_STDINT_H 0      /* C99 header - absent in 2.11BSD */
#define HAVE_INTTYPES_H 0    /* C99 header - absent in 2.11BSD */
#define HAVE_FLOAT_H 1       /* Disable if LCC/2.11BSD lacks <float.h> */

/* C89 types & features (disable C99 types so LCC stays happy) */
#define HAVE_LONG_DOUBLE 0
#define HAVE_LONG_LONG_INT 0
#define HAVE_UNSIGNED_LONG_LONG_INT 0
#define HAVE_INTMAX_T 0
#define HAVE_UINTMAX_T 0
#define HAVE_UINTPTR_T 0
#define HAVE_PTRDIFF_T 1
#define HAVE_VA_COPY 0
#define HAVE___VA_COPY 0

/* Libc math/conversion helpers in 2.11BSD */
#define HAVE_LOCALECONV 0
#define HAVE_LCONV_DECIMAL_POINT 0
#define HAVE_LCONV_THOUSANDS_SEP 0
#define HAVE_FLOOR 1
#define HAVE_POW 1
#define HAVE_ISNAN 0         /* Enable if your libm has isnan() */
#define HAVE_ISINF 0         /* Enable if your libm has isinf() */
