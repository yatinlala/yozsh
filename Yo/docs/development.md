# Development

Build the shell with the steps in the [README](../../README.md#build) first.

## Tests

Run these from the top of the checkout:

```sh
make MODDIR="$PWD/Yo/tests/Modules" install.modules
cc -Wall -Wextra -o /tmp/yo-ring-test Yo/tests/ring.c -lutil
/tmp/yo-ring-test
Src/zsh -f Yo/tests/suggestions.zsh
python3 -B Yo/tests/test_editor.py -v
python3 -B Yo/tests/test_http.py -v
make check
```

Run the first line again after every rebuild. The tests need modules that
match the shell, and stale modules load without any warning.

| Test | What it checks |
| --- | --- |
| ring.c | Recording terminal output |
| suggestions.zsh | The autosuggestions settings |
| test_editor.py | The prompt, using a real terminal and a fake codex |
| test_http.py | Each HTTP backend, using a fake local server |
| make check | The normal zsh tests |

None of them need an API key or cost money.

`make check` needs a terminal. Without one, for example in CI, use:

```sh
script -qec 'stty rows 24 cols 80; make check' /dev/null
```

Also check, in a separate checkout, that zsh still builds without `yo`:

```sh
Util/preconfig && ./configure --disable-yo && make
Src/zsh -fc 'whence yo'    # should print nothing and return 1
```

The fake servers cannot show whether a real provider works. Before a release,
try a question, a suggestion, a man page lookup, a web search and a cancelled
request with a real account, in a terminal with nothing private in it.

## Adding features

**A backend.** Add it to the list in `Yo/engine.c`. If it uses the same API as
an existing backend, that may be enough. Otherwise, add the request format to
`Yo/provider.c`. The backend must also be able to summarize a conversation
without tools.

**A tool.** Add it to `Yo/tools.c` and describe it in the system prompt in
`Yo/engine.c`. Validate the arguments the model sends. Check that the tool is
enabled when it is called, not only when it is offered, and add a test that
calls it while it is disabled.

**A setting.** Read it with the helpers in `Yo/engine.c`, give it sensible
limits and document it in `usage.md`. That file is compiled into the shell, and
the model reads it through the `shell_docs` tool.

## Branches

`yozsh` is the main branch. It holds our commits on top of the zsh 5.9.2
release. `master` mirrors the zsh development branch, so do not commit to it.

We build on releases because the development branch changes the shell's
behavior. For example, it no longer enables vi mode when `EDITOR` is nvim.

To move to a newer release:

```sh
git rebase --onto zsh-X.Y zsh-5.9.2 yozsh
```

Then run all the tests and update the version on this page. These are the zsh
files we change, so conflicts appear there:

- `configure.ac`
- `Src/Makefile.in`
- `Src/zsh.mdd`
- `Src/init.c`
- `Src/builtin.c`
- `Src/Zle/zle_main.c`
- `Src/Zle/zle_misc.c`
