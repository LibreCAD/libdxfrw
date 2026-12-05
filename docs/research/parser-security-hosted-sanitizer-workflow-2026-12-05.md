# Hosted parser security sanitizer workflow registration

Status: **workflow registration implemented; hosted execution evidence pending**.

`.github/workflows/parser-security.yml` adds a push, pull-request and manual
qualification job on the fixed `ubuntu-24.04` runner with GCC 13, AddressSanitizer
and UndefinedBehaviorSanitizer. The job builds the deterministic extended
campaign and selected hostile-input, resource-budget, decompressor, TABLE,
diagnostic and hardening regression targets. It gives CTest a 300-second
per-test limit and the job a 35-minute limit. Sanitizer options stop on the first
finding.

The uploaded 90-day artifact records the checked-out commit and tree, runner
image, compiler/CMake/Ninja/CTest versions, relevant test and generator source
SHA-256 values, configured CMake cache, selected test expression, configure,
build and CTest logs, and CTest exit code. Deterministic vectors are generated
at runtime and are not serialized individually, so this workflow does not
claim per-vector hashes. It also does not enforce a per-process RSS limit; both
are explicit residuals.

This receipt documents the committed workflow contract only. No hosted run has
been observed from this workspace, and no result, artifact, crash disposition,
or release qualification is claimed. Those remain open in the security plan.
