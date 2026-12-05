# Binary DXF XRECORD groups 38–59 real-value truncation and CLI preservation

Autodesk classifies XRECORD group codes 38–59 as real values. The local classifier routes this range through `dxfReaderBinary::readDouble`; the generated AC1027 callback control retains all 22 code-ordered values as `DOUBLE`. [Autodesk XRECORD group-code table](https://help.autodesk.com/cloudhelp/2022/ENU/OARX-DevGuide/files/GUID-F8B4190D-CCC6-4CAB-BDAE-71A7094FB442.htm).

The corpus truncates each value after its group-code prefix and each of the eight double payload prefixes: 176 malformed files total. All refuse before XRECORD callback publication, preserve preexisting CLI destination sentinels, and pass corrected input on the same `dxfRW` reader. The complete control retains all 22 values and converts through `dwg2dxf`.

Regular and ASan/UBSan focused CTests pass 2/2. The clean-clone inventory adds exactly one CTest: 1,540 → 1,541, with no removals; inventory, manifest and workflow checks pass. No production parser code changed. This generated-input result does not establish independent producer interoperability or XRECORD output retention. Exact source and harness hashes, commands, and limits are recorded in the [JSON receipt](docs/research/parser-security-binary-dxf-xrecord-real-groups-38-59-cli-output-preservation-2026-12-05.json).
