// The console's video chip, one pixel at a time: two tiled pages and 256
// sprites in four priorities, read straight from the machine's memory.
// Colours are 5-bit until the end, as in the chip, so the picture is exact.

struct Frame {
    // x scroll, y scroll, attributes, control
    pages: array<vec4<u32>, 2>,
    // tile map, attribute map, graphics segment, 0
    maps: array<vec4<u32>, 2>,
    // sprite graphics segment, blend weight of 32, fade, 0
    rest: vec4<u32>,
    // where each priority's sprites end in the list
    ends: vec4<u32>,
    // x | y << 16, tile, attributes, 0; by priority, then as in sprite memory
    sprites: array<vec4<u32>, 256>,
}

@group(0) @binding(0) var memory: texture_2d<u32>; // a word a texel, 2048 a row
@group(0) @binding(1) var<uniform> frame: Frame;

const CLEAR: u32 = 0x8000u;

fn word(a: u32) -> u32 {
    return textureLoad(memory, vec2<u32>(a & 2047u, (a >> 11u) & 2047u), 0).r;
}

fn byte_of(base: u32, i: u32) -> u32 {
    return (word(base + (i >> 1u)) >> (8u * (i & 1u))) & 0xFFu;
}

// Tile sizes in pixels.
fn size_of(attributes: u32) -> vec2<u32> {
    return vec2<u32>(8u << ((attributes >> 4u) & 3u), 8u << ((attributes >> 6u) & 3u));
}

// The palette word of a tile's pixel; `at` counts from its corner on screen.
fn tile_pixel(segment: u32, tile: u32, attributes: u32, at: vec2<u32>) -> u32 {
    let size = size_of(attributes);
    let bits = 2u * ((attributes & 3u) + 1u);
    var p = at;
    if (attributes & 4u) != 0u { p.x = size.x - 1u - p.x; }
    if (attributes & 8u) != 0u { p.y = size.y - 1u - p.y; }
    let row_words = bits * size.x / 16u;
    let base = segment * 0x40u + row_words * (size.y * tile + p.y);
    let bit = p.x * bits;
    let pair = (byte_of(base, bit >> 3u) << 8u) | byte_of(base, (bit >> 3u) + 1u);
    let index = (pair >> (16u - bits - (bit & 7u))) & ((1u << bits) - 1u);
    let bank = ((attributes & 0xF00u) >> 4u) & ~((1u << bits) - 1u);
    return word(0x2B00u + ((bank + index) & 0xFFu));
}

// `top` over `bottom`; blending only mixes two solid pixels.
fn over(bottom: u32, top: u32, blend: bool) -> u32 {
    if (top & CLEAR) != 0u { return bottom; }
    if !blend || (bottom & CLEAR) != 0u { return top; }
    let a = frame.rest.y;
    var out = 0u;
    for (var shift = 0u; shift < 15u; shift += 5u) {
        let mixed = ((32u - a) * ((bottom >> shift) & 31u) + a * ((top >> shift) & 31u)) >> 5u;
        out |= mixed << shift;
    }
    return out;
}

fn page(i: u32, priority: u32, at: vec2<u32>, bottom: u32) -> u32 {
    let p = frame.pages[i];
    let control = p.w;
    if (control & 8u) == 0u { return bottom; }
    var attributes = p.z;
    let size = size_of(attributes);
    let on_page = vec2<u32>((at.x + p.x) & 511u, (at.y + p.y) & 255u);
    let cell = on_page / size;
    let index = select(cell.x + cell.y * (512u / size.x), 0u, (control & 4u) != 0u);
    var blend = (control & 0x100u) != 0u;
    if (control & 2u) == 0u { // each tile has a byte of its own attributes
        let own = (word(frame.maps[i].y + (index >> 1u)) >> (8u * (cell.x & 1u))) & 0xFFu;
        attributes = (attributes & 0xFFFFF0F3u) | ((own >> 2u) & 0xCu) | ((own << 8u) & 0xF00u);
        blend = (own & 0x40u) != 0u;
    }
    if ((attributes >> 12u) & 3u) != priority { return bottom; }
    let tile = word(frame.maps[i].x + index);
    return over(bottom, tile_pixel(frame.maps[i].z, tile, attributes, on_page % size), blend);
}

@vertex
fn corner(@builtin(vertex_index) i: u32) -> @builtin(position) vec4<f32> {
    return vec4<f32>(f32(i32(i & 1u) * 4 - 1), f32(i32(i >> 1u) * 4 - 1), 0.0, 1.0);
}

@fragment
fn pixel(@builtin(position) position: vec4<f32>) -> @location(0) vec4<f32> {
    let at = vec2<u32>(position.xy);
    var color = CLEAR;
    var s = 0u;
    for (var priority = 0u; priority < 4u; priority++) {
        color = page(0u, priority, at, color);
        color = page(1u, priority, at, color);
        for (; s < frame.ends[priority]; s++) {
            let sprite = frame.sprites[s];
            let inside = (at - vec2<u32>(sprite.x & 0xFFFFu, sprite.x >> 16u)) & vec2<u32>(511u);
            if all(inside < size_of(sprite.z)) {
                color = over(color, tile_pixel(frame.rest.x, sprite.y, sprite.z, inside), (sprite.z & 0x4000u) != 0u);
            }
        }
    }
    if (color & CLEAR) != 0u { color = 0u; }
    let five = vec3<u32>((color >> 10u) & 31u, (color >> 5u) & 31u, color & 31u);
    let eight = (five << vec3<u32>(3u)) | (five >> vec3<u32>(2u));
    return vec4<f32>(vec3<f32>(eight - min(eight, vec3<u32>(frame.rest.z))) / 255.0, 1.0);
}
