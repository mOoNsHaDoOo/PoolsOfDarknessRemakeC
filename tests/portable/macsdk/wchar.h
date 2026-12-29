/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_WCHAR_H
#define STANDIN_WCHAR_H
#include <sys/types.h>
__BEGIN_DECLS
size_t wcslen(const wchar_t *);
int wcscmp(const wchar_t *, const wchar_t *);
wchar_t *wcsdup(const wchar_t *);
__END_DECLS
#endif
