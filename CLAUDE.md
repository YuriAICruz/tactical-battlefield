# CLAUDE.md — BattlefieldCpp (DLL / C++ project)

This file defines the work pipeline Claude must follow in this repository.
Workflows are written in PlantUML; render them with any PlantUML viewer.

## Rules

### C++ / DLL rules
- Everything must be tested. Every feature, fix or behavior change needs a test that covers it (tests live in `BattlefieldTests`).
- Never report a task as done without running the tests.
- When reporting back, describe each test created (what it covers, why) and show its actual result (command run + output).
- **Ask permission before every test change.** Before you edit, delete, rename, disable or skip an existing test (this includes a weaker assert, a new expected value, or a change to a shared test helper or fixture):
  1. Describe the change: file, test name, before → after.
  2. Explain why it is necessary: what behavior changed, or what is wrong in the current test. "To make it pass" is not a reason.
  3. Wait for a clear "yes" in chat. A yes covers only the changes described.

  Adding a new test needs no permission. Once a test exists, this rule applies to it, even if it was written earlier in the same task.
- The final report lists every changed test, what changed and why.
- **Never edit source or test files with shell commands.** Do not use `python`, `sed`, `perl`, `cp`, `mv`, redirects (`>`, `>>`) or heredocs to rewrite, restore or patch a file, and do not copy a backup over a file. Use the Edit tool (or Write for a new file), so each change is visible and reviewable. Shell commands are for building, running tests and git only.

### Rules for all work
- Before starting, create a new branch from the current branch.
- Always split commits by type: `test`, `feature`, `cpp`, `lua`, `cmake` (one commit per type, never mixed).
- **Never commit without the user's explicit consent.** Before any commit, show the planned commits (type, message, files) and wait for a clear "yes" in chat. A yes covers only the commits shown: a changed plan or a later commit needs a new yes. Passing tests, a finished task or an earlier approval is not consent. The same goes for amend, rebase, merge, cherry-pick and push.
- Do NOT create a PR. At the end of the task, send the PR description in the final message.
- Prefer PlantUML for workflows, flows, architecture and sequences in docs and reports; use plain text only when a diagram adds nothing.
- Update docs along with the commit changes.
- **Update the manual after every task.** The docs in this repo (`docs/features/`, `docs/gameplay-rules.md`) must describe the DLL as it is after the task. When a change reaches the game (new or changed query, controller behavior or rule that Lua or a player can see), also update the game's Lua Game Manual in the `BattlefieldGame` repo (`docs/lua/`, see that repo's CLAUDE.md for the chapters, screenshots and build). The final report names the docs and manual chapters changed, or says why the task changed nothing a reader would notice.

## Work pipeline

```plantuml
@startuml
title Task pipeline
start
:Create branch from current branch;
:Implement (feature / cpp / cmake / lua);
:Write tests covering the feature;
:Update docs and the game manual (docs/lua) for what changed;
if (An existing test must change?) then (yes)
  :Describe the change and why it is necessary;
  :Wait for the user's yes before editing it;
endif
:Build and run tests;
if (Tests pass?) then (yes)
else (no)
  :Fix code or tests\n(changing a test needs the user's yes first);
  back to :Build and run tests;
endif
:Split changes by type\n(test / feature / cpp / lua / cmake);
:Show planned commits to user;
if (User confirms?) then (yes)
  :Create commits, one per type;
else (no)
  :Adjust plan per user feedback;
  back to :Show planned commits to user;
endif
:Report back:\n- tests created\n- test results\n- PR description;
stop
@enduml
```

## Commit split

```plantuml
@startuml
title Commit split
rectangle "Working tree changes" as W
rectangle "test\n(BattlefieldTests/*)" as T
rectangle "feature\n(new behavior, mixed intent)" as F
rectangle "cpp\n(Battlefield/*.cpp|.h)" as C
rectangle "lua\n(*.lua scripts)" as L
rectangle "cmake\n(CMakeLists.txt, Generate.*)" as M
W --> T
W --> F
W --> C
W --> L
W --> M
note bottom of W
  Each change goes into exactly one commit.
  Never commit without the user's explicit yes.
end note
@enduml
```

## Final report template

```plantuml
@startuml
title Final report
|Claude|
start
:Branch name;
:Tests created\n(name, what it covers);
:Tests changed\n(name, what changed, why);
:Test result\n(command + output);
:Commits made (type, hash, summary);
:PR description\n(not opened, text only);
stop
@enduml
```
