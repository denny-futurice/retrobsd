/*
 * Freestanding kernel environment for libvterm (D86): the standard C
 * declarations it uses.  The standard headers in this directory all
 * include this one; only libvterm and the ite driver have this directory
 * on their include path.  Library calls the kernel lacks, or has under
 * another meaning (2.11BSD's malloc() is the resource map allocator),
 * are renamed to vtk_* and defined in ../vterm_kern.c.
 */
#ifndef _VTERM_SHIM_H_
#define _VTERM_SHIM_H_

typedef unsigned int size_t;
typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef short int16_t;
typedef unsigned short uint16_t;
typedef int int32_t;
typedef unsigned int uint32_t;
typedef long long int64_t;
typedef unsigned long long uint64_t;
typedef unsigned long uintptr_t;

#define bool    _Bool
#define true    1
#define false   0

#ifndef NULL
#define NULL    ((void *) 0)
#endif

typedef __builtin_va_list va_list;
#define va_start(ap, last)  __builtin_va_start(ap, last)
#define va_end(ap)          __builtin_va_end(ap)
#define va_arg(ap, type)    __builtin_va_arg(ap, type)
#define va_copy(d, s)       __builtin_va_copy(d, s)

/* string.h: memcpy and strncmp are the kernel's (machdep.c). */
void *memcpy(void *dst, const void *src, size_t n);
void *memmove(void *dst, const void *src, size_t n);
void *memset(void *dst, int c, size_t n);
int strncmp(const char *s1, const char *s2, size_t n);
size_t strlen(const char *s);
#define strncpy     vtk_strncpy
char *strncpy(char *dst, const char *src, size_t n);

/* stdlib.h */
#define malloc      vtk_malloc
#define free        vtk_free
#define abs         vtk_abs
#define exit        vtk_exit
#define abort       vtk_abort
void *malloc(size_t size);
void free(void *ptr);
int abs(int i);
void exit(int status) __attribute__((noreturn));
void abort(void) __attribute__((noreturn));

/* stdio.h: fprintf is only used with DEBUG and the version check. */
typedef struct vtk_file FILE;
#define stderr      ((FILE *) 0)
#define fprintf     vtk_fprintf
#define snprintf    vtk_snprintf
#define vsnprintf   vtk_vsnprintf
int fprintf(FILE *f, const char *fmt, ...);
int snprintf(char *buf, size_t size, const char *fmt, ...);
int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);

#endif /* _VTERM_SHIM_H_ */
