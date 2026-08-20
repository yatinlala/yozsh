#ifndef YO_INTERNAL_H
#define YO_INTERNAL_H
#include "yo.h"
#include <cjson/cJSON.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef cJSON Json;
#define get cJSON_GetObjectItemCaseSensitive
#define put cJSON_AddItemToObject
#define add cJSON_AddItemToArray
#define str cJSON_AddStringToObject
#define num cJSON_AddNumberToObject
#define boolean cJSON_AddBoolToObject
#define object cJSON_CreateObject
#define array cJSON_CreateArray
#define del cJSON_Delete
#define dump cJSON_PrintUnformatted
static inline const char *field(Json *j, const char *key)
{
    return cJSON_GetStringValue(get(j, key));
}
static inline int eq(const char *a, const char *b) { return a && b && !strcmp(a, b); }

enum api { ANTHROPIC, RESPONSES, CHAT, CODEX };
struct config {
    enum api api;
    const char *backend, *model, *url, *key, *prefix;
    int timeout, tokens, history, window, threshold, old_pct, summary_tokens;
    int rounds, lookups, search_results, lines, chars, continuation_lines;
    int web, native_web, manuals, shell_docs, screen, multistep;
    char error[512];
};
extern volatile sig_atomic_t yo_interrupted;
const char *setting(const char *name, const char *fallback);
const char *backend_setting(struct config *cfg, const char *suffix, const char *fallback);
char *format(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
Json *message(const char *role, const char *content);
Json *parse_json(const char *s);
void clean_text(char *s);
char *run_program(char *const argv[], const char *input, int timeout, size_t limit,
                  const char *keycmd);
int available(const char *name);
Json *tool_specs(struct config *cfg);
char *use_tool(struct config *cfg, const char *name, Json *args, int *lookups);
Json *http_request(struct config *cfg, const char *path, Json *body);
Json *infer(struct config *cfg, const char *system, Json *messages, int summary);
#endif
