# Example: Task Management Web App (Greenfield)

This example shows a full greenfield flow — PRD + optional CLAUDE.md. The user started with "I want to build a task management app" and the interview narrowed it down to a focused MVP.

---

## The Interview (summarized)

1. "New project or existing?" → New, from scratch
2. "What kind of app — web, mobile, desktop?" → Web app
3. "What's the one thing a user should be able to do?" → Create tasks and organize them into lists
4. "Tech stack preferences?" → Next.js 14, TypeScript, Tailwind, SQLite via Prisma
5. "Should tasks have due dates, priorities, labels?" → Due dates yes, priority (low/medium/high), no labels yet
6. "What's out of scope?" → No collaboration, no calendar view, no notifications

---

## The PRD

```markdown
# PRD: Task Management App

## Goal
A single user should be able to create, organize, and track personal tasks across multiple lists, with priorities and due dates to stay on top of what matters.

## Features
| Feature         | Details                                                        |
|----------------|----------------------------------------------------------------|
| Task lists      | Create, rename, delete lists. Drag to reorder.                |
| Tasks           | Title (required, 200 char max), optional description (1000 char max). |
| Due dates       | Optional. Date picker, no time component.                     |
| Priority        | Low / Medium / High. Default: Medium.                         |
| Status          | Not started / In progress / Done. Default: Not started.       |
| Filtering       | Filter tasks by status and priority within a list.            |

## Behaviour
- Tasks belong to exactly one list. Moving a task between lists is drag-and-drop.
- Overdue tasks (past due date + not Done) get a visual indicator — red text or badge.
- Deleting a list prompts for confirmation and deletes all tasks inside it.
- Empty state shows a clear prompt to create a first list/task.
- All data persists in SQLite — no user accounts, single-user local database.

## Out of Scope
- Multi-user / collaboration / sharing (for now)
- Calendar or timeline view
- Notifications or reminders
- Tags or labels
- Recurring tasks
- Mobile-specific layout (responsive is fine, native app is not)
```

## The Companion CLAUDE.md

```markdown
# Task Management App

## What This Is
A personal task management web app. Single user, local database, focused on simplicity.

## Tech Stack
- **Framework:** Next.js 14 (App Router)
- **Language:** TypeScript (strict mode)
- **Styling:** Tailwind CSS
- **Database:** SQLite via Prisma ORM
- **Package manager:** pnpm

## Architecture Preferences
- Server Components by default, Client Components only when interactivity requires it
- API routes for all database mutations
- Prisma schema as single source of truth for data model
- Keep components small — one responsibility per file

## Code Style
- Named exports, no default exports (except pages)
- Descriptive variable names, no abbreviations
- Co-locate tests next to source files

## What NOT To Do
- No authentication or user system — this is single-user
- No external API integrations
- No custom component library — use Tailwind utility classes directly
- Don't add features not in the PRD
```

## Why This Works

The PRD is 28 lines of structured content. Every feature has specific constraints (200 char max, three priority levels, no time component on dates). The Out of Scope section prevents Claude from adding collaboration, notifications, or calendar views — three features that sound "obvious" for a task app but would triple the implementation scope.

---

## Good vs. Bad: Side by Side

### Goal section

**Bad — vague and generic:**
```
Build a task management application that helps users manage their tasks effectively.
```
This describes every task app ever made. Claude has no idea what makes *this one* different, so it'll build a generic one with everything.

**Good — specific user and outcome:**
```
A single user should be able to create, organize, and track personal tasks
across multiple lists, with priorities and due dates to stay on top of what matters.
```
"Single user" prevents auth systems. "Multiple lists" defines the data model. "Priorities and due dates" scopes the features.

### Using [NEED] placeholders

If the user wasn't sure about character limits during the interview, the PRD would flag it:

```
| Tasks | Title (required, [NEED: confirm max length] chars), optional description. |
| Due dates | Optional. [NEED: date picker or manual text input?] |
```

This is better than guessing "200 chars" — it makes the unknown visible so the user can decide before Claude starts building.

### Compound bullet anti-pattern

**Bad — three features hidden in one bullet:**
```
- Users can create, edit, and reorder tasks within lists, with drag-and-drop
  support and keyboard shortcuts for accessibility
```

**Good — one requirement per bullet:**
```
- Tasks belong to exactly one list. Moving a task between lists is drag-and-drop.
- Deleting a list prompts for confirmation and deletes all tasks inside it.
```
Claude is more likely to implement each requirement when they're separate bullets it can check off individually.
