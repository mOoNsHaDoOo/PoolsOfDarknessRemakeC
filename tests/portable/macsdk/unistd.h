/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_UNISTD_H
#define STANDIN_UNISTD_H
#include <sys/types.h>
__BEGIN_DECLS
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
int access(const char *, int);
int close(int);
ssize_t read(int, void *, size_t);
ssize_t write(int, const void *, size_t);
off_t lseek(int, off_t, int);
int unlink(const char *);
int rmdir(const char *);
int chdir(const char *);
char *getcwd(char *, size_t);
int ftruncate(int, off_t);
int fsync(int);
int isatty(int);
unsigned sleep(unsigned);
int usleep(useconds_t);
pid_t getpid(void);
long sysconf(int);
int getpagesize(void);
__END_DECLS
#endif
