use dwg::{DwgFile, Version};
fn main() {
    let args: Vec<String> = std::env::args().collect();
    let file = DwgFile::open(&args[1]).expect("open");
    assert_eq!(file.version(), Version::R2018);
    let matches: Vec<_> = file.all_objects().expect("object stream").expect("walk").into_iter()
        .filter(|o| o.handle.value == 0x9b).collect();
    assert_eq!(matches.len(), 1);
    let object = &matches[0];
    let split = dwg::string_stream::locate(&object.raw, Version::R2018).expect("string stream");
    std::fs::write(&args[2], &object.raw).expect("write scratch frame");
    println!("handle=0x9B stream_offset={} bytes={} string_start={} string_end={}",
        object.stream_offset, object.raw.len(), split.start_bit, split.end_bit);
}
