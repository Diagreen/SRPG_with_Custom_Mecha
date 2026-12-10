---
name: design-check
description: Use to compare proposed MechaSRPG behavior with the confirmed design before implementation or while auditing existing gameplay.
---

# Check the design

1. Take the requested feature or subsystem as input and read AGENTS.md.
2. Open docs/design/DECISIONS.md. Read the sections that cover the input and section 12. Follow the document's precedence guidance for any available original design sources.
3. Split the requested behavior into individual rules. Return a table with rule, status, and precise document reference. Status must be 문서에 있음, 문서에 없음, or 12절 미정 항목에 해당. Link a section 12 match to its numbered item.
4. List open questions for undocumented and unresolved rules. For anything outside the requested scope, keep it out of the table. Follow AGENTS.md and the requested milestone's instructions for stopping, awaiting approval, or documenting temporary tunable values.
