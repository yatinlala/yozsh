# Development and testing

Use the [clean build instructions](../../README.md). A stock ZLE module can
load into some builds without exposing the new widget behavior; always use
the matching modules. Rerun the module staging step after rebuilding ZLE.

## Offline checks

Run from the checkout root after building:

```sh
make MODDIR="$PWD/Yo/tests/Modules" install.modules
cc -Wall -Wextra -o /tmp/yo-ring-test Yo/tests/ring.c -lutil
/tmp/yo-ring-test
Src/zsh -f Yo/tests/suggestions.zsh
python3 -B Yo/tests/test_editor.py -v
python3 -B Yo/tests/test_http.py -v
make check
```

The ring test covers fragmented control sequences, alternate screens, CR,
UTF-8 truncation, reset and wrapping. The Zsh test checks how the plugin
matches ignore patterns. The editor suite starts isolated Zsh processes
under real PTYs and places a fake Codex CLI in a temporary PATH. It tests
literal input, review before execution, vi/Emacs, file and custom Tab,
continuations after editing, scrollback/reset, cancellation, resize and exit
status. The HTTP suite starts loopback-only servers with synthetic credentials
and controlled replies. It exercises the libcurl wire formats, tool replay,
configuration, discovery, route pinning, aliases and compaction. Python's
standard library is sufficient. No test needs a paid key or provider account.

Run upstream tests from a controlling terminal. In a headless Linux environment
with util-linux script, use:

```sh
script -qec 'stty rows 24 cols 80; make check' /dev/null
```

A headless invocation without a controlling terminal can put prompt markers
into captured stderr and fail unrelated history/alias tests. Zsh's own test
harness removes Test/Modules when done, hence our separate staging directory.
For a no-assistant check, use a separate clean tree with
`Util/preconfig && ./configure --disable-yo && make` and confirm
`Src/zsh -fc 'whence yo'` exits 1. Do not replace an existing installation to test.

## Extending the fork

- **Backend:** register a name, parameter prefix, model, endpoint and API
  family in Yo/engine.c. Reuse an existing encoder/decoder if the protocol
  matches. For a new CLI, implement inference in Yo/provider.c: consume
  system + dialogue, return exactly one normalized name/args object, keep
  CLI-specific configuration and authentication out of ZLE. Never accept
  a model-provided executable. Supply an independent no-tools summary path.
- **Tool:** add a schema and matching capability check in Yo/tools.c and
  teach the common prompt when to request it. Validate argument types,
  constrain resources and enforce disablement at dispatch as well as in
  the advertised schema. Add tests for a fabricated disabled call.
- **Runtime setting:** use the setting helpers in Yo/engine.c, check bounds
  and document the default and scope in usage.md. That file becomes
  Src/yo_manual.h at build time. Don't edit the generated header.
- **Branches:** yozsh holds the fork: our commits on top of the stable tag
  zsh-5.9.2. master only mirrors upstream's development branch; never
  commit to it. Building on a release keeps familiar behavior, such as
  EDITOR=nvim selecting vi mode, and avoids debugging unreleased ZLE
  changes. Move only to a newer stable tag, e.g.
  `git rebase --onto zsh-X.Y zsh-5.9.2 yozsh`, and update this note.
- **Upstream sync:** concentrate review on configure.ac, Src/Makefile.in,
  Src/zsh.mdd, the startup and builtin hooks, and the two ZLE integration
  files. Keep assistant internals out of the general lexer and completion
  engine. Run both build variants and the tests above after rebasing.

Live-provider testing is separate. Use disposable, non-sensitive terminal
content, check provider billing, then exercise chat, suggestions, a manual
lookup, a search with citations and a cancelled request. A mock transport
test does not establish model access, pricing, reasoning support, CLI flag
compatibility or web-tool availability on a particular account.
