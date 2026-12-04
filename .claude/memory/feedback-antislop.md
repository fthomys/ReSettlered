---
name: feedback-antislop
description: Load the antislop skills (core + copywriting) before writing code, comments or docs in this project
metadata:
  type: feedback
---

Load `antislop` and `antislop-copywriting` via Skill before writing or editing code, comments or docs, in every session, mode DURING. The mode was picked for a session and is not saved in ~/.config/antislop/settings.json, so a new session asks again unless it is saved there.

**Why:** the owner wants code and docs that are worth reading: comments that explain, plain prose, no filler.

**How to apply:** comments explain non-obvious reasons only (DOS/x86 quirks, why a heuristic exists); no em dashes; README and docs plain and factual. The antislop-code skill is not installed here; it comes with the antislop release and is never downloaded by the agent.
