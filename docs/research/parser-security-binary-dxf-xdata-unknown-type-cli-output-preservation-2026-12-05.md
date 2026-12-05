# Binary DXF XDATA unknown-type CLI preservation

This slice qualifies the standalone-safe refusal path for Binary DXF XDATA group codes 1006–1009. The classifier marks these codes as `Unknown`; the binary reader fails closed on an unknown type before interpreting a value.

The generated AC1027 file registers `SECURITY_APP` and layer 0 and contains a valid POINT followed by a LINE with valid group 1000 XDATA. Four malformed controls insert the complete two-byte unknown group code immediately before the final ENTITIES `ENDSEC`, without an unknown value payload. Each file fails during LINE import after the POINT callback, withholds the LINE callback and preserves its CLI destination sentinel. The same reader and CLI accept the corrected complete file, whose LINE and known XDATA value are present.

Regular and ASan/UBSan focused CTest runs passed 2/2. The clean-clone inventory grew from 1,525 to 1,526 names, adding only `libdxfrw_security_binary_dxf_xdata_unknown_type_cli_output`; inventory, manifest and workflow checks passed. The [JSON receipt](parser-security-binary-dxf-xdata-unknown-type-cli-output-preservation-2026-12-05.json) records source spans, hashes and the inventory digest.

The control proves only the current standalone-safe unknown-type rejection path. It does not define value encodings or establish external producer semantics for groups 1006–1009, and it does not claim legacy classifier behavior or callback rollback. No production source changed.
