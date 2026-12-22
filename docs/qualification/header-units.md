# DXF HEADER unit and precision variables

The independent oracle uses ezdxf 1.4.4, including its versioned
`HEADER_VAR_MAP`, ASCII and binary tag writers, and independent tag loaders.
The four variables use group 70 in AC1015, AC1018, AC1021, AC1024, AC1027
and AC1032. The test exercises every supported unit and precision value,
including defaults and endpoints, with asymmetric values to detect swaps.

The producer writes a bounded HEADER section. The library parses each value,
reports the typed value before writing, and emits the full HEADER section.
The oracle checks the target version, group codes and values in both input
and output. All four ASCII/binary input and output combinations are exercised
for each version and each of nine value sets, for 216 conversions. These
variables are scalar HEADER settings and contain no ownership references.

Configure with `LIBDXFRW_ENABLE_INDEPENDENT_DXF_ORACLE=ON` and
`LIBDXFRW_EZDXF_PYTHON_EXECUTABLE` pointing to a Python environment with
ezdxf 1.4.4, then run `ctest -R libdxfrw_independent_header_units
--output-on-failure` in the build directory. This qualifies the DXF
operations for these fields only. DWG operations retain their separate
evidence and qualification status.

# DWG HEADER unit and precision variables

ODA Open Design Specification v5.4.1 section 9 defines the four fields as
consecutive BS values. The generated files cover the same nine value sets
in all six writer versions. LibreDWG independently decodes each generated
file. ODA File Converter then resaves each file in its original version.
Both LibreDWG and libdxfrw decode the resave and compare the four values.
The resaves are derived from generated files, so they establish this bounded
field interoperability and do not establish independent drawing provenance.

Configure with `LIBDXFRW_ENABLE_DWG_HEADER_UNITS_ORACLE=ON` and set
`LIBDXFRW_HEADER_UNITS_ODA` and `LIBDXFRW_HEADER_UNITS_DWGREAD` to the
ODA File Converter and LibreDWG executables. Run
`ctest -R libdxfrw_dwg_header_units_native --output-on-failure`.
The test checks 54 generated files and 54 same-version resaves.

# Drafting flags and attribute display mode

The same independent controls also cover ORTHOMODE, REGENMODE, FILLMODE,
QTEXTMODE, MIRRTEXT, LIMCHECK and ATTMODE. The first six are single bits in
ODA section 9 and group 70 in DXF. ATTMODE is BS in DWG and group 70 in DXF.
Four asymmetric profiles cover both values of each bit and all three
ATTMODE values. The DXF test checks 96 conversions across six versions and
four encoding combinations. The DWG test checks 24 generated files and
24 same-version ODA resaves with LibreDWG and libdxfrw.

Append `--flags` to either test command above to run these profiles directly,
or run the `libdxfrw_independent_header_flags` and
`libdxfrw_dwg_header_flags_native` CTest cases with their respective options
enabled. ODA resaves derive from generated files and carry the same provenance
limit as the unit controls.

# Additional drafting settings

PLINEGEN, PSLTSCALE, USRTIMER, SKPOLY, ANGDIR, SPLFRAME, PLIMCHECK,
VISRETAIN and DISPSILH are covered by three asymmetric bit profiles.
The independent DXF test checks 72 conversions and the DWG test checks
18 generated files and 18 same-version ODA resaves across six versions.
Use `--more-flags` for these profiles or run the
`libdxfrw_independent_header_drafting` and
`libdxfrw_dwg_header_drafting_native` CTest cases with the respective
oracle options enabled. The resaves have the same provenance limits as the
unit controls.

SPLFRAME is absent from the pinned DXF reference candidate list. Its
applicability is recorded separately in the inventory from ODA section 9
and the ezdxf 1.4.4 header map.
