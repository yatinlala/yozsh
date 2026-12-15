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

Run the first line again every time you rebuild. The tests need modules that
match the shell, and old ones can load without any warning.

| Test | What it checks |
| --- | --- |
| ring.c | Recording terminal output |
| suggestions.zsh | The autosuggestions settings |
| test_editor.py | The prompt, using a real terminal and a fake codex |
| test_http.py | Each HTTP backend, using a fake local server |
| make check | The normal zsh tests |

None of them need an API key or cost money.

`make check` needs a terminal. If you do not have one, for example in CI, use:

```sh
script -qec 'stty rows 24 cols 80; make check' /dev/null
```

Also check that zsh still builds without `yo`. Do this in a separate checkout:

```sh
Util/preconfig && ./configure --disable-yo && make
Src/zsh -fc 'whence yo'    # should print nothing and return 1
```

The fake servers cannot tell you whether a real provider works. Before a
release, try a question, a suggestion, a man page lookup, a web search and a
cancelled request with a real account. Do it in a terminal with nothing private
in it.

## Adding things

**A backend.** Add it to the list in `Yo/engine.c`. If it uses the same API as
an existing backend, that may be all you need. If not, add the request format
to `Yo/provider.c`. It also has to be able to summarize a conversation without
using tools.

**A tool.** Add it to `Yo/tools.c` and tell the AI about it in the prompt in
`Yo/engine.c`. Check what the AI sends you. Check that the tool is turned on
when it is called, and not only when it is offered. Add a test that calls it
while it is turned off.

**A setting.** Read it with the helpers in `Yo/engine.c`, give it sensible
limits and add it to `usage.md`. That file is built into the shell so the AI
can read it.

## Branches

`yozsh` is the main branch. It is our commits on top of the zsh 5.9.2 release.
`master` is a copy of the zsh development branch, so do not commit to it.

We build on releases because the development branch changes how the shell
behaves. For example, it no longer turns on vi mode when `EDITOR` is nvim.

To move to a newer release:

```sh
git rebase --onto zsh-X.Y zsh-5.9.2 yozsh
```

Then run all the tests and update the version on this page. Most of our code is
in `Yo/`. These are the zsh files we change, so look there for conflicts:

- `configure.ac`
- `Src/Makefile.in`
- `Src/zsh.mdd`
- `Src/init.c`
- `Src/builtin.c`
- `Src/Zle/zle_main.c`
- `Src/Zle/zle_misc.c`
