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

## Build

yozsh runs on Linux. You need a C compiler, make, autoconf, the ncurses
headers, libcurl and cJSON. On Arch the last two are `curl` and `cjson`. On
Debian they are `libcurl4-openssl-dev` and `libcjson-dev`. You also need
`yodl` to build the zsh manuals.

```sh
Util/preconfig
./configure --prefix="$HOME/.local/yozsh" --program-prefix=yo
make -j4
```

To build plain zsh without `yo`, add `--disable-yo` to the configure line.

### Try it without installing

```sh
make MODDIR="$PWD/Yo/tests/Modules" install.modules
ZDOTDIR="$PWD/Yo/demo" ./Src/zsh -di
```

This starts a shell that ignores your `.zshrc`. Try `yo --config` first. It
works without an API key. To ask real questions, set up a backend inside that
shell:

```zsh
# Anthropic is the default. You can also export ANTHROPIC_API_KEY.
YOZSH_ANTHROPIC_API_KEY_CMD='pass show api/anthropic'

# Or use a llama.cpp server that is already running.
YOZSH_BACKEND=llama
YOZSH_LLAMA_URL=http://127.0.0.1:9931/v1
```

### Install

```sh
make install
~/.local/yozsh/bin/yozsh
```

This installs next to your system zsh and does not replace it. Always use
`make install` instead of copying the binary, because the shell also needs the
modules that were built with it.

### Terminal integration

Some terminals only turn on their shell integration if the shell is named
`zsh`. Kitty is one of them. Make a link with that name:

```sh
ln -s yozsh ~/.local/yozsh/bin/zsh
```

Then point your terminal at the link. In `kitty.conf`:

```
shell $HOME/.local/yozsh/bin/zsh
```

### zsh-autosuggestions

If you use zsh-autosuggestions, it will try to finish your questions as you
type them. To stop that, add this to your `.zshrc` after your autosuggestion
settings:

```zsh
source /path/to/yozsh/Yo/autosuggestions.zsh
```

This only affects lines that start with `yo`. Tab still works as usual.

## Yokit for stock Zsh

[Yokit](contrib/yokit.zsh) is a single file you source from your `.zshrc`. It
works with Anthropic (the default), OpenRouter, Codex and a local llama.cpp
router. You need `jq` and `timeout`, plus `curl` or a signed in `codex`
depending on the backend.

For Anthropic, set `ANTHROPIC_API_KEY` or save the key in `pass` as
`api/yokit-anthropic`. The other settings start with `YOKIT_` and are listed
at the top of the file.

Yokit does not remember past questions and cannot walk you through several
commands in a row. It can only read your scrollback in kitty, and you need
`allow_remote_control yes` in `kitty.conf`. When that is on, recent output is
sent with **every request** unless the backend is local. Set
`YOKIT_SCROLLBACK_LENGTH=0` to turn it off.

If you use both shells with the same `.zshrc`, only load Yokit when `yo` is
not built in. Put this after your keymap and autosuggestion settings, and
change the paths to match your checkout:

```zsh
if (( $+builtins[yo] )); then
  # Optional. Stops zsh-autosuggestions from suggesting text after yo.
  source ~/software/yozsh/Yo/autosuggestions.zsh
else
  source ~/software/yozsh/contrib/yokit.zsh
  # Yokit only sets up vi insert mode. For emacs mode, add:
  # bindkey -M emacs '^M' _yo_accept_line
  # bindkey -M emacs '^J' _yo_accept_line
fi
```

## More docs

- [Using yozsh](Yo/docs/usage.md) covers every setting.
- [How it works](Yo/docs/architecture.md) explains the design.
- [Development](Yo/docs/development.md) covers tests and adding backends.
- [Roadmap](Yo/docs/TODO.md) lists ideas and known gaps.
- The original zsh [README](README), [install notes](INSTALL) and
  [licence](LICENCE) are still here.
