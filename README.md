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
`yo` can read your scrollback, search the web and look up man
pages. It replies with text, or places a command on your prompt for you to edit
or run. It works with Anthropic, OpenAI, OpenRouter, Codex and local models.

yozsh can send private data from your terminal to a cloud provider. Read
[Privacy and safety](Yo/docs/usage.md#privacy-and-safety) before you use it.

> [!NOTE]
> If you'd prefer to keep your current shell, check out
> [Yokit](#yokit-for-stock-zsh), which adds similar features to stock zsh.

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

This starts a shell that ignores your `.zshrc`. `yo --config` works without an
API key. To send real questions, configure a backend in that shell:

```zsh
# Anthropic is the default. You can also export ANTHROPIC_API_KEY.
YOZSH_ANTHROPIC_API_KEY_CMD='pass show api/anthropic'

# Or use a llama.cpp server that is already running.
YOZSH_BACKEND=llama
YOZSH_LLAMA_URL=http://127.0.0.1:9931/v1
```

Put the same lines in your `.zshrc` once you install. All settings are listed
in [usage.md](Yo/docs/usage.md#configuration).

### Install

```sh
make install
~/.local/yozsh/bin/yozsh
```

This installs alongside your system zsh without replacing it. Always use
`make install` instead of copying the binary, because the shell also needs the
modules built with it.

### Terminal integration

Some terminals, including kitty, enable their shell integration only if the
shell is named `zsh`. Create a link with that name:

```sh
ln -s yozsh ~/.local/yozsh/bin/zsh
```

Then point your terminal at the link. In `kitty.conf`:

```
shell $HOME/.local/yozsh/bin/zsh
```

### zsh-autosuggestions

You may wish to disable zsh-autosuggestions when typing a prompt to `yo`.
Add this to your `.zshrc` after your autosuggestion settings:

```zsh
source /path/to/yozsh/Yo/autosuggestions.zsh
```

## Yokit for stock zsh

[Yokit](contrib/yokit.zsh) is a single file you source from your `.zshrc`. It
supports Anthropic (the default), OpenRouter, Codex and a local llama.cpp
router. It requires `jq` and `timeout`, plus `curl` or a signed-in `codex`,
depending on the backend.

For Anthropic, set `ANTHROPIC_API_KEY` or save the key in `pass` as
`api/yokit-anthropic`. The other settings start with `YOKIT_` and are listed
at the top of the file.

Yokit keeps no conversation history and does not support tasks with several
steps. It can read recent terminal output only in kitty, with
`allow_remote_control yes` in `kitty.conf`. When that is enabled, recent output
is sent with **every request** unless the backend is local. Set
`YOKIT_SCROLLBACK_LENGTH=0` to disable it.

If both shells share a `.zshrc`, load Yokit only when `yo` is not built in.
Put this after your keymap and autosuggestion settings, and adjust the paths to
match your checkout:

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

- [Using yozsh](Yo/docs/usage.md): options, settings, privacy and scripts
- [How it works](Yo/docs/architecture.md): the relay, the prompt and the request flow, and differences from yosh
- [Development](Yo/docs/development.md): tests, adding backends and tools, and branches
- [Roadmap](Yo/docs/TODO.md): planned work and known gaps
- The original zsh [README](README), [install notes](INSTALL) and
  [licence](LICENCE) are still here.
