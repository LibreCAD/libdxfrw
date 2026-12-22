# P5.4 AC1024 count-fixture frame traceability

## Scope and preserved controls

A measured 20-normalized-line duplicate-window scan identified identical `Frame` and `FrameWriter::copyFrame` definitions in the AC1024 IMAGE clip-count and LEADER point-count tests and the existing five-suite MLEADER count helper. They now share `tests/support/dwg_ac1024_count_frame_fixture.h`. The three original `Frame` definitions and three original `FrameWriter` class bodies match the new definitions byte-for-byte. Applying only the recorded include, alias and removal transformations to each original source reconstructs the corresponding changed file exactly. Each prior `kVersion` and the new helper resolve to AC1024; the original handle, frame offset, `DwgObjectFrame::readAt`, body copy, handle-stream bit count and nonempty-body checks remain in order.

The shared type and frame copier serve seven unchanged registered CTests:

| CTest suffix under `libdxfrw_security_ac1024_` | Retained generated profile |
|---|---|
| `image_clip_count_corpus` | IMAGE clip vertices: 100,000 positive and 100,001 over-limit. |
| `leader_point_count_corpus` | LEADER points: 5,000 positive and 5,001 over-limit. |
| `mleader_root_break_count_corpus` | MLEADER root break pairs: 5,000 / 5,001. |
| `mleader_line_point_count_corpus` | MLEADER line points: 5,000 / 5,001. |
| `mleader_leader_line_count_corpus` | MLEADER leader lines: 5,000 / 5,001. |
| `mleader_root_count_corpus` | MLEADER roots: 5,000 / 5,001. |
| `mleader_column_size_count_corpus` | MLEADER column sizes: 5,000 / 5,001. |

Each driver retains its own source constructor, field scanner, bounds, count-patch implementation, refusal/reset checks and same-instance retry. In particular the IMAGE and LEADER `patchBitLong` implementations remain local, with their different argument types/conversions; the MLEADER patch helper is untouched. No parser, reader or writer body was changed. These locally generated controls are not independent DWG producer qualification.

## Fixture-only mutation

Using a scratch copy of all seven drivers and the shared helper, compiled at `-O0 -std=c++17` with warnings as errors against an existing isolated normal core library, all seven controls passed before and after sharing with byte-identical output. Changing only the scratch frame helper's copied handle-stream bit count to `objectFrame.handleStreamBitSize() + 1u` made all seven fail: six rejected their maximum-count positive controls and MLEADER column-size rejected its body scanner. Restoring the helper byte-for-byte, rebuilding and rerunning returned all seven to passing with logs identical to baseline. This checks that each retained suite detects the shared frame's corrupted handle-stream boundary; failures occur before the over-limit refusal phase, so the mutation does not prove parser count-guard coverage.

The scratch mutation diff SHA-256 is `c8e2a5aef82f0ebbb0256008c7cf6126079ece4c985946a5044a58bf2cd0e2f6`. IMAGE, LEADER, MLEADER root-break, line-point, leader-line, root and column-size mutant logs respectively hash to `9dff1b2227802e2074e294c2221109b72f56175fd0968df8e0cd817385ae91ee`, `45a3b2bbfe8b855211bb60c6a6ec36aa438f0bb55f8b46e147808662a1b48a14`, `adba9a723dc78ff60b50cac33ae8325e3c9bad965dafa00d7d3636ac31682c77`, `79875bac0d428ca0d7939bdc3f4c2d681ab93fe06e09914086c961a54719d772`, `b8c60b878b233c088ea7e98507e743f1a2958a13b3ee2a8366abff88f08e43c0`, `c167f6354912211afa8e51a064c813b77d26b97f989d9fafda1fe3c06a7e73b5` and `11431ad2f3e40a4a4a0b3a1c8b5a8dd8f9e6b659caea62c2d6c8ea051d91de08`. Scratch artifacts may disappear.

## Registered build and test gates

The seven affected targets were rebuilt in the shared Release and ASan configurations. Their registered `libdxfrw_security_ac1024_*_count_corpus` CTests passed 7/7 in Release and 7/7 in ASan. The isolated mutation above was applied only in scratch; both registered runs used the restored repository fixtures.
