# Selected AC1021 FIELD identity and owner census

This selected profile reuses an externally held AutoCAD 2007 metric drawing;
it does not provide a drawing, establish value/string grammar, qualify FIELD
output, or close the parent P5-B gate. The forwarding adapter subclass calls
the normal base handler, but is a different dynamic type. The separate ordinary
CLI refusal is a different invocation and not a same-instance retry test.
LibreDWG minJSON gives an independent handle/member comparison; evaluator
labels are its decoded observations, not validated field semantics.

Configure a clean source checkout whose production, build and test inputs are
byte-identical to the recorded integration snapshot, then build with normal
warnings-as-errors:

```
cmake -S "$CODEC" -B "$BUILD" -G Ninja -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DBUILD_SHARED_LIBS=ON -DLIBDXFRW_BUILD_TESTS=OFF \
  -DLIBDXFRW_BUILD_DOC=OFF -DLIBDXFRW_BUILD_DWG2DXF=ON \
  -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" -j 4
python3 tools/research/p5b_field_census/verify.py --codec-repo "$CODEC" \
  --source "$METRIC_DWG" --output "$REPORT"
```

The current verifier pins the named local macOS build and LibreDWG artifacts;
use its recorded paths and hashes, or revise/revalidate the script for another
independently built snapshot. It checks the 791-input source/test manifest,
actual checkout and relevant untracked/ignored paths. Any relevant input change
requires a fresh build and new evidence or reopening this inventory. Producer
attribution and the edited-source ODA results are historical receipts, not new
runs. Source data and intermediate decoded drawing output remain outside Git.
