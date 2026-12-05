# Hosted coverage-guided parser fuzz workflow registration

Status: **workflow registration implemented; hosted execution evidence pending**.

The `coverage-guided-libfuzzer` job in
`.github/workflows/parser-security.yml` uses Clang 18.1.3 on `ubuntu-24.04` and
the existing CMake libFuzzer option to instrument the library and build its
ASCII DXF, Binary DXF and DWG entry points. It checks the compiler version at
runtime and records the actual runner image and compiler output. The official
[Ubuntu 24.04 runner image manifest](https://github.com/actions/runner-images/blob/main/images/ubuntu/Ubuntu2404-Readme.md)
lists Clang 18.1.3; the job fails closed if that exact version is absent.

The seed set uses the locally authored ASCII DXF fixture, the tracked
project-authored AC1021 DWG fixture, and a locally generated AC1024 Binary DXF.
The binary harness adds the DXF signature itself, so the seed helper verifies
and strips the generated 22-byte signature. The helper records seed hashes
before mutation, final per-file corpus hashes, crash artifact hashes, exact
commands, source/test hashes, compiler output, per-driver logs, executed-input
counts and peak RSS. It also records CMake cache/compile-command hashes and the
available libFuzzer runtime archive hashes. The artifact includes the mutated
corpus, crash artifacts, CMake cache and compile commands.

Each driver has a five-second campaign, three-second per-input timeout, 2 GiB
RSS ceiling and one MiB input cap (1 MiB minus the 22-byte signature for Binary
DXF). The job timeout is 25 minutes and evidence retention is 90 days. These
limits are fixed in the workflow and repeated in each run manifest.

This receipt documents workflow registration only. No hosted run or crash
disposition is claimed. The actual hosted artifact and triage remain open in
the security plan.
