# LibreCAD exact DXF code-page integration

The tested eight-file patch is committed as
`cccfe2805ec0541a18490707108c8d0a6bb11dc0` on the local LibreCAD branch
`codex/cad-parity-integration`, atop the verified planar extraction
`a01f6762`. The integrated tree matches the tree that both builds
compiled. Restore the [Git bundle](librecad-exact-dxf-codepage-integration.bundle)
after restoring the [parent commit](r62-planar-source-downstream-integration-2026-12-03.md).
A fresh bare repository verified the import and exact patch.

Both clean macOS arm64 CMake/Ninja builds linked the production
LibreCAD.app, FileIO test executable and actual-window menu probe. The
system build loaded the pinned installed codec `96fe0e3a6` in both runtime
checks. The bundled build uses its own codec. The focused FileIO checks
passed 44 assertions in three cases for the installed provider and
29 assertions in three cases for the bundled provider.

The actual File menu opens the exact ASCII and Binary ISO8859-4 drawing
with the expected text on the installed provider and preserves source
bytes. The bundled action reports unavailable before opening a chooser
or creating a drawing. The ordinary and legacy choices retain their
respective mappings. The [build receipt](p0-c05-librecad-exact-dxf-codepage-integration-2026-12-03.json)
pins the executable hashes and build results. The scoped menu and
command history replay also records the actual advisory route.

```sh
git bundle verify "$bundle"
git fetch --no-tags "$bundle" refs/heads/codex/cad-parity-integration:refs/heads/codex/cad-parity-integration
```

The observed window path uses offscreen Qt on macOS. Independent native
file dialogs, packaged application launch, other platforms and broader
code-page and OLE behavior retain their respective gates.
