/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_STDIO_H
#define STANDIN_STDIO_H
#include <sys/types.h>
#include <stdarg.h>
__BEGIN_DECLS
typedef struct __sFILE FILE;
typedef long long fpos_t;
extern FILE *__stdinp, *__stdoutp, *__stderrp;
#define stdin __stdinp
#define stdout __stdoutp
#define stderr __stderrp
#define EOF (-1)
#define BUFSIZ 1024
#define FILENAME_MAX 1024
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
FILE *fopen(const char *__restrict, const char *__restrict) __DARWIN_EXTSN(fopen);
FILE *fdopen(int, const char *);
int fclose(FILE *);
int fflush(FILE *);
size_t fread(void *__restrict, size_t, size_t, FILE *__restrict);
size_t fwrite(const void *__restrict, size_t, size_t, FILE *__restrict);
int fseek(FILE *, long, int);
long ftell(FILE *);
void rewind(FILE *);
int fgetc(FILE *);
int getc(FILE *);
int getchar(void);
int fputc(int, FILE *);
int putc(int, FILE *);
int putchar(int);
int fputs(const char *__restrict, FILE *__restrict);
int puts(const char *);
char *fgets(char *__restrict, int, FILE *__restrict);
int ungetc(int, FILE *);
int feof(FILE *);
int ferror(FILE *);
void clearerr(FILE *);
int printf(const char *__restrict, ...) __attribute__((format(printf, 1, 2)));
int fprintf(FILE *__restrict, const char *__restrict, ...) __attribute__((format(printf, 2, 3)));
int sprintf(char *__restrict, const char *__restrict, ...) __attribute__((format(printf, 2, 3)));
int snprintf(char *__restrict, size_t, const char *__restrict, ...) __attribute__((format(printf, 3, 4)));
int vprintf(const char *__restrict, va_list) __attribute__((format(printf, 1, 0)));
int vfprintf(FILE *__restrict, const char *__restrict, va_list) __attribute__((format(printf, 2, 0)));
int vsprintf(char *__restrict, const char *__restrict, va_list) __attribute__((format(printf, 2, 0)));
int vsnprintf(char *__restrict, size_t, const char *__restrict, va_list) __attribute__((format(printf, 3, 0)));
int sscanf(const char *__restrict, const char *__restrict, ...);
int remove(const char *);
int rename(const char *, const char *);
void perror(const char *);
int setvbuf(FILE *__restrict, char *__restrict, int, size_t);
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
__END_DECLS
#endif
