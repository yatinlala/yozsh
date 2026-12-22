# Using yozsh

Type `yo`, a space and your question. You do not need quotes. Characters such
as `'`, `*`, `!` and `|` are sent exactly as typed.

If the reply is a command, yozsh places it on your prompt with a short
explanation below it. Nothing runs until you press Enter, so you can edit it
first. If the reply is text, it is printed above a new prompt. If a request
fails, your question stays on the prompt so you can retry it.

```zsh
yo what's the difference between > and >>?
yo -b local find large files here
yo -b openrouter -m vendor/model find large files here
yo -- -what does this option mean?
```

| Option | Effect |
| --- | --- |
| `-b NAME`, `--backend NAME` | Use a different backend for this request |
| `-m MODEL`, `--model MODEL` | Use a different model for this request |
| `--` | Treat the rest of the line as the question, even if it starts with a dash |
| `--config` | Print your current settings without reading your API key or contacting a provider |
| `--backends` | List the backends |
| `--reset` | Clear the conversation and exclude earlier output from future requests |
| `--help` | Print help |

## Tasks with several steps

Some tasks need more than one command. A suggestion marked
**[awaiting result]** is one step of a longer task. After you run it, yozsh
sends the command, its exit status and its output to the model, which replies
with the next step. You still press Enter for every command.

To stop, press Ctrl-C, clear the suggestion or ask a new question.

## Configuration

Set these parameters in your `.zshrc`. They do not need to be exported, and
changes take effect on the next request.

```zsh
YOZSH_BACKEND=openrouter
YOZSH_OPENROUTER_API_KEY_CMD='pass show api/openrouter'
YOZSH_OPENROUTER_MODEL=qwen/qwen4-35b-a3b
```

| YOZSH_BACKEND | Default model | Address |
| --- | --- | --- |
| anthropic (default) | claude-haiku-5-5 | https://api.anthropic.com/v1 |
| openai | gpt-5.2 | https://api.openai.com/v1 |
| openrouter | qwen/qwen4-35b-a3b | https://openrouter.ai/api/v1 |
| llama (or local) | the server's model | http://127.0.0.1:9931/v1 |
| compatible | the server's model | set YOZSH_COMPATIBLE_URL |
| codex | gpt-6-luna | the codex command, using your ChatGPT login |

### API keys

Each backend first reads its usual variable, such as `ANTHROPIC_API_KEY` or
`OPENROUTER_API_KEY`. If that is not set, yozsh runs the command in
`YOZSH_ANTHROPIC_API_KEY_CMD` or `YOZSH_OPENROUTER_API_KEY_CMD` and uses the
first line of its output. The llama and compatible backends do not need a key.

### Settings for one backend

Insert the backend name after `YOZSH_` to apply a setting to that backend only.
Use `LLAMA` for local.

| Setting | Meaning |
| --- | --- |
| YOZSH_LLAMA_MODEL | The model to use |
| YOZSH_LLAMA_URL | The server address, including `/v1` if the server requires it |
| YOZSH_LLAMA_TIMEOUT | Seconds to wait |
| YOZSH_LLAMA_MAX_TOKENS | Maximum reply length |
| YOZSH_LLAMA_CONTEXT_WINDOW | Size of the model's context window, in tokens |
| YOZSH_LLAMA_SYSTEM_PROMPT | Extra instructions for the model |

`YOZSH_SYSTEM_PROMPT` adds extra instructions for every backend that does not
have its own.

### Local models

yozsh connects to a server that is already running. It does not download or
start models. If the server has one model, yozsh uses it. If it has several,
set `YOZSH_LLAMA_MODEL` to one of the names it lists. The model must support
tool calls.

You can also set the model to the path of a GGUF file if you keep a router
directory at `~/.local/share/llms/router`. Set `LLMS` if your llms directory is
elsewhere.

### OpenRouter

`YOZSH_OPENROUTER_PROVIDER` defaults to `auto`. Set it to a provider such as
`deepinfra` to use only that provider.

### Codex

Install the codex command and run `codex login` first. Codex does not use an
OpenAI API key. Codex determines its own reply length, so `YOZSH_MAX_TOKENS`
has no effect.

| Setting | Default | Meaning |
| --- | --- | --- |
| YOZSH_CODEX_REASONING | low | Reasoning effort |
| YOZSH_CODEX_SERVICE_TIER | default | Set to fast for quicker replies, if your account supports it |
| YOZSH_CODEX_LAUNCHER | codex | Set to xdg-launch to start codex through it. This is the default if you have an xdg-launch alias |

### Other settings

All of these start with `YOZSH_`.

| Name | Default | Meaning |
| --- | --- | --- |
| TIMEOUT | 30, or 45 for llama | Seconds to wait for each request or key command |
| MAX_TOKENS | 256, 512 for Anthropic or 2048 for OpenAI | Maximum reply length |
| HISTORY_LIMIT | 10 | Number of past questions kept in the conversation. 0 disables the conversation |
| CONTEXT_WINDOW | 200000 for Anthropic, 128000 for OpenAI and Codex, 8192 for others | Size of the model's context window, in tokens |
| COMPACTION_THRESHOLD_PCT | 50 | Summarize the older conversation when it fills this percentage of the window. 0 disables this |
| COMPACTION_OLD_PCT | 75 | Percentage of the older conversation to summarize |
| SUMMARY_MAX_TOKENS | 2048 | Maximum summary length |
| MAX_TOOL_ROUNDS | 6 | Tool requests the model can make per question |
| MAX_DOC_LOOKUPS | 2 | Man page lookups per question |
| MAX_SEARCH_RESULTS | 5 | Results to request from ddgs |
| SCROLLBACK_LINES | 1000 | Maximum lines of output to send |
| CONTEXT_CHARS | 12000 | Maximum characters of output to send |
| CONTINUATION_LINES | 200 | Maximum lines of output to send after each step of a longer task |
| MULTISTEP | 1 | Set to 0 to disable tasks with several steps |
| SCROLLBACK_BYTES | 1048576 | Memory used to store recent output, up to 256 MiB. 0 disables it |

`YOZSH_SCROLLBACK_BYTES` is read before `.zshrc`, so it has no effect there.
Export it before starting the shell.

## Privacy and safety

Every request includes your question, the current directory and your recent
`yo` conversation. The model can request more through these tools:

| Tool | What it returns |
| --- | --- |
| scrollback | Recent output from your terminal |
| shell_docs | This page |
| lookup_help | A man page, or `--help` output if there is no man page |
| web_search | Search results from the web |

To disable tools, list them:

```zsh
YOZSH_DISABLE_TOOLS=(scrollback web_search)
```

Disabling scrollback also disables tasks with several steps.

**Your terminal output can contain passwords, tokens and other private data.**
yozsh does not remove them. Keep this in mind with cloud backends. Before you
switch to a provider you trust less, run `yo --reset`. Switching backends clears
the conversation, but the new provider can still request your scrollback.
Text you type is stored only if the terminal displays it, so hidden password
prompts are not recorded.

Web searches leave your machine even when the model is local. Anthropic,
OpenAI and Codex use their own search. The other backends use the `ddgs`
command if it is installed.

To read `--help` output, yozsh has to run the program. It does this only for
programs in `/usr/bin` that belong to a system package, and it runs them in
Bubblewrap with no network and no access to your home directory. If Bubblewrap
is not installed, yozsh skips this step. Add `help_fallback` to
`YOZSH_DISABLE_TOOLS` to disable only this step.

Your key and question are sent to whatever address you configure. Use HTTPS
unless the server runs on your own machine. Your settings are trusted,
including `PATH`, the server addresses and the commands that print your keys.

Keys are never placed on a command line, where other users could read them.
Before yozsh starts a program for a lookup or search, it removes variables such
as `ANTHROPIC_API_KEY` from its environment. Codex runs in read-only mode with
its shell tool disabled.

The model cannot run anything itself. A suggestion can still be harmful, so
read it before you press Enter.

yozsh does not write the conversation to disk, but your questions are stored in
your normal zsh history. A provider may retain what you send it.

## Scripts

In a script, `yo` is an ordinary command, so quote the question. It prints one
line of JSON with `kind`, `text` and `explanation`. On failure, it prints an
error and returns a nonzero status. Scrollback is not available in scripts.

```zsh
builtin yo 'list large files' | jq -r .text
```

Use `builtin yo` the same way to get JSON at the prompt.
