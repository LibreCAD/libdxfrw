# TV/TU entity integration split validation

The generated DWG TV/TU integration control in
`tests/split/gbk_codepage_part_03.inc` was separated into the 276-line
coordinator, 187-line target-DXF inspector, and 131-line XRECORD target
inspector. The whole original fragment is recovered byte-for-byte by removing
the helpers and substituting the original output block. The target-DXF helper
calls the XRECORD inspector before returning, preserving the original lifetime
of its open input stream and readback state. The GBK split manifest preserves
114 other function bodies.

The pre-change and refactored selectors were separately compiled at `-O0`
against the same copied normal adapter object and libraries. Their output is
byte-identical and both exit 1: AC1018 fails to write its generated XRECORD,
while AC1021 completes entity readback/output and both ASCII and binary
XRECORD output checks. The refactored selector linked against copied Debug
ASan/UBSan objects produces the same output, with no sanitizer diagnostic.
These scratch selectors are not passing full-suite or AC1018 evidence.

Two scratch-only negative controls modify the observed values after reading,
one appending a character to the target entity's raw text and the other to
the XRECORD raw value. The first triggers the retained target-DXF assertion;
the second triggers both retained ASCII and binary XRECORD assertions for
AC1021. The normal unmodified refactored selector matches the pre-change
output. These controls check assertion reachability for that local vector;
they do not mutate production writers or establish independent DWG producer
interoperability.

The temporary logs under `/private/tmp/pr106-tvtu-control/` may disappear.
Original, refactored and ASan outputs share SHA-256
`ef3300efefb52341f26733270611969c29ba22216e4e3151a0bb0649b97e7f9f`;
the entity and XRECORD negative logs have SHA-256
`17e3c6949796d026cc8e47be5affb96c5ec8f26863a8441f5ac0ea77a6155864`
and `73f639be2fc494e35f211df05ed3438c7e50272a79280b2ec2fe155b77f4bb04`.
