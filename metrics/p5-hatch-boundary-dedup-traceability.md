# P5.4 HATCH and MPOLYGON boundary-control traceability

## Scope and retained profiles

Commit `7fe077fbfa40309826d7ebcfad97986653cee5c4` replaced two duplicated `checkBoundary<T>` test helpers with `checkHatchBoundary<Probe>` in `tests/support/dwg_hatch_boundary_controls.h`. Its parent is `f617edcbb3330964091ef3618a0c05f902efa4c1`. At audit head `93f4cd3ea59cd3f121809387bbf2dc79b09b36e3`, both test drivers and the shared header are byte-identical to the commit. No test registration was removed.

The two original helper bodies, at parent `tests/dwg_hatch_ellipse_edge_dwg_tests.cpp:19` and `tests/dwg_hatch_pattern_angle_units_tests.cpp:30`, match the retained body byte-for-byte after substituting `Probe h` for `BoundaryProbe<T> h`. The retained drivers supply `BoundaryProbe<DRW_Hatch>` and `BoundaryProbe<DRW_MPolygon>` explicitly. Both continue to run AC1015, AC1018, AC1021, AC1024, AC1027 and AC1032 in that order, HATCH before MPOLYGON; a failure short-circuits the remaining type/version cases. The drivers also retain their separate ellipse and pattern-angle tests; this mapping concerns only the merged boundary helper.

| Parent ellipse helper lines | Parent pattern helper lines | Shared header lines | Retained control |
|---:|---:|---:|---|
| 29 | 40 | 20 | Boundary data encode succeeds before the sentinel is appended. |
| 32 | 43 | 23 | Loop count, loop flags and four edge records are read in order. |
| 33–34 | 44–45 | 24–25 | Line-edge tag and both 2D endpoints match. |
| 35–36 | 46–47 | 26–27 | Arc-edge tag, center, radius, start/end angles and direction match. |
| 37–39 | 48–50 | 28–30 | Ellipse-edge tag, center, major-axis components, ratio, start/end parameters and direction match. |
| 40–41 | 51–52 | 31–32 | Spline tag, degree, rational/periodic bits and knot/control-point counts match. |
| 42–43 | 53–54 | 33–34 | All six expected knot values and six control-point coordinates match in order. |
| 44–46 | 55–57 | 35–37 | For versions newer than AC1021, the extra count and four following values are zero. |
| 48 | 59 | 39 | Boundary-handle **count** is two, followed by the exact `0xA1B2C3D4` sentinel and good buffer state. This body check does not independently compare the two handle values. |

The comparison can be repeated with Python from a checkout containing the pinned revisions:

```python
import subprocess
get = lambda rev, path: subprocess.check_output(
    ["git", "show", f"{rev}:{path}"], text=True)
shared = get("7fe077fbf", "tests/support/dwg_hatch_boundary_controls.h")
body = shared[shared.index("    Probe h;"):shared.index("\n}\n} // namespace")]
body = body.replace("    Probe h;", "    BoundaryProbe<T> h;", 1)
for path in ("tests/dwg_hatch_ellipse_edge_dwg_tests.cpp",
             "tests/dwg_hatch_pattern_angle_units_tests.cpp"):
    before = get("7fe077fbf^", path)
    begin = before.index("    BoundaryProbe<T> h;",
                         before.index("template<class T> bool checkBoundary("))
    end = before.index("\n}\n", begin)
    assert before[begin:end] == body
```

## Historical mutation evidence and limits

The plan checkpoint records a disposable writer-only mutation of the encoded ellipse ratio. The surviving `/private/tmp/pr106-hatch-shared-mutant-ctest.log` (SHA-256 `7a35e1118b6bc6433d3b556aab82d651308974fa8ffec65e306bec34597ad268`) reports both registered CTests failing with `boundary fields failed revision 13` (AC1015). The surviving mutant build log (SHA-256 `253135afeaede647a09e1179d7b4e9a201a69eadd08e110b4a44f4becd3197b6`) shows `src/entities/drw_entities_mpolygon.cpp` rebuilt and both tests linked. The exact historical mutation diff was not retained in the inspected artifacts, so its particular ellipse-ratio change is attributed to the plan checkpoint rather than reconstructed from that log.

The baseline CTest log SHA-256 is `1b70954536465e89b58023b7e751294326d55094cd9a295c977d8b4c2ee48eaf`; after the recorded restoration, the surviving restored log SHA-256 is `6d3953bab87bbbac29cb578a2954f7fd2800a3c4a7e407dc773885672974582e`. Both show 2/2 passing. Separate normal and ASan/UBSan logs report 2/2 passing (SHA-256 `9c3d8842061d7453628ac37d29ea05a22bcd1469c5e87b1552189914932c6123` and `4b8c79702cad4ebf2882ce41a6297a3056e7f18573034b0a0bcf0e73ee878241`). Scratch logs are not committed and may disappear.

Because HATCH is evaluated first and both mutant runs stop at AC1015, the mutation evidence demonstrates detection by the retained first HATCH boundary check only; it does not separately demonstrate detection for MPOLYGON or the five later versions. It also does not individually mutate the remaining line, arc, spline, handle-count or sentinel checks. No mutation, build or test was run during this audit.

## Independent per-profile fixture mutation (2026-12-11)

A separate scratch harness included the retained shared control and called each `BoundaryProbe<DRW_Hatch>` and `BoundaryProbe<DRW_MPolygon>` independently for AC1015, AC1018, AC1021, AC1024, AC1027 and AC1032, avoiding the registered drivers' first-failure short circuit. Linked against the existing local uninstrumented static library, the unchanged control returned true in all 12 calls. A separate scratch copy of the header changed only the constructed ellipse ratio from `.5` to `.625`, leaving the retained expected decoded ratio at `.5`; all 12 calls returned false. The test harness itself required the expected outcome for every call and exited successfully in both runs.

Commands used `clang++ -std=c++17 -Isrc -I<scratch-header-dir> /private/tmp/pr106-hatch-profile-control.cpp /private/tmp/libdxfrw-pr106-p5-uninstrumented/libdxfrw.a -o <scratch-executable>` for each header, then ran the clean executable without arguments and the mutant with an argument. Scratch artifact SHA-256 values: harness `16a5889fb36de65897653175ec94a2c35c020a29fa52a38c2343064261d05734`; mutant header `840bf618d8076ff83ba75fa2f70ffcad1c8191f9e564bffd1b27fe746ce8a9a2`; clean log `64ed4066f274d811fcbc1a14374de1ebf650cf0c2a60b83d43a7f547db3a95af`; mutant log `e835aba84fc1ba717d075501a14d19fe676519d9ff5f195411219f54abf81bff`. These `/private/tmp` artifacts are not part of the release and may disappear.

This closes the earlier first-HATCH-only reachability limitation for this **fixture-input mismatch** across these type/version calls. It is not a production writer mutation, an independent DWG producer witness, or evidence for other boundary fields; the previous historical writer-only mutation remains separately limited as described above.
