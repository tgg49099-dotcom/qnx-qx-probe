# Codex first drafts

Exact model identifier requested and accepted by Codex: `gpt-6.2-sol`.
Date: 2026-12-01 UTC. 20 of 24 prompts yielded a completed response in one turn
with zero observed tool events.

Each frozen prompt was submitted once to an ephemeral Codex CLI session, using
an empty working directory and no repository context in the prompt. Shell
tools, agent delegation, and web search were disabled. The common developer
instruction requested an answer from memory with C source only. No compiler,
QEMU, PROBE or earlier draft output was supplied. Each C file stores the exact
completed message text as UTF-8 bytes. The event audit and source hashes are
alongside the files. Earlier same-session development files are archived
separately and excluded from this cohort.
