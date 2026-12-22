# Using yozsh

Type `yo`, a space, and what you want. You do not need quotes. Characters like
`'`, `*`, `!` and `|` are sent as you typed them.

If the answer is a command, it appears on your prompt with a short explanation
below it. Nothing runs until you press Enter, so you can edit it first. If the
answer is text, it prints above a new prompt. If something goes wrong, your
question stays on the prompt so you can try again.

```zsh
yo what's the difference between > and >>?
yo -b local find large files here
yo -b openrouter -m vendor/model find large files here
yo -- -what does this option mean?
```

| Option | What it does |
| --- | --- |
| `-b NAME`, `--backend NAME` | Use another backend for this request |
| `-m MODEL`, `--model MODEL` | Use another model for this request |
| `--` | Treat the rest as the question, even if it starts with a dash |
| `--config` | Show your current settings |
| `--backends` | List the backends |
| `--reset` | Forget the conversation and hide earlier output from the AI |
| `--help` | Show help |

`yo --config` never reads your API key or contacts a provider.

## Several steps

Some tasks need more than one command. A suggestion marked
**[awaiting result]** is one step of a longer task. After you run it, yozsh
sends the command, its exit status and its output to the AI, which then
suggests the next step. You still press Enter for every command.

To stop, press Ctrl-C, clear the suggestion, or ask something new.

## Configuration

Set these in your `.zshrc`. You do not need to export them, and changes apply
to the next request.

```zsh
YOZSH_BACKEND=openrouter
YOZSH_OPENROUTER_API_KEY_CMD='pass show api/openrouter'
YOZSH_OPENROUTER_MODEL=qwen/qwen4-35b-a3b
```

| YOZSH_BACKEND | Default model | Where requests go |
| --- | --- | --- |
| anthropic (default) | claude-haiku-5-5 | https://api.anthropic.com/v1 |
| openai | gpt-5.2 | https://api.openai.com/v1 |
| openrouter | qwen/qwen4-35b-a3b | https://openrouter.ai/api/v1 |
| llama (or local) | asks the server | http://127.0.0.1:9931/v1 |
| compatible | asks the server | set YOZSH_COMPATIBLE_URL |
| codex | gpt-6-luna | the codex command, using your ChatGPT login |

### API keys

Each backend looks for its usual variable first, such as `ANTHROPIC_API_KEY`
or `OPENROUTER_API_KEY`. If that is not set, it runs the command in
`YOZSH_ANTHROPIC_API_KEY_CMD` or `YOZSH_OPENROUTER_API_KEY_CMD` and uses the
first line it prints. The llama and compatible backends work without a key.

### Settings for one backend

Put the backend name after `YOZSH_` to change a setting for that backend only.
Use `LLAMA` for local.

| Setting | Meaning |
| --- | --- |
| YOZSH_LLAMA_MODEL | The model to use |
| YOZSH_LLAMA_URL | The server address, including `/v1` if it needs it |
| YOZSH_LLAMA_TIMEOUT | Seconds to wait |
| YOZSH_LLAMA_MAX_TOKENS | Longest reply to allow |
| YOZSH_LLAMA_CONTEXT_WINDOW | How much text the model can handle |
| YOZSH_LLAMA_SYSTEM_PROMPT | Extra instructions for the AI |

`YOZSH_SYSTEM_PROMPT` adds extra instructions for every backend that does not
have its own.

Your key and question go to whatever address you set. Use HTTPS unless the
server is on your own machine.

### Local models

yozsh talks to a server that is already running. It does not download or start
models. If the server has one model, yozsh uses it. If it has several, set
`YOZSH_LLAMA_MODEL` to one of the names it lists. The model must support tool
calls.

You can also set the model to the path of a GGUF file if you keep a router
folder at `~/.local/share/llms/router`. Set `LLMS` if your llms folder is
somewhere else.

### OpenRouter

`YOZSH_OPENROUTER_PROVIDER` is `auto` by default. Set it to a provider such as
`deepinfra` to use only that one.

### Codex

Install the codex command and run `codex login` first. An OpenAI API key is not
used. Codex decides how long its replies are, so `YOZSH_MAX_TOKENS` has no
effect here.

| Setting | Default | Meaning |
| --- | --- | --- |
| YOZSH_CODEX_REASONING | low | How much the model thinks before answering |
| YOZSH_CODEX_SERVICE_TIER | default | Set to fast for quicker replies if your account has it |
| YOZSH_CODEX_LAUNCHER | codex | Can be xdg-launch, which is picked for you if you have that alias |

## What the AI can see

Every request includes your question, the current folder and your recent `yo`
conversation. The AI can also ask for more:

| Tool | What it gives the AI |
| --- | --- |
| scrollback | Recent output from your terminal |
| shell_docs | This page |
| lookup_help | Man pages, or `--help` if there is no man page |
| web_search | Search results from the web |

Turn off any you do not want:

```zsh
YOZSH_DISABLE_TOOLS=(scrollback web_search)
```

Turning off scrollback also turns off tasks with several steps.

**Your terminal output can contain passwords, tokens and other private data.**
yozsh does not remove them. Keep this in mind with cloud backends. If you
switch to a provider you trust less, run `yo --reset` first. Switching clears
the conversation, but the new provider can still ask for your scrollback.

Web searches leave your machine even when the model is local. Anthropic,
OpenAI and Codex use their own search. The other backends use the `ddgs`
command if you have it installed.

To read `--help`, yozsh has to run the program. It only does this for programs
in `/usr/bin` that came from your package manager, and it runs them in
Bubblewrap with no network and no access to your home folder. If Bubblewrap is
missing, it skips this step. Add `help_fallback` to `YOZSH_DISABLE_TOOLS` to
turn off only this part.

## Other settings

All of these start with `YOZSH_`.

| Name | Default | Meaning |
| --- | --- | --- |
| TIMEOUT | 30, or 45 for llama | Seconds to wait for each request or key command |
| MAX_TOKENS | 256, 512 for Anthropic or 2048 for OpenAI | Longest reply to allow |
| HISTORY_LIMIT | 10 | Past questions to remember. 0 turns memory off |
| CONTEXT_WINDOW | 200000 for Anthropic, 128000 for OpenAI and Codex, 8192 for others | How much text the model can handle, in tokens |
| COMPACTION_THRESHOLD_PCT | 50 | Summarize old conversation when it fills this much of the window. 0 turns this off |
| COMPACTION_OLD_PCT | 75 | How much of the old conversation to summarize |
| SUMMARY_MAX_TOKENS | 2048 | Longest summary to allow |
| MAX_TOOL_ROUNDS | 6 | Times the AI can ask for more information per request |
| MAX_DOC_LOOKUPS | 2 | Man page lookups per request |
| MAX_SEARCH_RESULTS | 5 | Results to ask ddgs for |
| SCROLLBACK_LINES | 1000 | Most lines of output to send |
| CONTEXT_CHARS | 12000 | Most characters of output to send |
| CONTINUATION_LINES | 200 | Most lines to send after each step of a longer task |
| MULTISTEP | 1 | Set to 0 to turn off tasks with several steps |
| SCROLLBACK_BYTES | 1048576 | Memory used to remember output, up to 256 MiB. 0 turns it off |

`YOZSH_SCROLLBACK_BYTES` is the only one that does not work from `.zshrc`.
yozsh needs it before it reads that file, so export it before starting the
shell.

## Scripts

In a script `yo` is a normal command, so quote your question. It prints one
line of JSON with `kind`, `text` and `explanation`. If it fails, it prints an
error and returns a nonzero status. It cannot see your scrollback there.

```zsh
builtin yo 'list large files' | jq -r .text
```

Use `builtin yo` like this to get JSON at the prompt too. Do not run the answer
without reading it.
