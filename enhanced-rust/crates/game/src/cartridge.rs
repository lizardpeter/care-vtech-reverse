/// The assembled cartridge as words.
pub struct Cartridge(Vec<u16>);

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum CartridgeError {
    /// Neither the whole cartridge nor its LOW or HIGH chip, by size.
    Size,
    /// The right size, another content.
    Content,
}

const LOW: usize = 0x40_0000;
const HIGH: usize = 0x20_0000;
const LOW_CRC: u32 = 0xF0F2_BD0F;
const HIGH_CRC: u32 = 0xFFB5_790D;

impl Cartridge {
    /// From `care.bin` (tools/build_rom.py; 6 MiB, or 8 with padding), or
    /// from the two chip dumps in either order.
    pub fn from_files(files: &[&[u8]]) -> Result<Cartridge, CartridgeError> {
        let find = |size: usize| files.iter().copied().find(|f| f.len() == size);
        let (low, high) = match (find(LOW), find(HIGH)) {
            (Some(low), Some(high)) => (low, high),
            _ => {
                let whole = find(0x80_0000).or(find(LOW + HIGH)).ok_or(CartridgeError::Size)?;
                (&whole[..LOW], &whole[LOW..LOW + HIGH])
            }
        };
        if crc32(low) != LOW_CRC || crc32(high) != HIGH_CRC {
            return Err(CartridgeError::Content);
        }
        Ok(Cartridge(low.iter().chain(high).copied().collect::<Vec<_>>().chunks_exact(2).map(|b| u16::from_le_bytes([b[0], b[1]])).collect()))
    }
    pub fn words(&self) -> &[u16] {
        &self.0
    }
}

pub fn crc32(data: &[u8]) -> u32 {
    let mut table = [0u32; 256];
    for (i, t) in table.iter_mut().enumerate() {
        *t = (0..8).fold(i as u32, |c, _| if c & 1 != 0 { 0xEDB8_8320 ^ c >> 1 } else { c >> 1 });
    }
    !data.iter().fold(!0u32, |c, &b| table[((c ^ b as u32) & 0xFF) as usize] ^ c >> 8)
}
