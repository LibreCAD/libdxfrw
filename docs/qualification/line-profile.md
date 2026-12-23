# LINE geometry and common properties

The bounded model-space profile covers start and end coordinates, thickness,
extrusion, ACI color, lineweight, linetype scale, visibility and the three
built-in linetype modes. The three lines exercise defaults and distinct
nondefault values. The source does not supply EED, reactors, extension
dictionaries, truecolor, material or visual-style references.

The independent DXF test creates ASCII and binary input using ezdxf 1.4.4,
checks public callbacks, projects each input to both output encodings and
checks the output fields and model-space/layer ownership with ezdxf. The
six versions use both bounded HEADER and ENTITIES input and complete ezdxf
drawings with the explicit raw MATERIAL capture policy. The projection retains
the three LINEs only. The default MATERIAL profile is preserved as raw data.
The DWG test writes all six tracked versions, checks fields and ownership with
LibreDWG and public callbacks, and repeats the checks after same-version ODA
resaves. The resaves derive from generated drawings. Custom linetypes,
other common entity data and arbitrary drawing graphs need separate evidence.

```sh
ctest -R 'libdxfrw_(independent_dxf_line_profile|dwg_line_profile_oda)$' --output-on-failure
```
