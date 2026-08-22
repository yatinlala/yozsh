# Using yozsh

At the primary prompt, type `yo`, a space, and a **literal** request. Enter
submits it without interpreting quotes, globbing, `!`, pipes or substitutions.
Tab, history navigation, vi and Emacs editing use your usual ZLE bindings.
A command comes back in the editor, with a short explanation below it. Check
and edit it before pressing Enter to run it. Chat answers print in italic cyan;
the question goes into ordinary Zsh history. Errors leave your input editable.

```zsh
yo what's the difference between > and >>?
yo -b local find large files here
yo --backend=anthropic explain my last build error
yo -b openrouter -m vendor/model -- -what does this option mean?
yo --help
yo --backends
yo -b llama --config
yo --reset
```

Options before the request: `-b NAME`, `--backend NAME`, `--backend=NAME`,
`-m MODEL`, `--model MODEL`, `--model=MODEL`. Use `--` before a request
starting with a dash. Overrides apply to this request and its continuations.
`--config` prints operational settings, never retrieves credentials and does
not contact the provider. Informational commands print above a fresh, empty
prompt. `--reset` forgets the AI conversation and sets a new
scrollback boundary, not a secure memory wipe or a Zsh history deletion.

Outside ZLE, `yo` is a real builtin. Normal shell parsing applies: quote the
request. Success prints one JSON object (kind, text, explanation); failure
uses stderr and nonzero status. No editor continuations or scrollback in this
mode. At PS1 use `builtin yo 'question' | jq .` to explicitly use script mode.
Never eval a generated answer.

## Configuration

Set ordinary Zsh parameters in .zshrc; no export or special config parser
needed. Scalar settings also work as inherited environment variables.
Precedence is request flags, backend-specific settings, shared settings,
then defaults. Settings are read per request except the PTY allocation.

| YOZSH_BACKEND | Default model | API base / transport |
| --- | --- | --- |
| anthropic (default) | claude-haiku-4-5 | https://api.anthropic.com/v1 |
| openai | gpt-5.2 | https://api.openai.com/v1 |
| openrouter | qwen/qwen3.5-35b-a3b | https://openrouter.ai/api/v1 |
| llama (alias local) | discover | http://127.0.0.1:9931/v1 |
| compatible | discover | set YOZSH_COMPATIBLE_URL |
| codex | gpt-5.6-luna | codex exec with ChatGPT login |

For a backend B (uppercase, use LLAMA for local), set `YOZSH_B_MODEL`,
`YOZSH_B_TIMEOUT`, `YOZSH_B_MAX_TOKENS` or `YOZSH_B_CONTEXT_WINDOW`.
`YOZSH_B_URL` is an HTTP(S) API **base**, including any version prefix.
The client appends /messages (Anthropic), /responses (OpenAI) or
/chat/completions (OpenRouter, llama and compatible). Trust the endpoint:
it receives your key and request. Use HTTPS outside loopback.
Without a configured model, llama and compatible query /models. One model
is chosen automatically; otherwise specify one of the listed IDs. The
server must support tool calls. No model is downloaded or started by Zsh.
For existing Yokit setups, a local model file path is resolved to its
matching router alias under `${LLMS:-$HOME/.local/share/llms}/router`
(`NAME.gguf` or `NAME/model.gguf`, symlinks supported). Prefer served IDs.
YOZSH_SYSTEM_PROMPT appends a custom instruction to the default guidance;
YOZSH_B_SYSTEM_PROMPT takes precedence for one backend. Neither changes
the dispatcher's tool permissions.

HTTP authentication uses `B_API_KEY` first, otherwise the first line of
stdout from the trusted Zsh command in `YOZSH_B_API_KEY_CMD`. Keys are
optional for llama and compatible. Keep secrets out of shell history.
The command runs on demand in a child with stdin disconnected. Do not
populate command settings from untrusted directories or model output.

```zsh
YOZSH_BACKEND=anthropic
YOZSH_ANTHROPIC_API_KEY_CMD='pass show api/yokit-anthropic'
YOZSH_OPENROUTER_API_KEY_CMD='pass show api/yokit-openrouter'
YOZSH_OPENROUTER_PROVIDER=deepinfra   # default auto; named route pins, no fallback
YOZSH_LLAMA_URL=http://127.0.0.1:8081/v1
YOZSH_LLAMA_MODEL=gemma-12b-qat
```

Codex uses an installed, signed-in CLI, not an OpenAI API key. Run
`codex login` separately. YOZSH_CODEX_REASONING defaults to low,
YOZSH_CODEX_SERVICE_TIER to default (fast is opt-in), and
YOZSH_CODEX_LAUNCHER to codex or xdg-launch when the corresponding
`codex='xdg-launch codex'` alias is detected. The CLI controls output length;
HTTP token limits do not constrain it. The model, feature flags and service
tier must be supported by your installation/account.

## Context and tools

The assistant can ask for recent terminal output, its own manual, installed
documentation or web results. Terminal text is not attached unconditionally.
A suggestion marked **[awaiting result]** is different: after you run it,
the next prompt automatically submits the edited command, exit status and
recent terminal output for the next step. Each new command still needs Enter.
Ctrl-C, clearing the suggestion, or a new yo request cancels the sequence.

```zsh
YOZSH_DISABLE_TOOLS=(scrollback web_search)  # example, default empty
```

A comma- or space-separated scalar works too. Available names:

* scrollback: disable model access to the ring and automatic continuations.
* shell_docs: disable this embedded guide.
* lookup_help: disable manual pages and the fallback. To disable just the
  latter, use help_fallback. It requires a package-owned /usr/bin program,
  a supported package manager and Bubblewrap; there is no unsandboxed retry.
* web_search: disable native web search/fetch and external search. Anthropic,
  OpenAI and Codex use provider tools. Others can use the optional ddgs CLI.
  Search sends queries outside the machine, even with local inference.

Treat terminal output as potentially sensitive. Output can include tokens,
prompts and background jobs. Local and remote models can request scrollback.
Switching providers clears replay history, **not** the terminal ring. Reset
before switching to a less trusted provider, or disable scrollback. A model's
answer may repeat context in subsequent turns. No context filter guarantees
redaction. Ordinary shell history and provider retention are separate.

## Runtime tuning

All names below have a YOZSH_ prefix. Defaults are not hard-coded limits.

| Suffix | Default | Meaning |
| --- | --- | --- |
| TIMEOUT | 30 (llama 45) | seconds per transport call or key command |
| MAX_TOKENS | 256 (OpenAI 2048) | HTTP output budget per inference |
| HISTORY_LIMIT | 10 | exchanges kept in shell memory; 0 disables replay |
| CONTEXT_WINDOW | 200000 Anthropic, 128000 OpenAI/Codex, 8192 others | estimated model capacity; set to your actual model |
| COMPACTION_THRESHOLD_PCT | 50 | summarize when estimated request exceeds this percentage; 0 disables |
| COMPACTION_OLD_PCT | 75 | approximate share of old history to summarize, in whole exchanges |
| SUMMARY_MAX_TOKENS | 2048 | separate HTTP summarization output budget |
| MAX_TOOL_ROUNDS | 6 | additional local tool round trips per request |
| MAX_DOC_LOOKUPS | 2 | installed documentation calls per request |
| MAX_SEARCH_RESULTS | 5 | results requested from ddgs |
| SCROLLBACK_LINES | 1000 | maximum lines per terminal request |
| CONTEXT_CHARS | 12000 | cap per terminal excerpt, in characters |
| CONTINUATION_LINES | 200 | continuation line cap, also limited by SCROLLBACK_LINES |
| MULTISTEP | 1 | set 0 to disable automatic follow-ups |
| SCROLLBACK_BYTES | 1048576 | shared ring size, 0 disables PTY, maximum 256 MiB |

**Startup exception:** export YOZSH_SCROLLBACK_BYTES in the parent process
before launching yozsh. Terminal setup precedes .zshrc so job control and
startup scripts see the same terminal. Zero lines or characters also disable
terminal requests and continuations, without removing the running relay.
