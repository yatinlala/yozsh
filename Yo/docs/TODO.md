# Roadmap

## Backend ideas

- **Claude Code CLI**: evaluate a noninteractive, structured-output adapter
  with the user's existing login. Verify that execution, file access,
  hooks, external servers and automatic session persistence can be controlled
  before enabling it. Reuse the existing tool dispatcher, cancellation and
  schema checks. Do not assume the Anthropic API key and CLI subscription
  are interchangeable.
- **Pi**: investigate its print/JSON or RPC transport, provider selection,
  extension loading and tool restrictions. Keep session ownership in yozsh.
  Test against a fake executable first, including cancellation and bad output.
- Track model support for forced tools, reasoning and native web search,
  especially OpenRouter routing and compatible servers. Consider cached
  context-window metadata where a provider can expose it reliably. Current
  windows are configurable estimates, not live model metadata.
- Add opt-in live smoke tests and a compatibility matrix for released CLIs,
  account tiers, llama.cpp templates and DDGS output formats.

## Terminal and portability

- Exercise real SSH, tmux, nested shells, long-running foreground jobs,
  shell suspension, hangups, full-screen programs and very large pastes on
  more hosts. The relay owns the outer tty; session-leader behavior and
  parent PID differ from stock Zsh. A killed relay cannot restore tty state.
- Improve the text approximation for complex cursor motion. Consider a
  synchronized end marker before prompt hooks for pending output intervals.
  Today a snapshot may include prompt or background-job bytes. Keep raw
  input out of the ring and don't build a full terminal emulator by default.
- Port openpty headers, shared counters and platform-specific isolation to
  BSD/macOS. The current implementation targets Linux. Ensure alternative
  installation/distribution paths include Yo sources and the embedded guide.
- Test static and shared-libzsh builds, non-GNU make and cross compilers;
  keep the unmodified-feature build usable with --disable-yo.

## Interaction and privacy

- Evaluate opt-in redaction and a preview of what tool data will be sent.
  Avoid misleading guarantees: secrets may be arbitrary terminal output.
- Improve native web citation rendering and display provider usage where
  available. Keep credentials out of diagnostics and history.
- Exercise more completion stacks (fzf-tab, custom accept-line chains,
  syntax highlighters), bracketed paste, Unicode and long multiline input.
- Consider richer manual indexing and non-Linux help isolation. Never fall
  back to executing an arbitrary command string.
- Keep the human review boundary: no autonomous execution of suggestions,
  no silent provider failover with private data and no mandatory new config
  file syntax.
