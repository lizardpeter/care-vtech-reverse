//! Draws machines saved by `care_game --ram yes` with the shader and compares
//! every pixel with the picture the C++ renderer made of the same machine.
//!
//!   cargo run --release -p care-client --example pictures -- care.bin <folder>
#[cfg(target_arch = "wasm32")]
fn main() {}

#[cfg(not(target_arch = "wasm32"))]
fn main() {
    use care_client::gpu::{Gpu, WIDTH};
    use care_game::{Cartridge, Game, Options};
    env_logger::init();
    let [rom, folder] = [1, 2].map(|i| std::env::args().nth(i).expect("care.bin and a folder"));
    let rom = std::fs::read(rom).expect("the cartridge");
    let game = Game::new(&Cartridge::from_files(&[&rom]).unwrap_or_else(|_| panic!("not the cartridge")), Options { two_players: true, faithful: true });
    let memory = game.memory();
    let instance = wgpu::Instance::new(wgpu::InstanceDescriptor::new_without_display_handle());
    let adapter = pollster::block_on(instance.request_adapter(&Default::default())).expect("a graphics card");
    println!("{:?}", adapter.get_info());
    let gpu = pollster::block_on(Gpu::new(&adapter, wgpu::TextureFormat::Rgba8Unorm)).expect("a device");
    gpu.insert(memory);
    let mut files: Vec<_> = std::fs::read_dir(folder).expect("the folder").map(|f| f.expect("a file").path()).collect();
    files.retain(|f| f.extension().is_some_and(|e| e == "ram"));
    files.sort();
    let mut wrong = 0;
    for file in &files {
        let ram = std::fs::read(file).expect("the RAM");
        for (to, from) in memory.iter().zip(ram.chunks_exact(2)) {
            to.set(u16::from_le_bytes([from[0], from[1]]));
        }
        gpu.draw(memory);
        let ppm = std::fs::read(file.with_extension("ppm")).expect("the picture");
        let want = &ppm[b"P6\n320 240\n255\n".len()..];
        let got: Vec<u8> = gpu.photograph().chunks_exact(4).flat_map(|p| [p[0], p[1], p[2]]).collect();
        let different = got.chunks(3).zip(want.chunks(3)).filter(|(a, b)| a != b).count();
        if different > 0 {
            wrong += 1;
            let at = got.chunks(3).zip(want.chunks(3)).position(|(a, b)| a != b).expect("one differs") as u32;
            println!("{}: {different} pixels, first at {}, {}", file.display(), at % WIDTH, at / WIDTH);
        }
    }
    println!("{} pictures, {wrong} different", files.len());
    std::process::exit(i32::from(wrong > 0 || files.is_empty()));
}
