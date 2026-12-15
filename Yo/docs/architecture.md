# How yozsh works

## Why a fork

A plugin cannot see what other programs print, because they write straight to
the terminal. A wrapper around the shell could see it, but then you would have
two things to install and keep in sync. Building it into zsh gives us the
output, the prompt and the exit status in one place. The cost is a small patch
to zsh that we have to maintain.

If you do not need the output, [Yokit](../../README.md#yokit-for-stock-zsh)
works with stock zsh.

## Reading the terminal

```text
your terminal <--> relay <--> zsh and the programs you run
                     |              |
                     +-- recent output
```

When an interactive shell starts, yozsh splits into two processes. One is zsh.
The other is a small relay that sits between zsh and your terminal. It passes
everything through and keeps a copy of recent output in memory that both
processes share. Scripts and `zsh -c` do not use the relay. If the relay cannot
start, you get a normal shell. The code is in `Yo/pty.c`.

The relay only records output. Something you type is recorded only if the
terminal shows it, so hidden password prompts stay hidden. Colors, window
titles and full screen programs like vim are left out of the copy.

The copy is plain text and not a perfect picture of the screen. The output for
one command can also include your prompt or text from background jobs.

A fast command can finish before the relay has read its output. Before zsh
reads the copy, it sends a hidden marker through the terminal and waits up to
250 ms for the relay to see it. The relay removes the marker, so it never
reaches your screen.

Because of the relay, your shell has a different parent process than it would
in stock zsh.

## The prompt

When you press Enter, zsh checks whether the line starts with `yo`. If it does,
the line goes to the AI and not to the shell. That is why you do not need
quotes. This check is in `Src/Zle/zle_misc.c`. It only happens at the main
prompt, and it does not change your key bindings or Tab completion.

A suggested command is placed on the prompt without running it. When you press
Enter on a step marked **[awaiting result]**, yozsh remembers the line you ran.
At the next prompt, `Src/Zle/zle_main.c` sends that line, the exit status and
the output to the AI.

`Src/yo.c` connects zsh to the rest of the code, which lives in `Yo/` and knows
very little about zsh.

`Yo/autosuggestions.zsh` is optional. It stops zsh-autosuggestions from
suggesting text while you type a question. It does this with the plugin's own
ignore settings, so it does not touch Tab.

## A request from start to finish

1. `Yo/engine.c` reads the options and your current settings. It gets the API
   key only when it needs one.
2. It adds your recent conversation. Changing the backend, address or model
   starts a new conversation.
3. If the conversation is getting long, it asks the same backend to summarize
   the older part. If that fails, the conversation is left as it was.
4. `Yo/provider.c` sends the request in the format the backend expects.
5. If the AI asks for something like a man page, `Yo/tools.c` checks that the
   tool is allowed, gets the result and sends it back. This repeats until there
   is an answer or the limit is reached.
6. The answer is checked. A command must be one line, have an explanation and
   contain no control characters. Anything else is rejected.

Token counts are estimates. We assume four bytes per token.

## Safety

The AI never runs anything itself. It can suggest a command or ask for one of
the tools. A suggestion can still be harmful, so read it before you press
Enter.

When yozsh starts a program for a lookup or search, it first removes variables
like `ANTHROPIC_API_KEY`. Keys are not put on a command line, where other users
could see them. Codex runs in read only mode with its shell tool off.

Your own settings are trusted. That includes your `PATH`, the server addresses
and the commands that print your keys.

yozsh does not save the conversation to disk, but your questions do go in your
normal zsh history. A provider may keep what you send it.
