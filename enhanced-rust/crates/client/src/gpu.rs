//! The graphics card: the console's picture drawn by ppu.wgsl at its own
//! size, then put into the window by present.wgsl.
use crate::settings::Look;
use bytemuck::{Pod, Zeroable};
use std::cell::Cell;

pub const WIDTH: u32 = 320;
pub const HEIGHT: u32 = 240;
const ROW: u32 = 2048; // words in a row of the memory texture
const RAM_ROWS: u32 = 0x8000 / ROW;

#[repr(C)]
#[derive(Clone, Copy, Pod, Zeroable)]
struct Frame {
    pages: [[u32; 4]; 2],
    maps: [[u32; 4]; 2],
    rest: [u32; 4],
    ends: [u32; 4],
    sprites: [[u32; 4]; 256],
}

/// The video registers and sprites as the shader wants them.
fn frame(m: &[Cell<u16>]) -> Frame {
    let r = |a: usize| m[a].get() as u32;
    let mut f = Frame::zeroed();
    for i in 0..2 {
        let a = 0x2810 + 6 * i;
        f.pages[i] = [r(a), r(a + 1), r(a + 2), r(a + 3)];
        f.maps[i] = [r(a + 4), r(a + 5), r(0x2820 + i), 0];
    }
    f.rest = [r(0x2822), [8, 16, 24, 32][r(0x282A) as usize & 3], r(0x2830) & 0xFF, 0];
    let control = r(0x2842);
    let mut n = 0;
    for priority in 0..4 {
        for at in (0x2C00..0x3000).step_by(4) {
            let [tile, x, y, attributes] = [0, 1, 2, 3].map(|i| r(at + i));
            if control & 1 == 0 || tile == 0 || attributes >> 12 & 3 != priority {
                continue;
            }
            let (mut x, mut y) = (x, y);
            if control & 2 == 0 {
                // From the middle of the picture to the middle of the sprite.
                let half = |shift: u32| 4 << (attributes >> shift & 3);
                x = 160u32.wrapping_add(x).wrapping_sub(half(4));
                y = 128u32.wrapping_sub(y).wrapping_sub(half(6));
            }
            f.sprites[n] = [x & 511 | (y & 511) << 16, tile, attributes, 0];
            n += 1;
        }
        f.ends[priority as usize] = n as u32;
    }
    f
}

pub struct Gpu {
    pub device: wgpu::Device,
    pub queue: wgpu::Queue,
    memory: wgpu::Texture,
    frame: wgpu::Buffer,
    ppu: wgpu::RenderPipeline,
    ppu_group: wgpu::BindGroup,
    pub picture: wgpu::Texture,
    present: wgpu::RenderPipeline,
    present_group: wgpu::BindGroup,
    place: wgpu::Buffer,
}

impl Gpu {
    pub async fn new(adapter: &wgpu::Adapter, format: wgpu::TextureFormat) -> Result<Gpu, String> {
        let limits = wgpu::Limits::downlevel_webgl2_defaults().using_resolution(adapter.limits());
        let descriptor = wgpu::DeviceDescriptor { required_limits: limits, ..Default::default() };
        let (device, queue) = adapter.request_device(&descriptor).await.map_err(|e| format!("the graphics card refused: {e}"))?;
        let texture = |label, width, height, format, usage| {
            device.create_texture(&wgpu::TextureDescriptor {
                label: Some(label),
                size: wgpu::Extent3d { width, height, depth_or_array_layers: 1 },
                mip_level_count: 1,
                sample_count: 1,
                dimension: wgpu::TextureDimension::D2,
                format,
                usage: wgpu::TextureUsages::TEXTURE_BINDING | usage,
                view_formats: &[],
            })
        };
        let memory = texture("memory", ROW, ROW, wgpu::TextureFormat::R16Uint, wgpu::TextureUsages::COPY_DST);
        let picture = texture(
            "picture",
            WIDTH,
            HEIGHT,
            wgpu::TextureFormat::Rgba8Unorm,
            wgpu::TextureUsages::RENDER_ATTACHMENT | wgpu::TextureUsages::COPY_SRC,
        );
        let uniform = |label, size| {
            device.create_buffer(&wgpu::BufferDescriptor {
                label: Some(label),
                size,
                usage: wgpu::BufferUsages::UNIFORM | wgpu::BufferUsages::COPY_DST,
                mapped_at_creation: false,
            })
        };
        let pipeline = |label, source: wgpu::ShaderModuleDescriptor<'_>, format: wgpu::TextureFormat| {
            let shader = device.create_shader_module(source);
            device.create_render_pipeline(&wgpu::RenderPipelineDescriptor {
                label: Some(label),
                layout: None,
                vertex: wgpu::VertexState { module: &shader, entry_point: Some("corner"), compilation_options: Default::default(), buffers: &[] },
                primitive: Default::default(),
                depth_stencil: None,
                multisample: Default::default(),
                fragment: Some(wgpu::FragmentState {
                    module: &shader,
                    entry_point: Some("pixel"),
                    compilation_options: Default::default(),
                    targets: &[Some(format.into())],
                }),
                multiview_mask: None,
                cache: None,
            })
        };
        let group = |pipeline: &wgpu::RenderPipeline, resources: &[wgpu::BindingResource<'_>]| {
            let entries: Vec<_> =
                resources.iter().zip(0..).map(|(r, binding)| wgpu::BindGroupEntry { binding, resource: r.clone() }).collect();
            device.create_bind_group(&wgpu::BindGroupDescriptor { label: None, layout: &pipeline.get_bind_group_layout(0), entries: &entries })
        };
        let frame = uniform("frame", size_of::<Frame>() as u64);
        let ppu = pipeline("video chip", wgpu::include_wgsl!("ppu.wgsl"), wgpu::TextureFormat::Rgba8Unorm);
        let ppu_group =
            group(&ppu, &[wgpu::BindingResource::TextureView(&memory.create_view(&Default::default())), frame.as_entire_binding()]);
        let place = uniform("place", 32);
        let present = pipeline("window", wgpu::include_wgsl!("present.wgsl"), format);
        let sampler = device.create_sampler(&wgpu::SamplerDescriptor {
            mag_filter: wgpu::FilterMode::Linear,
            min_filter: wgpu::FilterMode::Linear,
            ..Default::default()
        });
        let present_group = group(
            &present,
            &[
                wgpu::BindingResource::TextureView(&picture.create_view(&Default::default())),
                wgpu::BindingResource::Sampler(&sampler),
                place.as_entire_binding(),
            ],
        );
        Ok(Gpu { device, queue, memory, frame, ppu, ppu_group, picture, present, present_group, place })
    }

    fn upload(&self, m: &[Cell<u16>], rows: u32) {
        let words: Vec<u16> = m[..(rows * ROW) as usize].iter().map(Cell::get).collect();
        self.queue.write_texture(
            self.memory.as_image_copy(),
            bytemuck::cast_slice(&words),
            wgpu::TexelCopyBufferLayout { offset: 0, bytes_per_row: Some(ROW * 2), rows_per_image: None },
            wgpu::Extent3d { width: ROW, height: rows, depth_or_array_layers: 1 },
        );
    }
    /// The whole space, once a cartridge is in.
    pub fn insert(&self, m: &[Cell<u16>]) {
        self.upload(m, ROW);
    }

    fn pass(&self, encoder: &mut wgpu::CommandEncoder, target: &wgpu::Texture, pipeline: &wgpu::RenderPipeline, group: &wgpu::BindGroup) {
        let view = target.create_view(&Default::default());
        let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
            color_attachments: &[Some(wgpu::RenderPassColorAttachment {
                view: &view,
                depth_slice: None,
                resolve_target: None,
                ops: wgpu::Operations { load: wgpu::LoadOp::Clear(wgpu::Color::BLACK), store: wgpu::StoreOp::Store },
            })],
            ..Default::default()
        });
        pass.set_pipeline(pipeline);
        pass.set_bind_group(0, group, &[]);
        pass.draw(0..3, 0..1);
    }

    /// Draws the machine's picture at the console's own size.
    pub fn draw(&self, m: &[Cell<u16>]) {
        self.upload(m, RAM_ROWS);
        self.queue.write_buffer(&self.frame, 0, bytemuck::bytes_of(&frame(m)));
        let mut encoder = self.device.create_command_encoder(&Default::default());
        self.pass(&mut encoder, &self.picture, &self.ppu, &self.ppu_group);
        self.queue.submit([encoder.finish()]);
    }

    /// Puts the picture into the window, 4:3 in its middle.
    pub fn show(&self, encoder: &mut wgpu::CommandEncoder, target: &wgpu::Texture, look: Look) {
        let (w, h) = (target.width() as f32, target.height() as f32);
        let mut scale = (w / WIDTH as f32).min(h / HEIGHT as f32);
        if look == Look::WholePixels && scale >= 1.0 {
            scale = scale.floor();
        }
        let (pw, ph) = (WIDTH as f32 * scale, HEIGHT as f32 * scale);
        let place = [((w - pw) / 2.0).floor(), ((h - ph) / 2.0).floor(), pw, ph, f32::from(look == Look::Smooth), 0.0, 0.0, 0.0];
        self.queue.write_buffer(&self.place, 0, bytemuck::cast_slice(&place));
        self.pass(encoder, target, &self.present, &self.present_group);
    }

    /// The picture's pixels, 4 bytes each (tests).
    #[cfg(not(target_arch = "wasm32"))]
    pub fn photograph(&self) -> Vec<u8> {
        let row = (4 * WIDTH).next_multiple_of(256);
        let buffer = self.device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("photograph"),
            size: u64::from(row * HEIGHT),
            usage: wgpu::BufferUsages::COPY_DST | wgpu::BufferUsages::MAP_READ,
            mapped_at_creation: false,
        });
        let mut encoder = self.device.create_command_encoder(&Default::default());
        let layout = wgpu::TexelCopyBufferLayout { offset: 0, bytes_per_row: Some(row), rows_per_image: None };
        encoder.copy_texture_to_buffer(self.picture.as_image_copy(), wgpu::TexelCopyBufferInfo { buffer: &buffer, layout }, self.picture.size());
        self.queue.submit([encoder.finish()]);
        buffer.slice(..).map_async(wgpu::MapMode::Read, |r| r.expect("the picture can be read"));
        self.device.poll(wgpu::PollType::wait_indefinitely()).expect("the graphics card answers");
        let bytes = buffer.slice(..).get_mapped_range().expect("just mapped");
        bytes.chunks_exact(row as usize).flat_map(|r| &r[..4 * WIDTH as usize]).copied().collect()
    }
}
