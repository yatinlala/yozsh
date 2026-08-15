#ifndef YOZSH_H
#define YOZSH_H
#include <stdint.h>

void yo_pty_init(void);
uint64_t yo_mark(void);
char *yo_snapshot(uint64_t start, int nlines, int nchars);
int yo_capturing(void);
void yo_clear(void);

#endif
