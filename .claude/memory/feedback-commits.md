---
name: feedback-commits
description: Commit messages are a single line, no body
metadata:
  type: feedback
---

Write commit messages as one line, without a body or trailers.

**Why:** the owner said "avoid multiline commits" (2026-12-05).

**How to apply:** `git commit -m "<one line>"`, nothing more; CONTINUATION.md already rules out AI trailers.
