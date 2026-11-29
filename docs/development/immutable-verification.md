# Verification against a committed source tree

A source manifest identifies bytes but does not by itself establish that an
unchanging checkout was used throughout a campaign. Persistence changes require
a source-only Git snapshot before the accepted verification run.

Use a separately owned alternate Git index to capture the reviewed source state,
then `git write-tree` and `git commit-tree` with the recorded parent. This creates
an immutable source commit without changing the user's branch, normal index or
working files. Retain it under a local verification ref. Add a detached worktree
at that commit in an owned cache directory and run accepted builds/tests only
there. The root and detached source trees may differ after documentation or
concurrent work continues; never describe the later working tree as tested by
association.

Review the captured path inventory before freezing: include owned implementation,
native tools, tests, grammars, build scripts and applicable specifications. Exclude
dependencies, generated builds, user databases and scratch through the repository
ignore rules. A Git tree is a byte identity, not a content or secret review. Never
adopt or remove another task's index, worktree, ref or cache.

The campaign records source commit, tree and parent IDs, compiler/SDK and build
flags, exact commands, native environment, outcomes, source hashes and the
detached source's clean status before/after. Build/profile/fixture output belongs
in owned ignored or external scratch locations. Do not regenerate specification
or metadata files inside the frozen source during accepted verification. If code
changes are needed, create and record a new source commit; the old run is an
attempt, not evidence for the new tree.

Retain a binary-capable `git diff --binary --full-index PARENT SOURCE` patch and
its checksum with the evidence. Starting from the named parent, applying that
patch to an isolated index and running `git write-tree` must reproduce the named
tree. This preserves independently reconstructible inputs even when the source
commit remains a local verification ref rather than a published branch commit.
The patch includes the reviewed state, not subsequent evidence files whose hashes
would create a cycle.

Final evidence and updated requirement statuses may be written after the run in
the user's working tree. Keep those metadata bytes separately identified; they
are a report about the frozen code, not part of its earlier source commit. Before
handoff, compare the delivered runtime/build/test hashes with the frozen source
inventory and disclose any drift. Other concurrent changes remain separately
scoped and must not be overwritten to make the tree look clean.

Remove regenerable builds, profiles and the owned detached worktree after useful
evidence is retained. Keep the local verification ref and reconstructing patch;
they are provenance deliverables. This procedure improves configuration identity,
not independence, tool qualification, reproducible binary builds or correctness.
