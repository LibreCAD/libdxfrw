# AC1024 IDBUFFER object-ID count security corpus

## Scope

This slice qualifies the 100,000-ID reader ceiling in AC1024 `DRW_IDBuffer::parseDwg`. It generates a complete object frame with 100,001 soft-pointer handles, independently scans the full handle run, proves bounded refusal and state reset, then accepts a corrected one-ID frame on the same parser object. The parser implementation and count limit are unchanged.

## Wire basis and generated controls

ODA v5.4.1 §20.4.79, printed page 204, defines the IDBUFFER body as an RC class version followed by a BL object-ID count. Its common handle stream contains the parent soft pointer, optional reactors and xDictionary, followed by the repeated object-ID soft pointers. The parser rejects counts above `DRW_IDBuffer::kMaxObjectIds` (100,000) before reserving or walking the ID vector. This is a local resource ceiling, not an ODA format maximum.

The generated AC1024 over-limit frame contains class version 0, a BL count of 100,001, a complete bounded empty-string-stream footer, the common parent handle and all 100,001 object-ID soft-pointer handles. An independent reader checks the encoded count and each handle role/reference through the exact handle-stream end. The complete frame is 400,021 bytes.

The positive control uses the same common object framing and handle roles with one ID. It parses with the expected class version, object handle, owner and ID. The same parser instance then refuses the complete over-limit frame and clears its published IDBUFFER state; a corrected one-ID frame parses successfully afterward.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed using the existing Debug ASan configuration.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_id_buffer_count_security_tests -j4` — passed.
- Focused test: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_idbuffer_object_id_count$' --output-on-failure` — 1/1 passed in 0.43 seconds.
- Regression: the IDBUFFER, GEODATA point/face, and SPLINE knot/fit/tail controls passed 6/6 in 3.22 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Control output: `AC1024 IDBUFFER complete object-ID count guard and retry: PASS ids=100001 frameBytes=400021`.

## Provenance and limits

The source baseline is `160e00b67e451647ef4faf8bf6c649b14691ee9d`. The paired JSON receipt records Git blobs, worktree hashes, vector dimensions, ODA basis and sanitizer result. The generated ID values are local soft-pointer references; this direct typed-object test does not establish target-object graph closure, producer interoperability, DWG dispatch or full-file page parsing.
