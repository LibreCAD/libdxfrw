# Selected legacy raster source and owner census

This is a source/owner inventory for the selected ACadSharp AC1014 and AC1015
sample pair, not an output qualification. It compares their IMAGE graph via
LibreDWG, checks the AC1015 ASCII and Binary source graph with ezdxf, reruns
current source wire controls and observes strict destination-preserving refusal.
LibreDWG reports no EED on the six selected records; this is not physical proof: APPID/LAYER EED checks are
locally generated wire controls and a code-owner crosswalk, not native EED proof.
Only the IMAGEDEF owner token role is checked; other DWG links are checked
for resolved targets. Generated wire and DXF checks do not prove those token
roles. The DXF comparison does not check dictionary or IMAGEDEF reactor lists;
their observation here is limited to the DWG peer. The current graph and its producer-build provenance remain unqualified.

Reproduce in a disposable checkout with the recorded Git objects and external
inputs available:

```sh
/private/tmp/libdxfrw-ezdxf-venv-20261128/bin/python -B \
  tools/research/p6a_image_owner_census/verify.py \
  --repo "$CODEC_REPO" --samples "$ACADSHARP_SAMPLES" --output "$REPORT"
```

The verifier pins all four input hashes, LibreDWG, the installed converter and
library and all 791 current source/build/test inputs. It also compares the actual
converter build-source snapshot with the same manifest, checks the CMake cache source,
and checks the loaded library in each CLI invocation. The source tree,
converter and library must be rebound and the controls rerun or reopened after
any relevant input changes. The tool retains no generated fixture. Its eight
per-source semantic negatives change a detached LibreDWG JSON copy, followed by
a comparison of the unmodified decode; they do not modify or repair a DWG or
establish a native reimport. Current-source wire tests are separately compiled.

The user-confirmed remote ObjectARX host is not profiled in these observations;
the P6-A native witness packet has not run. Preserve those witness and output
exit gates and the reported ODA versus observed IMAGEDEF owner-role discrepancy.

Strict-refusal case stdout and stderr are captured in memory during the run;
only their hashes are retained. Raw hashes are run-specific, including dyld
process IDs. A second stderr hash replaces only `dyld[<digits>]` with
`dyld[PID]`; other output may still vary, so it is not a general exact-output
guarantee. Each rerun independently checks the exit code, refusal diagnostic,
loaded library and preserved destination sentinel.
