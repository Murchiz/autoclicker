---
name: merge
description: >-
  Merge requested AutoClicker changes into Murchiz/autoclicker through a GitHub
  pull request. Invoke only when the user explicitly requests merging, not for
  review, preparation, passing checks, or skill installation.
disable-model-invocation: true
metadata:
  delta-action: land
---

# Merge AutoClicker

Merge Change, `/merge`, or an equivalent explicit merge request authorizes
the requested merge. Proceed without asking again. Stop for unclear scope,
unsafe operations, missing access or unmet requirements. Report what remains
unmerged, the blocker and any existing PR; never claim success from a push
or a queued merge.

## Prepare the change

1. Inspect `git status --short --branch`, staged and unstaged diffs, untracked
   files, branch history and sanitized remote identities. Confirm `origin`
   points to `Murchiz/autoclicker` on GitHub and `main` remains the intended
   destination. Never publish to `local`. Fetch `origin` and compare the
   proposed commits with `origin/main`. Check current contribution instructions,
   PR templates, GitHub rules, allowed merge methods and review requirements.
2. Treat `GITHUB_TOKEN` as read-only. An authorized `GH_TOKEN` may be used
   for both Git HTTPS and GitHub API writes. Otherwise use Git Credential
   Manager for Git and a separately authorized API login for writes.
   For sandboxed Git without keyring access, verify the fetch and push URLs
   are `https://github.com/Murchiz/autoclicker.git` before using this
   PowerShell pattern. Keep the header process-local, never log it, and
   check the exit code before proceeding:

   ```powershell
   if (!$env:GH_TOKEN) { throw 'GH_TOKEN is unavailable' }
   if (!$topic -or $topic -eq 'main' -or $topic -ne (git branch --show-current)) {
       throw 'Expected the reviewed topic branch'
   }
   try {
       $bytes = [Text.Encoding]::UTF8.GetBytes("x-access-token:$env:GH_TOKEN")
       $env:MERGE_AUTH_HEADER = 'Authorization: Basic ' + [Convert]::ToBase64String($bytes)
       git --config-env=http.https://github.com/Murchiz/autoclicker.git.extraHeader=MERGE_AUTH_HEADER -c http.followRedirects=false -c credential.helper= push -u origin "HEAD:refs/heads/$topic"
       if ($LASTEXITCODE) { throw 'Git push failed; check the remote before retrying' }
   } finally {
       Remove-Item Env:MERGE_AUTH_HEADER -ErrorAction SilentlyContinue
       Remove-Variable bytes -ErrorAction SilentlyContinue
   }
   ```

   Set `$topic` to the reviewed branch first. Use the same Git options for
   `fetch origin` if authentication is needed. Never persist these options.
   Use authenticated GitHub REST requests with a proxy-aware client or an
   authenticated GitHub CLI if available. Check the effective identity and
   permissions separately; Git push access does not establish API write access.
   Do not let the read-only environment token override a separately authorized
   CLI login. Never print credentials or put them in files, URLs or command
   arguments. Request necessary network or credential access through approved
   channels; if unavailable, stop rather than bypassing restrictions.
3. Reuse a suitable non-shared topic branch or create a unique descriptive
   branch with `git switch -c <topic>` before committing. Use
   `<type>/<short-description>-<short-base-sha>` with `feature`, `fix`,
   `refactor`, `chore` or `docs` for new branches. Isolate unrelated
   commits or edits in a clean worktree if needed. Stage only scoped paths or
   hunks, inspect `git diff --cached` and run `git diff --cached --check`.
   Commit with a concise descriptive subject using `git -c core.editor=true
   commit -m "<subject>"` only if needed. Preserve unrelated staged work;
   never reset, discard, or include it. Verify the complete PR diff.
4. If behind, integrate `origin/main` on the isolated topic branch with
   `git -c core.editor=true merge --no-edit origin/main`. Resolve clear
   conflicts automatically, preserving both intended changes and unrelated
   work. Stage resolved paths and finish with `git -c core.editor=true commit
   --no-edit` when required. For ambiguous or unsafe conflicts, stop and
   describe the paths and decision needed. Recheck the resulting diff and
   rerun applicable verification after every change.

## Verify the candidate

- Review the full diff for regressions, sensitive files, generated artifacts,
  C++ lifetime and thread safety, Qt/QML bindings, Windows compatibility
  and build or dependency changes. Stop on unresolved issues.
- Run `git diff --check origin/main...HEAD`. For code, QML, dependency or
  build changes, use a clean candidate checkout in a Windows MSVC x64
  developer environment with C++23, Ninja, CMake 3.25+ and compatible Qt 6
  Core, Gui, Quick and Qml. Check tool versions and paths, not just presence.
  For documentation-only changes, review the affected content and links
  instead of requiring a local build.
- With a compatible local Qt installation, verify `Qt6_DIR` points to the
  intended Qt prefix. Use the following PowerShell commands, checking each
  exit code before continuing (`CMakePresets.json`, configure and build
  presets `cmake-release` and `cmake-release-install`; `CMakeLists.txt`,
  minimum version, executable, Qt modules and install/deploy rules):

  ```powershell
  cmake --preset cmake-release
  cmake --build --preset cmake-release
  cmake --build --preset cmake-release-install
  ```

- If Qt needs an explicit prefix, follow `.github/workflows/build-and-release.yml`:
  configure with `cmake --preset cmake-release -DCMAKE_PREFIX_PATH="$env:QT_ROOT_DIR"`
  using a verified Qt installation, then run the same build and install steps.

- Check the deployed bundle under `build/install/cmake-release`. No separate
  automated test target is currently defined. If local tooling is unavailable,
  disclose the skipped steps and require the Windows PR build and packaging
  instead. Stop on actual failures; do not treat them as unavailable tooling.
  Never run the hosted runner's disk cleanup locally.

## Publish, merge and confirm

1. Push only the reviewed topic branch with `git push -u origin HEAD:refs/heads/<topic>`.
   Never force-push or push directly to `main`. Reuse the matching open PR
   or create one against `main`. Prefer authenticated `gh` for PR operations
   and use the equivalent REST API if needed. Use a descriptive title and
   Summary, Changes, Validation and Notes sections. Include actual results,
   skipped checks, limitations and applicable issue references.
   Follow current template and contribution requirements.
2. Verify the PR base, head SHA, mergeability and current rules. Require a
   successful **Build, Test & Package** PR job from
   `.github/workflows/build-and-release.yml` plus every required check and
   review for this exact revision and applicable integration commit. Inspect
   workflow runs, check runs, statuses and review decisions; wait for pending
   results. Missing, failing, stale or unverifiable requirements block merging.
   If the head or base changes, refresh the candidate and revalidate. Never
   bypass protections or substitute local results for CI.
3. Merge via `PUT /repos/Murchiz/autoclicker/pulls/{number}/merge` with
   `sha` pinned to the verified PR head and `merge_method` set to `merge`
   only. Stop if merge commits are unavailable. If a queue is required,
   verify it preserves merge commits and use the authorized
   GitHub queue after PR prerequisites pass and monitor its required checks
   and actual completion. Stop if the required process cannot be verified.
   Do not bump versions, create tags, dispatch releases or change repository settings.
4. Confirm GitHub reports the PR merged into `main`, obtain its resulting
   commit SHA, fetch `origin` again and verify `git merge-base --is-ancestor
   <result-sha> origin/main` exits zero. Report the PR URL, resulting commit
   and verification outcome. Distinguish an unconfirmed result from a failed
   merge; do not retry an uncertain mutation without checking GitHub first.
5. Only after confirmation, delete the remote topic branch if authorized,
   unshared, unprotected and still at the merged head. Skip if uncertain.
   If safe in a clean checkout, switch to local `main` and fast-forward
   with `git -c core.editor=true merge --ff-only origin/main`. Never reset
   divergent branches. Report both cleanup outcomes and any skipped steps
   alongside the merge result using the `report-landed` skill.
