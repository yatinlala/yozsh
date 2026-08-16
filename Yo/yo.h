#ifndef YOZSH_H
#define YOZSH_H
#include <stdint.h>

/* Boundary between zsh's metafied strings/heap and the plain UTF-8 engine. */
const char *yo_param(const char *name);
int yo_disabled(const char *name);
void yo_key_command(const char *cmd);
void yo_progress(const char *message);
void yo_pty_init(void);
uint64_t yo_mark(void);
char *yo_snapshot(uint64_t start, int nlines, int nchars);
int yo_capturing(void);
void yo_clear(void);

enum yo_kind { YO_ERROR, YO_INFO, YO_CHAT, YO_COMMAND };
struct yo_result {
    enum yo_kind kind;
    char *message, *command, *json;
};
void yo_request(const char *input, int interactive, int status, struct yo_result *result);
void yo_accept(const char *line);
void yo_cancel(void);
int yo_continuing(void);
int yo_tracking(void);
#endif
