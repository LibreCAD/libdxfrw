#[path = "support/twin.rs"]
mod twin;
use dwg::entities::DecodedEntity;
use dwg::objects::table_content::{TableCellContentKind, TableValueData};
fn main() {
    let root = std::env::args().nth(1).expect("corpus directory");
    for drawing in twin::drawings(std::path::Path::new(&root)).expect("drawing") {
        for (handle, item) in drawing.class_records("TABLECONTENT") {
            if let DecodedEntity::TableContent(table) = item {
                for (r, row) in table.rows.iter().enumerate() {
                    for (c, cell) in row.cells.iter().enumerate() {
                        for (i, content) in cell.contents.iter().enumerate() {
                            if let TableCellContentKind::Value(value) = &content.kind {
                                if let TableValueData::String(text) = &value.data {
                                    println!("{} 0x{:X} cell={r},{c},{i} flags={:?} type={} string={text:?}",drawing.name,handle,value.flags,value.data_type);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
