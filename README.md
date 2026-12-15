# yozsh

A shameless port of Filip Pizlo's [yosh](https://github.com/pizlonator/yosh)
for zsh.

yozsh is a fork of zsh w/ an LLM integration.

```console
% yo what's the difference between > and >>?
% yo find all files larger than 100 MB here
% yo -b local explain the last error
% yo -b codex help me work through the build failure
```
`yo` can read your scrollback, search the web, and check man pages. It answers
your questions or places a command directly on your prompt for you to edit or run.

Use `-b` to pick a backend for one request, and `yo --config` to see your
current settings. Set your defaults in `.zshrc`:

```zsh
YOZSH_BACKEND=openrouter   # or anthropic (default), openai, codex, local, compatible
YOZSH_OPENROUTER_API_KEY_CMD='pass show api/openrouter'   # or set OPENROUTER_API_KEY
YOZSH_OPENROUTER_MODEL=qwen/qwen4-35b-a3b   # optional
```

See the [full list of settings](Yo/docs/usage.md#configuration).

Be aware that using yozsh might send sensitive data to a cloud LLM provider.
Read [usage.md](Yo/docs/usage.md) for more.

> [!NOTE]
> Don't want to change your shell? [Yokit](#yokit-for-stock-zsh) brings
> `yo` to stock zsh. yokit in the kitty terminal can read your scrollback,
> producing a comparable experience with a stock shell.

## Build and try without installing

Initial target: Linux, a C11 compiler, GNU Make, Autoconf, normal Zsh build
dependencies (including terminal headers), libcurl and cJSON development
headers. For example, libcurl4-openssl-dev and libcjson-dev on Debian, curl
and cjson on Arch. Yodl builds the upstream manuals. No Python is needed to
run yozsh itself.

From a clean checkout:

```sh
Util/preconfig
./configure --prefix="$HOME/.local/yozsh" --program-prefix=yo
make -j4
make MODDIR="$PWD/Yo/tests/Modules" install.modules
ZDOTDIR="$PWD/Yo/demo" ./Src/zsh -di
```

The last line starts an isolated shell using the matching build-tree
modules, not the user's .zshrc. Try `yo --config` without any credentials.
For real questions, set one of these **inside the demo shell**:

```zsh
# Anthropic (default), or use an existing ANTHROPIC_API_KEY
YOZSH_ANTHROPIC_API_KEY_CMD='pass show api/anthropic'

# Alternatively, a running llama.cpp server; /v1/models discovers one model
YOZSH_BACKEND=llama
YOZSH_LLAMA_URL=http://127.0.0.1:9931/v1
```

OpenAI, OpenRouter, the signed-in Codex CLI and generic Chat Completions
servers are supported too. [All backends and settings](Yo/docs/usage.md).

For an installed build, with the prefix and program prefix above, run
`make install` and use `$HOME/.local/yozsh/bin/yozsh`. The build-tree
executable is still `Src/zsh`. Install the matching modules, **not just
the binary**. Check your configure prefix before installing an existing
checkout. No need to replace your system shell. Use `./configure --disable-yo`
to build without the assistant and its dependencies.

## Yokit for stock Zsh

[Yokit](contrib/yokit.zsh) is a standalone ZLE widget. It supports Anthropic
(default), OpenRouter, Codex and a local llama-router. It needs `jq` and
`timeout`, plus `curl` for HTTP backends or a signed-in `codex` CLI for Codex.
Use `YOKIT_*` settings, not the fork's `YOZSH_*` parameters. For Anthropic,
set `ANTHROPIC_API_KEY` or store the key in `pass` at `api/yokit-anthropic`.

Unlike the fork, Yokit has no PTY relay, conversation memory or multi-step
continuations. If Kitty remote control is available, Yokit includes recent
terminal output in **every non-local request**. Set
`YOKIT_SCROLLBACK_LENGTH=0` to disable that. It works without Kitty if you
don't need terminal context.

For a shared `.zshrc`, load Yokit only when the native builtin is absent.
Otherwise the widget can intercept Enter before the fork does. Adjust the
checkout path and place this after your keymap and autosuggestion settings:

```zsh
if (( $+builtins[yo] )); then
  # Optional: silence zsh-autosuggestions for yo without changing Tab.
  source ~/software/yozsh/Yo/autosuggestions.zsh
else
  source ~/software/yozsh/contrib/yokit.zsh
  # Yokit binds Enter and Ctrl-J in vi insert mode. For Emacs mode add:
  # bindkey -M emacs '^M' _yo_accept_line
  # bindkey -M emacs '^J' _yo_accept_line
fi
```

`whence -w yo` should report a function on stock Zsh and a builtin in the
fork. Try `yo -b codex explain this error` to override the backend once.

## Project guide

- [User manual and runtime parameters](Yo/docs/usage.md) — also embedded for shell_docs
- [Architecture and rationale](Yo/docs/architecture.md) — PTY, ZLE, model loop and source map
- [Tests and backend development](Yo/docs/development.md)
- [Roadmap and limitations](Yo/docs/TODO.md)
- [Upstream Zsh README](README), [installation notes](INSTALL) and [licence](LICENCE)
