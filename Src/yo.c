/* zsh-specific adapter. The assistant never parses a model reply as shell code. */
#include "zsh.mdh"
#include "yo.pro"

/**/
#ifdef ENABLE_YO
#include "../Yo/yo.h"

const char *
yo_param(const char *name)
{
    char *value = getsparam((char *)name);
    if (!value && !strcmp(name, "YOZSH_CODEX_LAUNCHER")) {
        Alias alias = (Alias)aliastab->getnode(aliastab, "codex");
        if (alias && !strcmp(alias->text, "xdg-launch codex"))
            return "xdg-launch";
    }
    return value ? unmetafy(dupstring(value), NULL) : NULL;
}

int
yo_disabled(const char *name)
{
    char **arr = getaparam("YOZSH_DISABLE_TOOLS");
    if (arr) {
        for (; *arr; ++arr)
            if (!strcmp(*arr, name))
                return 1;
    } else {
        char *values = getsparam("YOZSH_DISABLE_TOOLS");
        if (values) {
            char *p, *save;
            for (p = strtok_r(dupstring(values), ", \t", &save); p;
                 p = strtok_r(NULL, ", \t", &save))
                if (!strcmp(p, name))
                    return 1;
        }
    }
    return 0;
}

/* Only invoked in a fork for the user's trusted *_API_KEY_CMD. */
void
yo_key_command(const char *cmd)
{
    opts[MONITOR] = opts[INTERACTIVE] = opts[XTRACE] = 0;
    execstring(metafy((char *)cmd, -1, META_HEAPDUP), 1, 0, "yo-key");
    fflush(stdout);
    _exit(lastval);
}

static int yo_in_zle;

void
yo_progress(const char *message)
{
    if (yo_in_zle && shout) {
        fprintf(shout, "\r\033[K%s", message);
        fflush(shout);
    }
}

static void
request(const char *input, int interactive, int status, struct yo_result *r)
{
    int saved = lastval;
    queue_signals();
    yo_in_zle = interactive;
    yo_request(input, interactive, status, r);
    yo_in_zle = 0;
    lastval = saved;
    unqueue_signals();
}

/**/
int
bin_yo(UNUSED(char *name), char **args, UNUSED(Options ops), UNUSED(int func))
{
    struct yo_result reply;
    char *input = zjoin(args, ' ', 1);
    request(unmetafy(input, NULL), 0, lastval, &reply);
    fprintf(reply.kind == YO_ERROR ? stderr : stdout, "%s\n",
            reply.json ? reply.json : reply.message);
    free(reply.json);
    free(reply.command);
    free(reply.message);
    return reply.kind == YO_ERROR;
}

/* mode 0: record accepted input; 1: submit yo; 2: resume a pending
 * exchange at the next PS1; 3: cancel on ZLE abort; 4: check for continuation. */
/**/
mod_export int
yo_editor(int mode, char *line, int status, char **message, char **command)
{
    struct yo_result reply;
    char *input = line ? unmetafy(dupstring(line), NULL) : NULL;
    if (mode == 4) return yo_continuing();
    if (mode == 3) {
        yo_cancel();
        return 0;
    }
    if (!mode) {
        yo_accept(input);
        return 0;
    }
    if (mode == 2 && !yo_continuing())
        return 0;
    request(input ? input + 2 : NULL, 1, status, &reply);
    *message = metafy(reply.message, -1, META_HEAPDUP);
    *command = reply.command ? metafy(reply.command, -1, META_HEAPDUP) : NULL;
    if (reply.kind == YO_CHAT && line) {
        struct options options;
        char *args[] = {line, NULL};
        memset(&options, 0, sizeof(options));
        options.ind['s'] = options.ind['r'] = 1;
        bin_print("print", args, &options, BIN_PRINT);
    }
    free(reply.json);
    free(reply.command);
    free(reply.message);
    return reply.kind == YO_CHAT ? 2 : 1;
}
/**/
#endif
