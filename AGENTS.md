# Agent instructions for working on yozsh

yozsh is zsh with a built-in `yo` command that sends a question to a language
model and places the suggested command on the prompt. Most of the code is in
`Yo/`. The changes to zsh itself are listed in
[development.md](Yo/docs/development.md#branches).

## Design goals

Use these goals, in this order, when weighing a tradeoff.

1. **The user runs every command.** The model suggests commands and requests
   tools. Nothing it suggests runs until the user presses Enter. A failed
   request never falls back to a different provider.
2. **The shell keeps working.** If the relay cannot start or a request fails,
   the user gets a normal zsh. The relay passes terminal bytes through
   unchanged, apart from its own sync marker.
3. **The patch to zsh stays small.** New code belongs in `Yo/`, which depends on
   zsh only through `Src/yo.c`. Avoid changing more zsh files, because each one
   must be carried through every rebase onto a new zsh release.
4. **Small resource footprint.** The relay handles every byte of terminal
   output, so it must not add latency, allocate in its loop or wake up while
   idle. Do not add threads or background daemons.
5. **Private by default.** Data is sent only to the backend the user selected.
   Keys never appear on a command line or in the environment of helper
   programs. Conversations are not written to disk.
6. **Linux first.** Keep each platform-specific call behind one function with
   a fallback, so other platforms can be added later.
7. **Configuration uses zsh parameters.** Do not add a config file format.

## Docs

State each fact in one place and link to it from elsewhere. Update the docs in
the same change as the code they describe.

| File | Contents |
| --- | --- |
| `README.md` | What yozsh is, building, installing and Yokit |
| `Yo/docs/usage.md` | Everything a user types, sets or should know about privacy |
| `Yo/docs/architecture.md` | How it works, and how it differs from yosh |
| `Yo/docs/development.md` | Tests, adding backends and tools, branches |
| `Yo/docs/TODO.md` | Planned work and known gaps |

The model reads `usage.md` through the `shell_docs` tool, so keep it accurate
and self-contained, without links to other files.

## Writing

These rules apply to documentation, code comments, test descriptions and commit messages. Apply them to the text you add or change.

- Use natural, idiomatic technical English. Avoid faux-plain or telegraphic phrasing. Keep it plain and concise.
- Do not replace standard technical terms (`determine`, `depend`, `become`, `return`, `specify`, `remove`, `request`) with vague everyday monosyllables (`says`, `lives`, `sits`, `goes`, `turns`, `answers`, `names`).
- Do not compress clauses into stubby nominalizations (`"its start"`, `"a job's end"`, `"the one before"`, `"the page asked for"`). Write "The relay's lifetime depends on how zsh exits", not "The relay lives as long as zsh's exit says".
- Avoid anthropomorphic verbs in code comments and docs (`say`, `tell`, `hear`, `know`, `forget`, `give`, `sees`, `cares`, `wants`, `thinks`, `remember`).
- Keep comments and test descriptions brief, direct and literal. Explain why, not what.

## Commits

- Write commits in the style of mitchellh. Do not use jargon, semicolons or em dashes.
- Explain simply what was done and why. Make the message human friendly and easy to understand.
- Include benchmarks if they are relevant. Do not run any for the commit message. Include only results that were already part of the handoff.
- Include references if necessary.
- Do not add a co-author.
- Do not push.

## Commands

See [development.md](Yo/docs/development.md#tests) for building and testing.
