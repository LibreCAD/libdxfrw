# Modern dimension HEADER doubles

ODA Open Design Specification v5.4.1 section 9 places DIMFXL and DIMJOGANG
in the R2007+ HEADER and DIMALTMZF and DIMMZF in the R2010+ HEADER.
These controls qualify DIMFXL and DIMJOGANG in AC1021, AC1024, AC1027 and
AC1032, and DIMALTMZF and DIMMZF in AC1024, AC1027 and AC1032. Earlier
versions remain outside the DWG evidence. DIMFXL and DIMJOGANG also have
ASCII and binary DXF read and write checks for those four versions.

Three profiles produce twelve DWGs. LibreDWG and the public HEADER callback
check the values in each file and its same-version ODA resave. The AC1021 controls check
the two fields defined for R2007. ODA replaces
a zero DIMJOGANG with its default of pi/4 on resave. The oracle checks that
normalization explicitly. Other HEADER settings and application behavior
remain outside the profile.

Run `ctest -R '^libdxfrw_dwg_header_modern_dimension_native$' --output-on-failure`
with the DWG header units oracle enabled.

Run `ctest -R '^libdxfrw_independent_header_modern_dimension$' --output-on-failure`
with the independent DXF oracle enabled. Its 48 conversions use ezdxf 1.4.4
to check group codes, values, version and output encoding.
