# Roadmap

## Backends

- Add Claude Code, using the existing login. First confirm that it can be
  prevented from running commands, editing files and saving sessions.
- Add Pi. Find out how to restrict its tools and get structured replies from it.
- Track which models support tool calls and web search, especially on
  OpenRouter.
- Read the context window size from the provider when it is available. The
  defaults are estimates.
- Add optional tests that use real accounts.

## Terminal

- Test more with SSH, tmux, nested shells, full screen programs, suspended
  shells and very large pastes.
- Exclude the prompt and background jobs from the output sent after a command.
- Handle programs that move the cursor more accurately, without writing a full
  terminal emulator.
- Restore the terminal if the relay is killed.
- Support macOS and BSD.
- Test static builds, other versions of make and cross compiling.

## Usage

- Show what will be sent before sending it, and offer to redact secrets. Make
  clear that this cannot catch everything.
- Display links from web searches more clearly.
- Show how many tokens a request used, when the provider reports it.
- Test with more plugins, such as fzf-tab and syntax highlighters.
- Test pasted text, Unicode and long questions more.
- Support sandboxed `--help` lookups outside Linux.
