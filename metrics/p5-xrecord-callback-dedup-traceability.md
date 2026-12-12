# P5.4 DXF callback-refusal and retry traceability

## Scope and retained checks

The comparison baseline is `563f6bbb4`. Seventeen byte-identical malformed-read/retry blocks in the two `dxf_whole_source` fragments now call `checkXrecordMalformedAndRetry` with the same reader, sink, temporary destination, malformed bytes and complete bytes by reference. Replacing each helper call with its original six-line block and removing the helper reconstructs both original fragments byte-for-byte. The per-profile fixture generation, sink-specific value checks, code/prefix iteration, callback order, early returns and driver exit codes are retained. The split manifest verifier preserves 175 other function bodies.

Each original block's checks are retained, in this exact short-circuit order: write the malformed bytes; require `reader.read` to fail; require the callback count to remain at its previous value; write the complete bytes; require the same reader's retry to succeed; require exactly one additional XRECORD callback; and require the sink's sticky `xrecordValuesValid` to remain true. The helper does not clear callback state or validity, replace the reader, change the byte strings, or alter the surrounding malformed-prefix loops. A failed check still immediately returns false from the corresponding profile.

The table maps every removed duplicate block to its retained profile function. Line numbers refer to the original fragments at the baseline, not to current line positions. The registered `libdxfrw_whole_source_capture` driver invokes all 17 in order; its original I64 failure exit is 73. Byte-group, point and other nearby controls with different logic were not merged.

| Original fragment and block line | Retained profile function |
|---|---|
| `dxf_whole_source_part_00.inc:1376` | `binaryDxfXrecordI64Groups160To169FileCallbackBoundary` |
| `dxf_whole_source_part_00.inc:1458` | `binaryDxfXrecordI16Groups170To179FileCallbackBoundary` |
| `dxf_whole_source_part_00.inc:1540` | `binaryDxfXrecordI16Groups60To79FileCallbackBoundary` |
| `dxf_whole_source_part_00.inc:1622` | `binaryDxfXrecordI16Groups270To279FileCallbackBoundary` |
| `dxf_whole_source_part_00.inc:1704` | `binaryDxfXrecordI32Groups90To99FileCallbackBoundary` |
| `dxf_whole_source_part_00.inc:1786` | `binaryDxfXrecordDoubles140To149FileCallbackBoundary` |
| `dxf_whole_source_part_00.inc:1873` | `binaryDxfXrecordDoubles38To59FileCallbackBoundary` |
| `dxf_whole_source_part_00.inc:1954` | `binaryDxfXrecordTextGroups1To4FileCallbackBoundary` |
| `dxf_whole_source_part_00.inc:2031` | `binaryDxfXrecordTextGroups6To9FileCallbackBoundary` |
| `dxf_whole_source_part_01.inc:22` | `binaryDxfXrecordTextGroups300To309FileCallbackBoundary` |
| `dxf_whole_source_part_01.inc:98` | `binaryDxfXrecordGroup102ControlStringFileCallbackBoundary` |
| `dxf_whole_source_part_01.inc:217` | `binaryDxfXrecordChunks310To319FileCallbackBoundary` |
| `dxf_whole_source_part_01.inc:319` | `binaryDxfXrecordHandles320To329FileCallbackBoundary` |
| `dxf_whole_source_part_01.inc:425` | `binaryDxfXrecordSoftPointers330To339FileCallbackBoundary` |
| `dxf_whole_source_part_01.inc:531` | `binaryDxfXrecordHardPointers340To349FileCallbackBoundary` |
| `dxf_whole_source_part_01.inc:637` | `binaryDxfXrecordSoftOwners350To359FileCallbackBoundary` |
| `dxf_whole_source_part_01.inc:743` | `binaryDxfXrecordHardOwners360To369FileCallbackBoundary` |

The profiles cover I64 groups 160–169; I16 groups 170–179, 60–79 and 270–279; I32 groups 90–99; double groups 140–149 and 38–59; text groups 1–4, 6–9 and 300–309; group 102 opening/closing controls; four truncated chunk cases per group 310–319; and handle, soft-pointer, hard-pointer, soft-owner and hard-owner groups 320–369. The original prefix bounds and exact generated values remain in the respective profile functions and sinks; no profile or assertion is merged away.

## Validation and mutation

Before the edit, the registered whole-source CTest passed in normal and ASan/UBSan worktree builds (0.88 s and 3.25 s). After the edit, it passed in the same build types (0.82 s and 3.24 s), using separate temporary directories and sequential test runs. An isolated build also passed before mutation.

In the isolated `/private/tmp/pr106-mline-fixture-dedup` copy, the I64 fixture generator was changed to write the complete DXF as each purported malformed prefix instead of a truncated prefix. No production parser, DWG reader, or writer was changed. The registered whole-source CTest failed, and direct execution returned 73, the driver's I64 callback-boundary failure code. Restoring the fixture byte-for-byte, deleting the isolated compiled test object to force a rebuild, and rerunning the registered CTest passed. The mutant CTest log SHA-256 is `51861c6467160ce0bcbf1bdc9dcbdfcb105b2f20f9e825e6c076893b35e769b7`; the restored CTest log SHA-256 is `4b4c6189f146875b487659c8c807f7fef67d1d6d3b7cad62e512b282b048c8fe`. Logs are temporary local artifacts and may not persist. This demonstrates one retained I64 malformed-read control, not independent mutation proof for every profile or interoperability with independent producers.

With unrelated worktree content held constant, the ten-line normalized duplicate-window count across tracked tests changed from 18,844 out of 474,071 normalized lines to 18,712 out of 474,014. These figures are local comparative measurements, not an immutable baseline.

## XDATA POINT/LINE callback consolidation

At comparison baseline `d9902965c`, seven XDATA malformed-read/retry blocks in the same two fragments differ only in indentation. They now call `checkXdataMalformedAndRetry` with the existing reader, `Bare` sink, destination path and malformed/complete byte strings by reference. Replacing each call with its original block and removing the helper reconstructs both entire baseline fragments byte-for-byte. The seven blocks matched after whitespace normalization. The manifest verifier preserves 168 other function bodies.

Each retained block snapshots the previous POINT and LINE callback counts, writes malformed bytes, requires a failed read with exactly one additional POINT and no additional LINE, writes complete bytes, and requires successful retry with exactly two additional POINT callbacks and one additional LINE relative to the snapshots. These checks execute in the same short-circuit order with the same reader and sink; surrounding fixture reads, per-code/prefix loops, generated values and driver exit codes remain in place. The XDATA string-family case is deliberately not merged because it loads the complete file between the failed read and the retry.

The seven removed blocks and their retained profiles are listed below; original line numbers refer to `d9902965c`. The registered `libdxfrw_whole_source_capture` driver invokes each profile with the original failure exit code shown.

| Original block | Retained profile function | Preserved cases | Exit code |
|---|---|---|---:|
| `dxf_whole_source_part_00.inc:1007` | `binaryDxfXdataVectorFamilyFileCallbackBoundary` | 1010/1020/1030 through 1013/1023/1033; eight payload prefixes each | 66 |
| `dxf_whole_source_part_00.inc:1081` | `binaryDxfXdataScalarDoubleFileCallbackBoundary` | 1040–1042; eight payload prefixes each | 67 |
| `dxf_whole_source_part_00.inc:1147` | `binaryDxfXdataDouble1043FileCallbackBoundary` | 1043; eight payload prefixes | 70 |
| `dxf_whole_source_part_00.inc:1220` | `binaryDxfXdataDoubles1044To1059FileCallbackBoundary` | 1044–1059; eight payload prefixes each | 71 |
| `dxf_whole_source_part_00.inc:1292` | `binaryDxfXdataIntegers1060To1069FileCallbackBoundary` | 1060–1069; two payload prefixes each | 72 |
| `dxf_whole_source_part_01.inc:1222` | `binaryDxfXdataIntegerFileCallbackBoundary` | 1070 (two bytes) and 1071 (four bytes); each truncated prefix | 68 |
| `dxf_whole_source_part_01.inc:1289` | `binaryDxfXdataUnknownTypeFileCallbackBoundary` | Unknown XDATA types 1006–1009 | 69 |

In an isolated `/private/tmp/pr106-mline-fixture-dedup` source and build copy, the vector fixture generator wrote the complete DXF for each purported truncated payload prefix. No production parser, writer or DWG reader was modified. The registered CTest failed, and direct execution returned 66, the vector callback-boundary failure code. The fixture was restored byte-for-byte, the isolated compiled test object was deleted to force a rebuild, and the registered CTest passed. The mutant CTest log SHA-256 is `cdd4da221b2bde0d627f703ff902fb1c3ec80481d3223dd631bd25eb77def313`; the restored CTest log SHA-256 is `ef2d3de4b11ca9cd35d1cf27ba915ef92db7da455c9bf39608f4247d8cfe7516`. Scratch logs may not persist. This mutation demonstrates the retained vector refusal/callback check; it is not independent mutation proof for every listed XDATA profile. The isolated unmutated registered CTest also passed before mutation.

With unrelated worktree content held constant, the ten-line normalized duplicate-window count across tracked tests changed from 18,712 out of 474,018 normalized lines to 18,654 out of 473,988. These are local comparative figures, not an immutable baseline.

For this XDATA consolidation, `libdxfrw_whole_source_capture` passed in the normal and ASan/UBSan worktree builds (0.84 s and 3.24 s), run sequentially with separate temporary directories. The prior unchanged XRECORD checkpoint's corresponding normal/ASan controls passed before this consolidation (0.82 s and 3.24 s).
