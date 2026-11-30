// SPDX-License-Identifier: GPL-2.0-or-later
// Research generator; use with a separately installed, pinned ACadRust checkout.
// Its output is synthetic peer evidence, not an AutoCAD/ODA witness.
use acadrust::entities::{CellStyle, CellStylePropertyFlags as P, EntityType, Table, TableCell};
use acadrust::types::{Color, DxfVersion, Vector3};
use acadrust::{CadDocument, DwgWriter, DxfWriter, DwgReader};
use std::io::Cursor;
fn main() {
    let base = std::env::args().nth(1).expect("usage: p5-cell-style-peer-probe OUTPUT_DIRECTORY");
    std::fs::create_dir_all(&base).expect("output directory");
    for (name, flags) in [("empty", P::empty()), ("color", P::CONTENT_COLOR), ("style", P::TEXT_STYLE), ("both", P::CONTENT_COLOR | P::TEXT_STYLE)] {
        let mut doc = CadDocument::with_version(DxfVersion::AC1018);
        let mut table = Table::new(Vector3::ZERO, 2, 2);
        let mut cell = TableCell::text("CELL_PROBE");
        let mut style = CellStyle::new();
        style.property_flags = flags; style.text_style_name = "Standard".to_string();
        style.content_color = Color::from_index(3);
        if !flags.is_empty() { cell.style = Some(style); }
        table.rows[1].cells[1] = cell;
        let handle = doc.add_entity(EntityType::Table(Box::new(table))).expect("table");
        DwgWriter::write_to_file(format!("{base}/{name}.dwg"), &doc).expect("dwg");
        DxfWriter::new(&doc).write_to_file(format!("{base}/{name}.dxf")).expect("dxf");
        let bytes = std::fs::read(format!("{base}/{name}.dwg")).unwrap();
        let parsed = DwgReader::from_stream(Cursor::new(bytes)).read().expect("peer read");
        let Some(EntityType::Table(table)) = parsed.get_entity(handle) else { panic!("missing table"); };
        println!("{} cell={:?}", name, table.rows[1].cells[1].style.as_ref().map(|s| (s.override_flags, s.text_style_handle, s.text_style_name.clone())));
    }
}
