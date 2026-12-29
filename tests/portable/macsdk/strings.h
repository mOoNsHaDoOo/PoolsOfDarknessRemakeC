/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_STRINGS_H
#define STANDIN_STRINGS_H
#include <sys/types.h>
__BEGIN_DECLS
int strcasecmp(const char *, const char *);
int strncasecmp(const char *, const char *, size_t);
char *index(const char *, int);
char *rindex(const char *, int);
void bcopy(const void *, void *, size_t);
void bzero(void *, size_t);
__END_DECLS
#endif
