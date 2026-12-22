#define _GNU_SOURCE
#include "internal.h"
#include <curl/curl.h>
#include <unistd.h>
#include <errno.h>

struct buffer {
    char *s;
    size_t n;
};

static size_t receive(char *p, size_t size, size_t count, void *data)
{
    struct buffer *b = data;
    size_t n = size * count;
    if (n > 8 * 1024 * 1024 - b->n)
        return 0;
    char *s = realloc(b->s, b->n + n + 1);
    if (!s)
        return 0;
    b->s = s;
    memcpy(s + b->n, p, n);
    b->n += n;
    s[b->n] = 0;
    return n;
}

static int interrupted(void *ctx, curl_off_t a, curl_off_t b, curl_off_t d, curl_off_t e)
{
    (void)ctx;
    (void)a;
    (void)b;
    (void)d;
    (void)e;
    return yo_interrupted;
}

Json *http_request(struct config *c, const char *path, Json *body)
{
    CURL *curl = curl_easy_init();
    if (!curl)
        return NULL;
    char *url = format("%s%s%s", c->url, c->url[strlen(c->url) - 1] == '/' ? "" : "/", path);
    struct curl_slist *headers = curl_slist_append(NULL, "Content-Type: application/json");
    if (c->key) {
        char *auth =
            format("%s%s", c->api == ANTHROPIC ? "x-api-key: " : "Authorization: Bearer ", c->key);
        headers = curl_slist_append(headers, auth);
        free(auth);
    }
    if (c->api == ANTHROPIC)
        headers = curl_slist_append(headers, "anthropic-version: 2023-06-01");
    char *payload = body ? dump(body) : NULL;
    struct buffer b = {0};
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, (long)c->timeout);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, interrupted);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &b);
    if (payload)
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload);
    CURLcode rc = curl_easy_perform(curl);
    long code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
    Json *result = b.s && strlen(b.s) == b.n ? parse_json(b.s) : NULL;
    Json *err = get(result, "error");
    if (rc != CURLE_OK || code / 100 != 2 || !result || (err && !cJSON_IsNull(err))) {
        const char *reason = field(err, "message");
        if (rc != CURLE_OK)
            reason = curl_easy_strerror(rc);
        if (reason && c->key && strstr(reason, c->key))
            reason = NULL;
        snprintf(c->error, sizeof(c->error), "%s HTTP %ld: %.400s", c->backend, code,
                 reason ? reason : "invalid response; check endpoint, key and model");
        del(result);
        result = NULL;
    }
    free(payload);
    free(b.s);
    free(url);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return result;
}

/* Only current-turn lookups retain provider call IDs. Completed exchanges
 * replay as plain dialogue, never stale tool outputs. */
static Json *wire_messages(struct config *c, const char *system, Json *messages)
{
    Json *out = array(), *m;
    if (c->api == CHAT)
        add(out, message("system", system));
    cJSON_ArrayForEach(m, messages)
    {
        Json *call = get(m, "call");
        if (!call) {
            add(out, cJSON_Duplicate(m, 1));
            continue;
        }
        const char *id = field(call, "id"), *name = field(call, "name"),
                   *result = field(m, "content");
        Json *a = object(), *b = object();
        if (c->api == ANTHROPIC) {
            Json *assistant = object(), *user = object();
            str(a, "type", "tool_use");
            str(a, "id", id);
            str(a, "name", name);
            put(a, "input", cJSON_Duplicate(get(call, "args"), 1));
            str(b, "type", "tool_result");
            str(b, "tool_use_id", id);
            str(b, "content", result);
            str(assistant, "role", "assistant");
            str(user, "role", "user");
            add(cJSON_AddArrayToObject(assistant, "content"), a);
            add(cJSON_AddArrayToObject(user, "content"), b);
            add(out, assistant);
            add(out, user);
            continue;
        }
        char *args = dump(get(call, "args"));
        if (c->api == RESPONSES) {
            Json *item;
            cJSON_ArrayForEach(item, get(call, "reasoning")) add(out, cJSON_Duplicate(item, 1));
            str(a, "type", "function_call");
            str(a, "call_id", id);
            str(a, "name", name);
            str(a, "arguments", args);
            str(b, "type", "function_call_output");
            str(b, "call_id", id);
            str(b, "output", result);
        } else {
            Json *tc = object(), *f = object();
            str(tc, "type", "function");
            str(tc, "id", id);
            str(f, "name", name);
            str(f, "arguments", args);
            put(tc, "function", f);
            str(a, "role", "assistant");
            add(cJSON_AddArrayToObject(a, "tool_calls"), tc);
            str(b, "role", "tool");
            str(b, "tool_call_id", id);
            str(b, "content", result);
        }
        free(args);
        add(out, a);
        add(out, b);
    }
    return out;
}

static Json *wire_tools(struct config *c)
{
    Json *tools = array(), *specs = tool_specs(c), *s;
    while ((s = cJSON_DetachItemFromArray(specs, 0))) {
        if (c->api == ANTHROPIC) {
            put(s, "input_schema", cJSON_DetachItemFromObject(s, "parameters"));
            add(tools, s);
        } else if (c->api == RESPONSES) {
            str(s, "type", "function");
            boolean(s, "strict", 1);
            add(tools, s);
        } else {
            Json *f = object();
            str(f, "type", "function");
            put(f, "function", s);
            add(tools, f);
        }
    }
    del(specs);
    if (c->native_web) {
        Json *web = object();
        if (c->api == ANTHROPIC) {
            str(web, "type", "web_search_20250305");
            str(web, "name", "web_search");
            Json *fetch = object();
            str(fetch, "type", "web_fetch_20250910");
            str(fetch, "name", "web_fetch");
            add(tools, fetch);
        } else
            str(web, "type", "web_search");
        add(tools, web);
    }
    return tools;
}

static Json *build_body(struct config *c, const char *system, Json *messages, int summary)
{
    Json *body = object();
    str(body, "model", c->model);
    int tokens = summary ? c->summary_tokens : c->tokens;
    if (c->api == RESPONSES) {
        str(body, "instructions", system);
        num(body, "max_output_tokens", tokens);
        boolean(body, "store", 0);
        put(body, "include", cJSON_Parse("[\"reasoning.encrypted_content\"]"));
        if (!summary) {
            str(body, "tool_choice", "required");
            boolean(body, "parallel_tool_calls", 0);
        }
    } else {
        num(body, "max_tokens", tokens);
        if (c->api != ANTHROPIC) /* Newer Claude models reject it. */
            num(body, "temperature", 0);
        if (c->api == ANTHROPIC) {
            str(body, "system", system);
            put(body, "thinking", cJSON_Parse("{\"type\":\"disabled\"}"));
            if (!summary)
                put(body, "tool_choice",
                    cJSON_Parse("{\"type\":\"any\",\"disable_parallel_tool_use\":true}"));
        } else if (eq(c->backend, "openrouter")) {
            Json *route = cJSON_AddObjectToObject(body, "provider");
            const char *vendor = setting("YOZSH_OPENROUTER_PROVIDER", "auto");
            boolean(route, "require_parameters", 1);
            str(route, "sort", "latency");
            if (!eq(vendor, "auto")) {
                add(cJSON_AddArrayToObject(route, "only"), cJSON_CreateString(vendor));
                boolean(route, "allow_fallbacks", 0);
            }
            put(body, "reasoning", cJSON_Parse("{\"enabled\":false}"));
        } else if (eq(c->backend, "llama")) {
            put(body, "chat_template_kwargs", cJSON_Parse("{\"enable_thinking\":false}"));
            if (!summary) {
                str(body, "tool_choice", "required");
                boolean(body, "parallel_tool_calls", 0);
            }
        }
    }
    put(body, c->api == RESPONSES ? "input" : "messages", wire_messages(c, system, messages));
    if (!summary)
        put(body, "tools", wire_tools(c));
    return body;
}

static Json *action(const char *name, const char *id, Json *args)
{
    if (!name || !cJSON_IsObject(args)) {
        del(args);
        return NULL;
    }
    Json *result = object();
    str(result, "name", name);
    if (id)
        str(result, "id", id);
    put(result, "args", args);
    return result;
}

static Json *text_action(const char *text)
{
    if (!text)
        return NULL;
    Json *args = object();
    str(args, "text", text);
    return action("chat", NULL, args);
}

static Json *decode(struct config *c, Json *response)
{
    Json *item, *call = NULL;
    const char *text = NULL;
    if (c->api == CHAT) {
        Json *choice = cJSON_GetArrayItem(get(response, "choices"), 0);
        Json *m = get(choice, "message"), *calls = get(m, "tool_calls");
        if (eq(field(choice, "finish_reason"), "stop") && !cJSON_GetArraySize(calls))
            return text_action(field(m, "content"));
        if (!eq(field(choice, "finish_reason"), "tool_calls") || cJSON_GetArraySize(calls) != 1)
            return NULL;
        item = cJSON_GetArrayItem(calls, 0);
        Json *fn = get(item, "function");
        return action(field(fn, "name"), field(item, "id"), parse_json(field(fn, "arguments")));
    }
    if (c->api == ANTHROPIC) {
        const char *stop = field(response, "stop_reason");
        if (!eq(stop, "tool_use") && !eq(stop, "end_turn"))
            return NULL;
        cJSON_ArrayForEach(item, get(response, "content"))
        {
            if (eq(field(item, "type"), "text"))
                text = field(item, "text");
            if (!eq(field(item, "type"), "tool_use"))
                continue;
            if (call)
                return NULL;
            call = item;
        }
        if (call && eq(stop, "tool_use"))
            return action(field(call, "name"), field(call, "id"),
                          cJSON_Duplicate(get(call, "input"), 1));
        return !call && eq(stop, "end_turn") ? text_action(text) : NULL;
    }
    if (!eq(field(response, "status"), "completed"))
        return NULL;
    cJSON_ArrayForEach(item, get(response, "output"))
    {
        if (eq(field(item, "type"), "function_call")) {
            if (call)
                return NULL;
            call = item;
        } else if (eq(field(item, "type"), "message")) {
            Json *part;
            cJSON_ArrayForEach(part,
                               get(item, "content")) if (eq(field(part, "type"), "output_text"))
                text = field(part, "text");
        }
    }
    if (!call)
        return text_action(text);
    Json *result =
        action(field(call, "name"), field(call, "call_id"), parse_json(field(call, "arguments")));
    if (result) {
        Json *items = cJSON_AddArrayToObject(result, "reasoning");
        cJSON_ArrayForEach(item, get(response, "output")) if (eq(field(item, "type"), "reasoning"))
            add(items, cJSON_Duplicate(item, 1));
    }
    return result;
}

/* Codex is a transport, not an execution agent. Use a fixed output schema
 * and validate its requested action through the same dispatcher as HTTP. */
static Json *codex(struct config *c, const char *system, Json *messages, int summary)
{
    char dir[] = "/tmp/yozsh.XXXXXX";
    if (!mkdtemp(dir))
        return NULL;
    char *schema = format("%s/schema.json", dir);
    char *effort = format("model_reasoning_effort=\"%s\"", setting("YOZSH_CODEX_REASONING", "low"));
    char *tier = format("service_tier=\"%s\"", setting("YOZSH_CODEX_SERVICE_TIER", "default"));
    char *argv[] = {"xdg-launch",
                    "codex",
                    "exec",
                    "--ignore-user-config",
                    "--ephemeral",
                    "--skip-git-repo-check",
                    "--sandbox",
                    "read-only",
                    "--cd",
                    dir,
                    "--color",
                    "never",
                    "--model",
                    (char *)c->model,
                    "-c",
                    "forced_login_method=\"chatgpt\"",
                    "-c",
                    "model_provider=\"openai\"",
                    "-c",
                    effort,
                    "-c",
                    tier,
                    "-c",
                    "approval_policy=\"never\"",
                    "-c",
                    "features.shell_tool=false",
                    "-c",
                    c->native_web && !summary ? "web_search=\"live\"" : "web_search=\"disabled\"",
                    "--output-schema",
                    schema,
                    "-",
                    NULL};
    Json *result = NULL;
    FILE *f = fopen(schema, "wx");
    if (f) {
        fputs(
            "{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"name\","
            "\"arguments\"],"
            "\"properties\":{\"name\":{\"type\":\"string\"},\"arguments\":{\"type\":\"string\"}}}",
            f);
        fclose(f);
        Json *tools = summary ? array() : tool_specs(c);
        char *spec = dump(tools), *dialog = dump(messages);
        char *prompt = format("%s\nReturn name and JSON-encoded arguments for exactly one tool. "
                              "For a summary use chat with text.\nTools: %s\nDialogue: %s",
                              system, spec, dialog);
        int xdg = eq(setting("YOZSH_CODEX_LAUNCHER", "codex"), "xdg-launch");
        char *output = run_program(argv + !xdg, prompt, c->timeout, 1048576, NULL);
        Json *reply = parse_json(output);
        result = action(field(reply, "name"), "codex", parse_json(field(reply, "arguments")));
        if (!result)
            snprintf(
                c->error, sizeof(c->error),
                "Codex failed, timed out or returned invalid JSON; check codex login and model");
        del(reply);
        free(output);
        free(prompt);
        free(dialog);
        free(spec);
        del(tools);
    }
    unlink(schema);
    rmdir(dir);
    free(schema);
    free(effort);
    free(tier);
    return result;
}

Json *infer(struct config *c, const char *system, Json *messages, int summary)
{
    if (c->api == CODEX)
        return codex(c, system, messages, summary);
    Json *body = build_body(c, system, messages, summary);
    const char *path = c->api == ANTHROPIC   ? "messages"
                       : c->api == RESPONSES ? "responses"
                                             : "chat/completions";
    Json *response = http_request(c, path, body);
    Json *result = response ? decode(c, response) : NULL;
    if (!result && !*c->error)
        snprintf(c->error, sizeof(c->error), "%s: incomplete, ambiguous or invalid reply",
                 c->backend);
    del(response);
    del(body);
    return result;
}
