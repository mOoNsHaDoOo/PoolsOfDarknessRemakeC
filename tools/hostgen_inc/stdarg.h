/* stdarg.h for tools/gen_hostdata.py (see stdint.h) */
typedef char *va_list;
#define va_start(ap, last)  ((ap) = (char *)&(last))
#define va_arg(ap, type)    (*(type *)(ap))
#define va_end(ap)          ((void)0)
