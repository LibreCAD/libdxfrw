# P5.4 SOLID/TRACE frame fixture traceability

## Scope and preserved controls

A normalized duplicate-window scan identified identical 13-line `frame` methods in `dwg_solid_trace_elevation_tests.cpp` and `dwg_ac1021_solid_trace_footer_tests.cpp`. The method remains inside each existing `DwgBlockRecordXrefWireTestAccess` friend class via `tests/support/dwg_solid_trace_frame_fixture.inc`; keeping it in that class preserves access to the DWG writer's object map and buffer. The method's two prior bodies are byte-identical, and replacing the include with that body reconstructs each entire original driver byte-for-byte. Its object-map lookup, modular-short frame length and range checks, CRC comparison and payload copy remain in the same order. No writer or parser body changed.

Both registered AC1021 generated controls retain SOLID and TRACE profiles across two extrusion orientations and two thickness choices, frame-boundary and zero-padding checks, truncation/refusal and same-object retry, legacy aligned-footer compatibility, following LINE checks and invalid EED handling. `libdxfrw_dwg_solid_trace_elevation` additionally retains its per-coordinate invalid-elevation controls and separate whole-file elevation/facade checks; `libdxfrw_dwg_ac1021_solid_trace_footer` retains its original footer-specific driver. These generated vectors are not independent producer DWG qualification.

## Fixture-only negative control

Scratch copies of both drivers compiled at `-O0 -std=c++17` with warnings as errors against isolated normal libraries passed clean. In the scratch class-body include, the CRC probe used a copy of the generated frame prefix with one payload byte flipped while retaining the original stored CRC. Both drivers failed. A second scratch build added a diagnostic at the retained CRC failure branch and confirmed that each driver rejected the corrupted frame there, before later parser/footer or whole-file checks. Restoring the include byte-for-byte, rebuilding and rerunning returned both drivers to passing with baseline-identical output. This checks frame-CRC sensitivity for these exercised controls; it does not prove every later truncation or physical producer behavior.

The scratch mutation diff SHA-256 is `c2733be9ce9bcc3c9e0ded5d8a47423c136b2464e45d678531a8e0bb7ae965d4`. The elevation and footer mutant logs hash to `f0e1894eae18c74d38276f1f51eac33ddb96a0ec102dd56dd3946f833af38e78` and `33452c5bee1b88bb01304389fb3886241700a3042041935285ef46b5b3bfbce3`; their diagnostic logs hash to `56f0130102b43dd9b9e19d5e3110e6f0fbcd1c29e5e083ef12fe1436f483a966` and `9cfa1c98ddc0059aec068b22fae78c881b655763c41ec5e7900499f17125e99a`. Scratch artifacts may disappear.

Both registered targets rebuilt successfully; their CTests passed 2/2 in Release and 2/2 in ASan.
