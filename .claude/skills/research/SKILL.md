---
name: research
description: Use whenever research informs the work - citing a paper, book, standard or dataset; choosing a threshold, tolerance, parameter or material value from the literature; proposing a test, benchmark or slice; or answering what the literature says. Separates sources reviewed in full from those known only from memory, summaries or abstracts, and requires a test's or slice's value to be shown before work on it starts.
argument-hint: "[question, decision or slice]"
---

Use this skill whenever a source or an argument from the literature shapes what is built, how it is checked, or what is told to the owner. It has two rules:

1. **Say how well each source is known.** Keep sources that have been reviewed in full clearly apart from everything else, wherever they are cited.
2. **Show a test's or slice's value before starting it.** The owner decides whether work goes ahead from what it would check that nothing else does.

## 1. Review status of sources

### The two groups

Every source is in exactly one group.

**Reviewed in full.** The full text of the source was read during this project's work, either supplied by the owner or fetched with the owner's permission, and the claim it supports was found in it. A self-contained part of a longer work, such as a book chapter or section, counts when that part is named (Jackson, *Classical Electrodynamics*, 3rd ed., §1.12, read in full). Always give the location of the claim: section, equation, page, table or figure.

**Not reviewed in full.** Everything else. Each such source carries a label saying how it is known:

| Label | Meaning |
|---|---|
| **from memory** | Recalled from training or general knowledge. Not looked up in this work. The citation itself (authors, year, title, venue) may be wrong. |
| **search summary** | Known from a search tool's results or summaries. A search summary is not reading: it may misstate, merge or invent what the source says. |
| **abstract only** | Only the abstract was read. |
| **partly read** | Some of the text was read. Name the parts (for example "§3 and Table 2 only"). |
| **secondary, via X** | Known only because source X cites or reports it. Give X and X's own status. A figure reported this way is X's reading of the original, not the original. |

Be honest about the boundary. A source summarized by a tool, quoted in another paper, or remembered in detail is still not reviewed in full. If it is unclear whether something was read in full, it wasn't.

### Where the labels go

**Replies to the owner.**
- When sources support an answer, list them in two separate groups headed "Reviewed in full" and "Not reviewed in full". Give each entry in the second group its label.
- In the text, mark a claim that rests only on a source not reviewed in full as such where the claim is made, for example "(from memory)" or "(search summary)". A list of sources at the end is not enough on its own.
- Never list an unreviewed source in a way that implies it was read, for example under a plain "Sources:" heading.

**Repository text** (PROJECT.md decisions, `docs/`, code comments, commit messages, PR descriptions):
- Cite a reviewed source with its location (§, eq., p., table).
- Mark any other source in brackets after the citation: `[from memory]`, `[search summary]`, `[abstract only]`, `[partly read: §2]`, `[secondary, via Smith 2019]`.
- When a decision, threshold or parameter rests only on sources not reviewed in full, the decision must say so, and say what reading would settle it.

**The register, `docs/references.md`.** Add every source cited in the repository, one row each: the citation, its status and label, what was checked and where (section, equation, page), the date, and where the text came from (supplied by the owner, or fetched from an open-access host). Update a row when its status changes, and fix every place that cites it if reading the full text changes what can be claimed.

Citations made before the register existed are unclassified. Treat them as not reviewed in full until they are checked and entered.

### Getting full texts

- Ask the owner for the full text of any source that a decision, threshold or parameter depends on. Say which part matters and why.
- Fetch a text only from hosts the session's network allows, and never from hosts the owner has declined to allow.
- Report only what was read. When the text has been read, quote or cite the exact location rather than paraphrasing from memory.

## 2. Value before work

Before proposing a test, benchmark or slice, and before asking the owner to approve one, show what it would check that the existing suite doesn't.

1. **Name the defects or behaviours it targets.** Be specific: "the field's refraction at an interface between differently oriented tensors", not "anisotropy".
2. **Check whether the existing suite already covers them.** Put the target defects into the code as mutations, the way the `/testing` skill's mutation check does. Run the existing tests against each one and record which tests fail. Report it as a table: defect, existing tests, proposed test.
3. **Separate a new check of the physics from a repeat check of a code path.** A benchmark whose problem reduces exactly to one already tested (for example by a change of variables or a symmetry) adds only what the reduction doesn't cover. Say what that is.
4. **State the limits.** Say what the proposal can't detect, and what remains untested after it.
5. **If the existing suite already catches everything the proposal targets,** say so plainly, and propose either a different test or no test.

A threshold or parameter taken from the literature follows section 1. Derive it from theory where possible and state the assumptions. Where it depends on a source, give that source's status. When it can be measured, measure it with a probe before fixing it in a test.

## Correcting earlier claims

If a source turns out not to say what was claimed, or a claim was presented as reviewed when it wasn't, say so to the owner at once, and fix the repository text and the register in the next change.
