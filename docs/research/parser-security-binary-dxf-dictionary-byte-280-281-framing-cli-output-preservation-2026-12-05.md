# Binary DXF DICTIONARY byte framing receipt

**Slice:** `SEC.4.binary-dxf-dictionary-byte-groups280-281-framing-cli-output-preservation`
**Profile:** generated AC1027 Binary DXF DICTIONARY; conversion target DXF 2010
**Result:** complete for DICTIONARY groups 280 and 281; other record contexts remain outside scope.

## Basis

Autodesk's [DXF group-code ranges](https://help.autodesk.com/cloudhelp/2021/ENU/OARX-DevGuide/files/GUID-A0E46BAC-ECE3-4E31-854A-3616A532C826.htm) classify groups 280–289 as 8-bit integers for object representations. The [DICTIONARY reference](https://help.autodesk.com/cloudhelp/2020/ENU/AutoCAD-DXF/files/GUID-40B92C63-26F0-485B-A9C2-B349099B26D0.htm) identifies 280 as the hard-owner flag and 281 as the duplicate-record cloning flag, with defined cloning values 0–5.

The reader and writer now use one byte for 280/281 only while handling a `DICTIONARY` record. The generic classifier and other non-XRECORD record contexts retain their previous interpretation. The DICTIONARY parser and output preflight reject cloning values outside the documented domain.

## Controls

The generated complete file writes 280=1 and 281=5, then places `ENDSEC` immediately after the one-byte values. A physical-byte scanner verifies both widths and the following record alignment. Five malformed controls cover a missing payload byte for each code and ASCII cloning values 256, -1 and 6.

All malformed files fail before the dictionary callback, preserve the CLI destination sentinel, and pass corrected same-reader retry. The complete callback retains `hardOwner=1` and `cloning=5`; the complete file converts successfully through `dwg2dxf`.

## Verification

- Regular whole-source and CLI tests: **2/2 passed**.
- ASan/UBSan whole-source and CLI tests: **2/2 passed**.
- Clean CTest inventory: **1,549 → 1,550**, adding only `libdxfrw_security_binary_dxf_dictionary_byte_280_281_cli_output`.
- `check-manifest`, `check-inventory`, workflow contract, and subplan group-accounting checks passed.

## Limits

This receipt qualifies generated AC1027 DICTIONARY input and writer framing only. It does not establish other non-XRECORD group-280–289 record grammars, independent-producer interoperability, dictionary graph closure or remapping, DWG encoding, or whole-release coverage. Full source and test hashes are in the [machine-readable receipt](parser-security-binary-dxf-dictionary-byte-280-281-framing-cli-output-preservation-2026-12-05.json).
