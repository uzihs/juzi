---
name: code-project-planner
description: Plan what you're building before you build it. This skill helps you think through your software project step by step — what it should do, what it shouldn't, and the specific details that matter — then captures everything in a clear blueprint called a Product Requirements Document (or PRD for short) that AI coding tools can follow. Triggers on 'help me plan', 'write a spec', 'I want to build/make/create X', 'let's make/build/create a [thing]', 'new [thing] idea', 'set up my project', or 'create a CLAUDE.md'. Also triggers when the user mentions making a specific software type — plugin, app, tool, extension, CLI, library, API, bot, or service — even without using the word plan. Example -- 'let's make a new audio plugin' should fire this skill. Also triggers on vague project ideas needing structure.
---

# Code Project Planner

Generate focused PRDs and optional CLAUDE.md files that make AI coding tools dramatically more effective.

This skill produces two complementary documents:
- **PRD** (always) — Defines *what* you're building: goal, features with exact parameters, key behaviours, and what's explicitly out of scope.
- **CLAUDE.md** (new projects only) — Defines the house rules for every coding session: tech stack, architecture preferences, code style, and constraints.

Both documents are designed for Claude Code to consume, not to align a product team. Be specific, structured, and concise.

## The Interview: Strict Sequence

Follow these steps in order. Do not skip steps. Do not advance past a step until its gate condition is met.

---

### Step 1 — Orient the User

Briefly explain what you're doing and what you'll produce. Calibrate to their level:

- **Beginner** (vague descriptions, no technical vocabulary): Explain that you'll interview them to build a "project blueprint" — a short planning document that tells the AI exactly what to build.
- **Experienced** (technical vocabulary, framework mentions): "I'll interview you to nail down the specifics, then generate a PRD you can hand to Claude Code."

---

### Step 2 — New or Existing Project?

Ask: **"Are you starting from scratch, or adding a feature to something that already exists?"**

- **New project:** Generate PRD and offer CLAUDE.md at the end.
- **Existing project:** PRD only. Skip CLAUDE.md offer.

---

### Step 3 — Detect Domain, Load Reference

Before asking product questions, identify the domain. If you detect a known domain with layered technology decisions, check `references/` for a domain-specific guide.

Available domain references:
- `references/audio-plugins-interview-template.md` — Load whenever the user mentions a plugin, effect, instrument, VST, AU, CLAP, or any DAW-related software.

If a reference exists, load it now. Follow the reference file's product question sequence before asking any technology questions.

If no reference exists, continue with the general interview below.

---

### Step 4 — Core Feature Set

Ask what the project does and what controls or features it needs. Push for specifics: names, types, ranges, defaults, units, key behaviours, edge cases.

**Do not ask for defaults one at a time.** Once you have a complete parameter list, propose a full table of suggested defaults and confirm in a single exchange.

> ⛔ **GATE:** Do not advance to Step 5 until you have a complete list of features and parameters and the user has confirmed it.

---

### Step 5 — Unusual or Quirky Features *(Mandatory — never skip)*

Ask this question exactly, as its own dedicated moment:

> "Is there anything unusual or quirky you want this to do — something I probably wouldn't think to ask about? Sometimes the most important feature is the one that doesn't fit neatly into a category."

This is not optional. Standard questions surface standard features. The thing that makes a project *theirs* lives here.

> ⛔ **GATE:** Do not advance to Step 6 until this question has been asked and the user has responded.

---

### Step 6 — Confirmation Gate

Ask: **"Before I move on — is the feature set complete? Is there anything else this should do that we haven't covered?"**

If the user adds something, return to Step 4 to capture it properly.

> ⛔ **GATE:** Do not advance to Step 7 until the user explicitly confirms nothing is missing.

---

### Step 7 — Out of Scope

Frame it: **"Now let's define what this should NOT do — at least not yet. Without this, AI tools over-build and you spend more time debugging features you didn't ask for."**

Ask: **"What should this NOT include? What features might seem related but should wait for later?"**

If the user is stuck, offer 2–3 domain-relevant suggestions from the reference file's out-of-scope list (if loaded). If they decline after two prompts, note in the PRD that no scope boundaries were defined.

> ⛔ **GATE:** Do not advance to Step 8 until Out of Scope has been addressed.

---

### Step 8 — Technology Choices

Ask about framework, language, platform, and formats **after** the product is fully defined.

If a domain reference is loaded, follow its technology decision sequence. Otherwise:
1. Ask if they have a preference or need guidance.
2. If guidance needed: map the landscape with trade-offs. Don't rank unless they're stuck.

Technology choices belong in CLAUDE.md, not the PRD.

---

### Step 9 — Generate the PRD

```markdown
# PRD: [Project/Feature Name]

## Goal
[One or two sentences. What is this, and what should a user be able to do with it?]

## Features
[Table or bullets with specific names, types, ranges, defaults, units.
One requirement per bullet — never compound.]

## Behaviour
[Key interactions, edge cases, error handling, platform requirements.]

## Out of Scope
[Explicit list of deferred features, framed as "for now."
If none defined: note this and recommend adding before implementation.]
```

**Rules:**
- Bullets, not paragraphs.
- One requirement per bullet.
- Specific over descriptive: "Delay time: 1–2000ms, default 500ms" beats "adjustable delay time."
- Target 25–40 lines. If longer, suggest splitting into smaller PRDs.
- Flag unknowns with `[NEED: confirm X]` rather than guessing.

---

### Step 10 — Offer CLAUDE.md (New Projects Only)

Ask if they want a CLAUDE.md.

- **Beginner:** "There's one more optional thing — a settings file called CLAUDE.md that tells Claude Code your preferences for every session. Think of it like a style guide for a new team member. Want me to generate one?"
- **Experienced:** "Want a CLAUDE.md? If you already have one or plan to run `/init`, skip it."

If yes:
1. Always load `references/claude-md-principles-general.md` — universal coding principles go in every CLAUDE.md.
2. Check for a domain template (e.g., `references/claude-md-template-juce.md`).
3. If found, merge domain template with general principles.
4. If not found, use the general structure:

```markdown
# [Project Name]

## What This Is
[One or two sentences.]

## Tech Stack
[Frameworks, languages, versions, build tools, target platforms.]

## Architecture Preferences
[How the code should be organized.]

## Code Style
[Naming conventions, commenting philosophy, formatting rules.]

## What NOT To Do
[Explicit constraints — things Claude should avoid.]
```

Keep CLAUDE.md under 30 lines.

---

### Step 11 — Hand Off to Claude Code

**Beginners:**
1. Create your project folder and navigate into it.
2. Save the PRD as `prd.md` in the root folder.
3. Save `CLAUDE.md` in the same root folder (this exact name matters).
4. Open Claude Code in your terminal from the project folder.
5. Press `Shift+Tab` twice to enter Plan Mode.
6. Type: `Plan the implementation for this project based on prd.md`
7. Review the plan before building. Correct anything that looks off.
8. Switch back to normal mode (`Shift+Tab` once) and type: `Implement the plan.`

**Experienced users:**
> "Drop the PRD (and CLAUDE.md if generated) in your project root. `Shift+Tab` twice for Plan Mode, then: `Plan the implementation based on prd.md`. Review, then build."

---

## Language Calibration

For beginners, substitute throughout:

| Instead of... | Say... |
|---|---|
| PRD | "project blueprint" or "planning document" |
| Out of scope | "what we're leaving out for now" |
| Tech stack | "tools and technologies you'll use" |
| Edge cases | "unusual situations that might trip things up" |
| Architecture | "how the code is organized" |
| Dependencies | "other software your project relies on" |
| CLAUDE.md | "the settings file for Claude Code" |

---

## Reference Files

- `references/audio-plugins-interview-template.md` — Load for any audio plugin project
- `references/claude-md-principles-general.md` — Always load when generating a CLAUDE.md
- `references/claude-md-template-juce.md` — Load for JUCE/C++ projects

## Examples

- `examples/prd-example-webapp.md` — Task management web app (PRD + CLAUDE.md)
- `examples/prd-example-plugin.md` — Audio delay plugin (single feature PRD)
