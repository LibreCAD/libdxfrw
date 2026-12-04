# AC1021 FIELD child/object handle-count corpus

## Scope

This receipt qualifies the two existing `DRW_Field::parseDwg` handle-count ceilings for one generated AC1021 (R2007) FIELD object profile. It covers the child-field hard-owner count and the field-object soft-pointer count as separate over-limit controls, including valid parse, full declared handle runs, input invalidation, state reset and corrected retry on the same FIELD instance. Object-type dispatch and full-file page parsing are outside this test.

## Wire basis and generated controls

ODA v5.4.1 §20.4.76, printed pages 199–200, defines the child-field count as BL followed by hard-owner H handles, then the field-object count as BL followed by soft-pointer H handles. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`. ODA does not define `DRW_Field::kMaxItems == 100000` as a DWG format maximum.

`tests/dwg_field_handle_count_security_tests.cpp` uses the FIELD encoder to create a complete one-child/one-object AC1021 seed body and detached text stream. Each adversarial frame changes only the two count words, preserving the rest of the encoded body bit-for-bit, and builds the complete handle stream for the declared counts. One frame declares 100,001 child fields and one object; the other declares one child field and 100,001 field objects. The common parent is a soft pointer. Every child handle is a hard owner and every object handle is a soft pointer. An independent probe checks both count words, the evaluator ID and field code, the copied body tail, the bounded AC1021 string-stream boundaries, every role-coded reference and the frame end. Each control has 400,108 total source bytes and 14 object-data bytes after the count pair.

The parser rejects either count above 100,000 before reading the remaining value fields, reserving either handle vector or traversing the handle runs. The same `DRW_Field` parses the valid one-child/one-object control, refuses and clears state for the child-count overflow, retries the valid object, refuses and clears state for the object-count overflow, then accepts the valid object again.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Debug` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_field_handle_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_field_handle_counts$' --output-on-failure` — 1/1 passed in 0.44 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Control output: `AC1021 generated FIELD child and object counts each reject 100001 over the 100000 reader ceiling; child/object controls retain complete role-checked handle runs and 400108/400108 source bytes and 14/14 object bytes remain after their count pairs; reset/retry PASS`.

## Provenance and limits

The source baseline is `27c2592f8f719aee942c5b7a0c89bb8de7859685`. The paired JSON receipt records baseline Git blobs, the generated test's absence at baseline and tested worktree SHA-256 values. The parser implementation, FIELD declaration and safety limits match the baseline. This slice adds a generated direct-parser test, CTest registration, evidence receipts and plan queue records; it does not change parser code or reader limits.

This qualifies the two AC1021 FIELD handle-count guards only. It does not qualify FIELD dispatch, producer output, other versions, field-value semantics, object-graph closure, callback/output publication or full-file page parsing. The tested ceiling is a reader resource bound, not an established DWG semantic maximum.
