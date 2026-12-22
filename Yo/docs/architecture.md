# How yozsh works

## Why a fork

A plugin cannot read what other programs print, because they write directly to
the terminal. A wrapper around the shell could read it, but then there would be
two programs to install and keep in sync. Building the feature into zsh provides
access to the output, the prompt and the exit status in one place. The cost is
a small patch to zsh that has to be maintained.

If you do not need the output, [Yokit](../../README.md#yokit-for-stock-zsh)
works with stock zsh.

## Recording terminal output

```text
your terminal <--> PTY 1 <--> relay <--> PTY 2 <--> zsh and the programs it runs
                                |
                                +-- recent output, in memory shared with zsh
```

A PTY (pseudo-terminal) is a pair of connected devices. A program attached to
one end behaves as if it were attached to a real terminal, and the process
holding the other end reads everything the program prints.

Your terminal app creates PTY 1. When an interactive shell starts, yozsh
creates PTY 2 and forks. The parent process becomes the relay and stays on
PTY 1. The child becomes zsh and attaches to PTY 2. Programs started by zsh
inherit PTY 2. The relay copies bytes between the two PTYs unchanged and
stores a plain text copy of recent output in memory that zsh can read. The code
is in `Yo/pty.c`.

Scripts and `zsh -c` do not start the relay. If the relay cannot start, zsh
runs as a normal shell. Because of the relay, zsh has a different parent
process than it would in stock zsh.

The relay records only output. Escape sequences for colors, cursor movement and
window titles are skipped. Everything between a program's switch to the
alternate screen and its switch back is skipped, so full screen programs like
vim are excluded. When zsh reads the copy, it applies carriage returns and
backspaces, so a progress line that rewrites itself keeps only its final
version.

The copy is not an exact picture of the screen. The output of one command can
include your prompt or text from background jobs.

A fast command can exit before the relay has read all of its output. Before zsh
reads the copy, it writes a marker into PTY 2 and waits up to 250 ms for the
relay to read it. PTY 2 delivers bytes in order, so once the relay reaches the
marker, it has read everything written before it. The relay removes the marker
from the stream and records its number in shared memory, where zsh checks for
it.

The relay sleeps until there is work to do: output to copy, input from your
terminal, a window resize or zsh exiting. It detects the exit through a pidfd,
a file descriptor that becomes readable when zsh exits. On kernels older than
5.3, which do not support pidfds, it checks four times a second instead.

## How this differs from yosh

yosh also runs a relay, which it calls the pump, and shares a buffer of output
with the shell. The differences, as of yosh commit `c902297`:

| | yosh | yozsh |
| --- | --- | --- |
| Contents of the buffer | Every byte, including colors and full screen programs. Escape sequences are removed when the buffer is read, and only for some providers | Plain text, filtered as the output arrives. Full screen programs are excluded |
| Output of a command that just exited | Not checked, so the last lines can be missing | Synchronized with a marker, waiting up to 250 ms |
| Very large pastes | The relay blocks while writing input to the shell, so the relay and the program can each wait for the other indefinitely | The relay never blocks on input and keeps reading output |
| Reading the buffer during a write | A lock, so the relay can wait for the shell | A sequence counter, so only the shell retries and the relay never waits |

## The prompt

When you press Enter, zsh checks whether the line starts with `yo`. If it does,
the line is sent to the model instead of being run, which is why questions do
not need quotes. This check is in `Src/Zle/zle_misc.c`. It applies only at the
main prompt and does not change your key bindings or Tab completion.

When you press Enter on a step marked **[awaiting result]**, yozsh records the
line you ran. At the next prompt, `Src/Zle/zle_main.c` sends that line, its
exit status and its output to the model.

`Src/yo.c` connects zsh to the rest of the code in `Yo/`, which depends on zsh
only through that file.

## A request from start to finish

1. `Yo/engine.c` parses the options and reads your current settings. It reads
   the API key only when the request needs one.
2. It adds your recent conversation. Changing the backend, address or model
   starts a new conversation.
3. If the conversation is getting long, it requests a summary of the older
   part from the same backend. If that fails, the conversation is unchanged.
4. `Yo/provider.c` sends the request in the format the backend expects.
5. If the model requests a tool, such as a man page, `Yo/tools.c` checks that
   the tool is enabled, runs it and returns the result. This repeats until the
   model replies or the limit is reached.
6. The reply is validated. A command must be one line, include an explanation
   and contain no control characters. Anything else is rejected.

Token counts are estimates, assuming four bytes per token.
