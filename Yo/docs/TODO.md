# Roadmap

## Backends

- Add Claude Code, using the login you already have. First we need to know that
  we can stop it from running commands, editing files and saving sessions.
- Add Pi. Find out how to limit its tools and get structured replies from it.
- Keep track of which models support tool calls and web search, especially on
  OpenRouter.
- Get the size of the context window from the provider when it offers one. The
  defaults are guesses.
- Add optional tests that use real accounts.

## Terminal

- Test more with SSH, tmux, nested shells, full screen programs, suspended
  shells and very large pastes.
- Leave the prompt and background jobs out of the output we send after a
  command.
- Handle programs that move the cursor around better. We do not want to write a
  whole terminal emulator for this.
- If the relay is killed, the terminal is not restored. See if we can fix that.
- Support macOS and BSD.
- Test static builds, other versions of make and cross compiling.

## Using it

- Show what will be sent before sending it, and offer to hide secrets. We have
  to be clear that this cannot catch everything.
- Show links from web searches more clearly.
- Show how many tokens a request used, when the provider tells us.
- Test with more plugins, such as fzf-tab and syntax highlighters.
- Test pasted text, Unicode and long questions more.
- Support sandboxed `--help` lookups outside Linux.

## Things we will not do

- Run a suggestion without you pressing Enter.
- Send your data to a different provider when one fails.
- Require a new config file format.
