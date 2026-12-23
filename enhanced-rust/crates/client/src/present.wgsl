// The finished picture in the window.

struct View {
    // left, top, width, height in window pixels
    place: vec4<f32>,
    // 1: smooth, 0: sharp
    smooth_: vec4<f32>,
}
@group(0) @binding(0) var picture: texture_2d<f32>;
@group(0) @binding(1) var between: sampler;
@group(0) @binding(2) var<uniform> view: View;

@vertex
fn corner(@builtin(vertex_index) i: u32) -> @builtin(position) vec4<f32> {
    return vec4<f32>(f32(i32(i & 1u) * 4 - 1), f32(i32(i >> 1u) * 4 - 1), 0.0, 1.0);
}

@fragment
fn pixel(@builtin(position) position: vec4<f32>) -> @location(0) vec4<f32> {
    let size = vec2<f32>(textureDimensions(picture));
    let uv = (position.xy - view.place.xy) / view.place.zw;
    var at = uv * size;
    if view.smooth_.x < 0.5 {
        // Square pixels with edges one window pixel wide, at any size.
        let seam = floor(at + 0.5);
        at = seam + clamp((at - seam) * view.place.zw / size, vec2<f32>(-0.5), vec2<f32>(0.5));
    }
    let color = textureSampleLevel(picture, between, at / size, 0.0);
    let inside = all(uv >= vec2<f32>(0.0)) && all(uv < vec2<f32>(1.0));
    return select(vec4<f32>(0.0, 0.0, 0.0, 1.0), color, inside);
}
