# Extension-graph enter profile split validation

Baseline: `bc4f6e2b9f1efcf0f6c0d9179085be14f3af8a37`. The graph-enter phase delegates the existing PLOTSETTINGS/RASTERVARIABLES/WIPEOUTVARIABLES/SUNSTUDY checks and subsequent MATERIAL/DBCOLOR checks to two private helpers. The original branch priority, rejection callback, selected state and common staging sequence remain in place. The scanner changes the coordinator from 601 to 386 lines, with helpers of 132 and 98 lines.

`/private/tmp/pr106-enter-profiles-extract.py` reverses both moves and compares the entire original fragment byte for byte. The scratch adapter compiled under C++17 with `-Wall -Wextra -pedantic -Werror`.

The actual extracted helpers were exercised by the constructed control `/private/tmp/pr106-enter-profiles-control/direct.cpp`: valid and invalid plot, raster, wipeout, material and DBCOLOR profiles; a SUNSTUDY refusal; and overlapping-frame priority cases. All 13 cases passed with identical normal and ASan/UBSan output (`direct.log`, `direct-asan.log`). A scratch-only combined plot/material bypass caused both invalid and priority cases to be incorrectly accepted, and the control failed (`mutant.log`). These constructed cases are not independent producer or whole-graph qualification.

Separately compiled parent and final adapters linked against the same copied test/core libraries passed four fixture selectors with byte-identical logs: direct-NOD raster, direct-NOD wipeout, default plot-style layer graph and DBCOLOR external evidence gate. A locally authored AC1027 SUNSTUDY graph also passed parent and final output/readback with identical logs; forcing rejection specifically for the moved SUNSTUDY helper route made that fixture fail (`sun-mutant.log`). Logs are under `/private/tmp/pr106-enter-profiles-control/`.

The final contextual verifier `/private/tmp/pr106-enter-profiles.manifest` preserved five other function bodies (`/private/tmp/pr106-enter-profiles-control/verifier.log`). Seven registered SUNSTUDY, DBCOLOR, plot-style, raster, wipeout, MATERIAL and PLOTSETTINGS selectors passed 7/7 in Release and 7/7 in ASan/UBSan (`release-ctest.log`, `asan-ctest.log`).

The golden comparison found zero changed cells across 28 committed and 29 local inputs (`/private/tmp/pr106-enter-profiles-control/golden.log`). A concurrently developed local-roundtrip guard fix landed after the initial golden writer build; the isolated local-roundtrip test object was explicitly rebuilt from that stable corrected source before comparison (`golden-local-rebuild.log`).
