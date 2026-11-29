use dwg::{DwgFile, Version};
fn main() {
    let args: Vec<String> = std::env::args().collect();
    let file = DwgFile::open(&args[1]).expect("open");
    assert_eq!(file.version(), Version::R2018);
    let handle = u64::from_str_radix(args[3].trim_start_matches("0x"), 16).expect("hex handle");
    let matches: Vec<_> = file.all_objects().expect("object stream").expect("walk").into_iter()
        .filter(|o| o.handle.value == handle).collect();
    assert_eq!(matches.len(), 1);
    let object = &matches[0];
    let split = dwg::string_stream::locate(&object.raw, Version::R2018);
    std::fs::write(&args[2], &object.raw).expect("write scratch frame");
    println!("handle=0x{:X} stream_offset={} bytes={} mc_width={} string_start={} string_end={}",
        handle, object.stream_offset, object.raw.len(), object.mc_width(),
        split.as_ref().map_or_else(|| "none".to_string(), |s| s.start_bit.to_string()),
        split.as_ref().map_or_else(|| "none".to_string(), |s| s.end_bit.to_string()));
}
