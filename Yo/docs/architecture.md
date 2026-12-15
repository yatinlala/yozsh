# Architecture and rationale

## Where the fork starts

The two references solved different problems. [Yokit](../../contrib/yokit.zsh)
remains available as a [standalone alternative for stock Zsh](../../README.md#yokit-for-stock-zsh).
Its ZLE widget handles literal questions, editable suggestions,
JSON for scripts, CLI authentication, a llama router and constrained
manual lookup. It uses Kitty remote control for optional terminal output.
Yosh (the Bash/Readline fork) instead put a pseudo-terminal below the shell
and let the model request context, remember exchanges, compact history and
guide a sequence of commands. This implementation uses those ideas, not a
copy of Readline, a vendored Bash or a dependency on either checkout.

A plugin can handle the editing UI but cannot generally read output written
by arbitrary child processes directly to the terminal. A ring inside a
builtin alone cannot fix that. A separate PTY wrapper plus a plugin would
work but would need its own installation, lifecycle and context protocol.
The fork gives us startup, the command line, exit status and prompt lifecycle
in one build. In return we own a small upstream patch and a PTY relay.

## Terminal path

```text
real tty <--> relay parent <--> PTY master/slave <--> Zsh and foreground jobs
                    |                                  |
                    +---- shared bounded output ring --+
```

* After option parsing, before init_io, Src/init.c checks for an interactive
  ZLE session in native emulation, without a script, -c or privileged mode.
  Yo/pty.c requires the foreground terminal on stdin, stdout and stderr.
  Redirections or setup failure before fork leave ordinary Zsh usable.
* The parent owns the original tty, uses raw mode and relays bytes. The
  child becomes session leader, acquires the slave as its controlling tty
  and continues Zsh initialization. Job control and echo are handled on
  the slave. The relay propagates window size, restores terminal settings
  on normal teardown and propagates the shell's exit status.
* Only output enters the ring. Input is not separately logged; echoed input
  is output. An incremental state machine suppresses ANSI/OSC strings and
  alternate-screen redraws **in the capture copy only**. The real tty gets
  unmodified bytes, except for our own barriers. A fast command can finish
  before the relay reads its output, so marks and snapshots first send a
  private barrier through the PTY and wait up to 250 ms for the relay to
  acknowledge and remove it. A sequence counter protects snapshots against wrapping
  during a copy. Snapshots handle CR updates, backspaces, line and UTF-8
  boundaries. This is not a terminal emulator or a secret-redaction engine.
* A model normally gets a request and working directory, **not** the last
  screen by default. A scrollback call fetches a bounded excerpt. A pending
  step instead records the ring position on acceptance and reads from that
  position at the next prompt. This is a terminal interval, not isolated
  command stdout: prompt hooks, background output and redraws may appear.
* The relay and shell have distinct PIDs. PTY sizing is the only startup-only
  tuning parameter. The parent cannot read changes in the child's .zshrc.
  Byte capacity zero skips the relay. Disabling the tool later instead
  prevents serving that data, and also disables continuations.

## Editor path

The `yo` builtin entry lives in Src/builtin.c. Src/yo.c converts between
metafied Zsh strings and plain engine strings, reads parameters, bridges
credential commands, preserves shell status and appends chat queries to
history. Internally the engine uses malloc/free and cJSON; ZLE receives
heap-owned metafied copies, not pointers into a response tree.

Src/Zle/zle_misc.c intercepts only a leading `yo` word in native
accept-line at PS1. No lexer changes, keybindings or completion widgets.
This is why apostrophes, globs, ! and command substitutions in the question
are data. Other words, secondary prompts and vared pass through. In
scripts, use a quoted builtin argument: scripts still use the Zsh parser.

The command response goes through setline and showmsg; the widget returns
without marking the line done. Chat prints above a blank buffer. Invalid
replies and errors leave the request editable. Src/Zle/zle_main.c checks
for an accepted suggestion after the finish hook and resumes pending work
at the next primary prompt. It uses the actual edited line and the status
saved before ZLE startup hooks. An abort, an emptied buffer or a new yo
request cancels the previous suggestion. No result is evaluated as code.

Auto **suggestions** and explicit **completion** are separate. The optional
autosuggestions.zsh extends both history and completion ignore patterns
for zsh-users/zsh-autosuggestions. Suppressing POSTDISPLAY on every
keystroke would break unrelated plugins. Similarly, replacing Tab would
break fzf-tab and user widgets. The native builtin lets syntax highlighters
recognize the name normally.

## Request loop

1. Yo/engine.c parses leading options only, resolves model/backend overrides
   and reads current settings. The API key is fetched lazily. Only an
   explicitly configured, trusted credential command invokes Zsh; a
   model-supplied lookup never becomes a shell command.
2. Conversation scope is backend + base URL + model. A switch drops the
   previous replay buffer. The current working directory accompanies each
   new request. Tool results live only for the current turn, not in the
   replayed conversation. Ordinary suggestions record acceptance/change;
   edited text is sent on automatic continuation only.
3. Approximate tokens from serialized dialogue, prompt and question (about
   four bytes/token). Over the configured threshold, select whole old
   exchanges by size and send a tool-free summarization request to the same
   backend. On success replace that prefix with one summary exchange, keep
   recent exchanges verbatim. Failure leaves the original intact. An
   interrupt cancels the operation rather than starting another inference.
   A separate exchange-count cap bounds replay even below the threshold.
4. Yo/provider.c converts common messages and tool schemas to Anthropic
   Messages, OpenAI Responses, Chat Completions or a Codex CLI schema. Tool
   IDs and Responses reasoning items survive the current lookup round.
   Completed exchanges replay as text; stale terminal snapshots aren't
   treated as a live screen. A plain text response is chat, never a command.
5. Yo/tools.c advertises capabilities and checks them again on dispatch.
   A read-only lookup returns data for the next inference. A final chat or
   command ends the loop. Multiple local calls in one response, unknown
   tools and excessive rounds fail closed. Command text must be nonempty,
   single-line, free of terminal controls, and accompanied by an explanation.
6. Only a reviewed pending suggestion can schedule another turn. That
   continuation preserves one-shot backend/model choices. A changed endpoint
   cancels the continuation. There is no model-facing general exec tool.

## Trust and dependencies

HTTP uses libcurl directly with bounded bodies, timeouts, no redirects
and an interrupt callback. Credentials are not curl process arguments.
Codex is invoked in read-only ephemeral mode with a temporary schema,
ChatGPT login, shell tool disabled and web access following tool policy.
TCP endpoints, CLI binaries, PATH, shell startup and key commands are
trusted user configuration. Review what providers and CLI versions actually
support before relying on them. CLI input passes via an anonymous temporary
file, not argv. Do not assume the operating system, a provider or Zsh
history never persists data.

The documentation fallback tries man first, then a package-owned /usr/bin
binary inside Bubblewrap without home or network. It refuses an unisolated
retry. The local ddgs fallback still performs external searches; it is used
when the backend lacks the native capability, not as an automatic retry of
a failed provider request. All tool content is untrusted model context.
A suggested command can still be harmful. Read it before pressing Enter.
