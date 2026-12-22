# Dimension HEADER integer settings

The twenty settings DIMTOL, DIMLIM, DIMTIH, DIMTOH, DIMSE1, DIMSE2,
DIMTAD, DIMZIN, DIMAZIN, DIMALT, DIMALTD, DIMTOFL, DIMSAH, DIMTIX,
DIMSOXD, DIMDEC, DIMTDEC, DIMALTU, DIMALTTD and DIMAUNIT use DXF
group 70. ODA Open Design Specification v5.4.1 section 9 describes
the versioned DWG bit and bit-short fields.

Three profiles exercise asymmetric flags and precision settings across
AC1015 through AC1032. The DXF oracle checks 72 ASCII and binary
conversions against ezdxf 1.4.4 definitions and tag readers. The DWG
oracle checks 18 generated files and 18 ODA same-version resaves using
LibreDWG and the libdxfrw public header callback.

Run `ctest -R 'libdxfrw_(independent_header_dimension_flags|dwg_header_dimension_flags_native)' --output-on-failure`.
Enable the independent DXF oracle and DWG header units oracle for the
corresponding checks. These scalar settings carry no ownership references.

## Dimension layout settings

The `--layout` profile also checks DIMJUST, DIMALTZ, DIMUPT, DIMFRAC,
DIMLUNIT, DIMDSEP, DIMTMOVE, DIMSD1, DIMSD2, DIMTOLJ, DIMTZIN,
DIMALTTZ, DIMATFIT and DIMADEC. The fourteen group-70 settings use the
same six versions and three asymmetric profiles. The independent DXF oracle
checks 72 conversions. LibreDWG and public callbacks check 18 generated DWGs
and 18 ODA same-version resaves. The DWG B fields are DIMUPT, DIMSD1 and
DIMSD2, with the other fields encoded as BS. DIMFRAC was added to the
coverage inventory from the ODA section 9 HEADER definition and ezdxf
1.4.4 group-70 definition.

Run `ctest -R 'libdxfrw_(independent_header_dimension_layout|dwg_header_dimension_layout_native)' --output-on-failure`.
