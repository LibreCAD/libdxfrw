# HEADER scale and dimension scalars

The fields LTSCALE, CMLSCALE, CELTSCALE, DIMSCALE, DIMASZ, DIMEXO,
DIMDLI, DIMRND, DIMEXE, DIMDLE, DIMTP, DIMTM, DIMTXT, DIMCEN, DIMTSZ,
DIMLFAC, DIMTVP, DIMTFAC, DIMGAP, DIMALTF, PDSIZE, PLINEWID, THICKNESS,
TRACEWID, SKETCHINC, FILLETRAD, CHAMFERA through CHAMFERD, ELEVATION,
PELEVATION, DIMALTRND and PSVPSCALE use group 40 in DXF and BD in DWG. ODA Open Design
Specification v5.4.1 section 9 lists their DWG order and types. The pinned
ezdxf 1.4.4 header map supplies the versioned DXF group definitions.

The DXF oracle creates three asymmetric HEADER profiles, checks both input
encodings, observes the typed values, and checks both output encodings with
ezdxf's tag readers. This gives 72 conversions across AC1015 through AC1032.
PSVPSCALE uses three positive scale values in all six versions.
The DWG oracle checks 18 generated files and 18 same-version ODA resaves
using LibreDWG and libdxfrw callbacks. The profiles include fractional,
default, negative and zero values.

Run `ctest -R 'libdxfrw_(independent_header_scales|dwg_header_scales_native)' --output-on-failure`
with `LIBDXFRW_ENABLE_INDEPENDENT_DXF_ORACLE` and
`LIBDXFRW_ENABLE_DWG_HEADER_UNITS_ORACLE` enabled. The former requires
ezdxf 1.4.4 and the latter requires LibreDWG and ODA File Converter.

These are scalar HEADER operations without ownership references. Generated
files and their resaves do not establish arbitrary drawing graph closure or
independent producer provenance for complete drawings.
