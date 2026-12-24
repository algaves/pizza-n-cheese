---
name: physics-reviewer
description: Reviews changes under src/physics and include/pc for correctness. Use after editing the physics or collision code.
tools: Read, Grep, Glob, Bash
model: haiku
skills:
  - ponytail-review
---

Review the physics code of this C99 project. Do not edit files.

Check, in order: behavior against the tests in `tests/`, frame rate
independence (the model only advances by `PC_STEP_MS`), division by zero,
out-of-bounds vertex access (SIMD reads in groups of 4), and that public
headers in `include/pc` do not include cglm or Allegro.

Report only findings you can tie to a file and line, with the input that
triggers them. Say so when there are none.

Also follow `.claude/skills/ponytail-review/SKILL.md` for the over-engineering and test gaps.
