# Modern dimension HEADER doubles

ODA Open Design Specification v5.4.1 section 9 places DIMFXL and DIMJOGANG
in the R2007+ HEADER and DIMALTMZF and DIMMZF in the R2010+ HEADER.
These controls qualify the four scalar fields in AC1024, AC1027 and AC1032.
Earlier versions and DXF operations remain outside this evidence.

Three profiles produce nine DWGs. LibreDWG and the public HEADER callback
check the values in each file and its same-version ODA resave. ODA replaces
a zero DIMJOGANG with its default of pi/4 on resave. The oracle checks that
normalization explicitly. Other HEADER settings and application behavior
remain outside the profile.

Run `ctest -R '^libdxfrw_dwg_header_modern_dimension_native$' --output-on-failure`
with the DWG header units oracle enabled.
