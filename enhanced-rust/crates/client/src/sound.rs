//! The console's sound at the rate of the device that plays it.
use care_game::SOUND_RATE;
use std::collections::VecDeque;
use std::sync::{Arc, Mutex};

/// Stereo samples ready for the device, shared with its thread.
pub type Queue = Arc<Mutex<VecDeque<[f32; 2]>>>;

/// How much sound waits for the device, in seconds: enough to ride out an
/// uneven frame, little enough not to be heard as late.
const WAITING: f64 = 0.04;

/// Makes device samples, each the average of the console samples it covers.
/// The game's clock and the device's never agree exactly, so the rate leans a
/// little (at most 0.5%, which cannot be heard) to keep the queue at WAITING.
pub struct Resampler {
    rate: f64,
    sum: [f64; 2],
    filled: f64,
}

impl Resampler {
    pub fn new(rate: u32) -> Resampler {
        Resampler { rate: rate as f64, sum: [0.0; 2], filled: 0.0 }
    }

    /// `waiting`: device samples not played yet.
    pub fn take(&mut self, chip: &[i16], waiting: usize, volume: f32, mut out: impl FnMut([f32; 2])) {
        let want = self.rate * WAITING;
        let lean = ((waiting as f64 - want) / want).clamp(-1.0, 1.0) * 0.005;
        let step = SOUND_RATE / self.rate * (1.0 + lean);
        let volume = volume as f64 / 32768.0;
        for pair in chip.chunks_exact(2) {
            let mut left = 1.0f64;
            while left > 0.0 {
                let part = left.min(step - self.filled).max(0.0);
                for i in 0..2 {
                    self.sum[i] += part * pair[i] as f64;
                }
                self.filled += part;
                left -= part;
                if self.filled >= step - 1e-9 {
                    out(self.sum.map(|s| (s / self.filled * volume) as f32));
                    self.sum = [0.0; 2];
                    self.filled = 0.0;
                }
            }
        }
    }
}

#[cfg(not(target_arch = "wasm32"))]
pub use native::Speaker;
#[cfg(target_arch = "wasm32")]
pub use web::Speaker;

#[cfg(not(target_arch = "wasm32"))]
mod native {
    use super::*;
    use cpal::traits::{DeviceTrait, HostTrait, StreamTrait};

    /// The system's own sound output: WASAPI on Windows.
    pub struct Speaker {
        queue: Queue,
        resampler: Resampler,
        rate: u32,
        _stream: cpal::Stream,
    }

    impl Speaker {
        pub fn open() -> Result<Speaker, String> {
            #[cfg(target_os = "windows")]
            let host = cpal::host_from_id(cpal::HostId::Wasapi).map_err(|e| e.to_string())?;
            #[cfg(not(target_os = "windows"))]
            let host = cpal::default_host();
            let device = host.default_output_device().ok_or("no sound device")?;
            let config = device.default_output_config().map_err(|e| e.to_string())?;
            let (rate, channels) = (config.sample_rate(), config.channels() as usize);
            let queue = Queue::default();
            let stream = match config.sample_format() {
                cpal::SampleFormat::F32 => play::<f32>(&device, config.into(), channels, queue.clone()),
                cpal::SampleFormat::I16 => play::<i16>(&device, config.into(), channels, queue.clone()),
                cpal::SampleFormat::I32 => play::<i32>(&device, config.into(), channels, queue.clone()),
                cpal::SampleFormat::U8 => play::<u8>(&device, config.into(), channels, queue.clone()),
                other => return Err(format!("the sound device wants {other}")),
            }?;
            stream.play().map_err(|e| e.to_string())?;
            log::info!("sound: {:?}, {rate} Hz, {channels} channels", host.id());
            Ok(Speaker { queue, resampler: Resampler::new(rate), rate, _stream: stream })
        }
        pub fn feed(&mut self, chip: &[i16], volume: f32) {
            let mut queue = self.queue.lock().unwrap_or_else(|e| e.into_inner());
            let waiting = queue.len();
            self.resampler.take(chip, waiting, volume, |s| queue.push_back(s));
            // After a stall: keep the delay short.
            let most = (self.rate as f64 * 4.0 * WAITING) as usize;
            if queue.len() > most {
                let extra = queue.len() - most / 4;
                queue.drain(..extra);
            }
        }
        /// Browsers only play after a key or a click.
        pub fn wake(&self) {}
    }

    fn play<T: cpal::SizedSample + cpal::FromSample<f32>>(
        device: &cpal::Device,
        config: cpal::StreamConfig,
        channels: usize,
        queue: Queue,
    ) -> Result<cpal::Stream, String> {
        let mut last = [0f32; 2];
        let fill = move |out: &mut [T], _: &cpal::OutputCallbackInfo| {
            let mut queue = queue.lock().unwrap_or_else(|e| e.into_inner());
            for to in out.chunks_mut(channels) {
                // With nothing left, fade to silence instead of clicking.
                last = queue.pop_front().unwrap_or(last.map(|s| s * 0.99));
                for (i, s) in to.iter_mut().enumerate() {
                    let v = if channels == 1 { (last[0] + last[1]) / 2.0 } else { last.get(i).copied().unwrap_or(0.0) };
                    *s = T::from_sample(v);
                }
            }
        };
        device.build_output_stream(config, fill, |e| log::warn!("sound: {e}"), None).map_err(|e| e.to_string())
    }
}

#[cfg(target_arch = "wasm32")]
mod web {
    use super::*;
    use wasm_bindgen::prelude::*;
    use wasm_bindgen_futures::JsFuture;

    /// Runs on the browser's sound thread: a queue the page feeds.
    const WORKLET: &str = "registerProcessor('care', class extends AudioWorkletProcessor {
        constructor() { super(); this.parts = []; this.at = 0; this.waiting = 0; this.last = [0, 0];
            this.port.onmessage = e => { this.parts.push(e.data); this.waiting += e.data.length / 2;
                while (this.waiting > sampleRate / 5 && this.parts.length > 1) { this.waiting -= (this.parts.shift().length - this.at) / 2; this.at = 0; } }; }
        process(_, [out]) {
            const [l, r] = [out[0], out[1] || out[0]];
            for (let i = 0; i < l.length; ++i) {
                const p = this.parts[0];
                if (p) { this.last = [p[this.at], p[this.at + 1]]; this.at += 2; this.waiting--;
                    if (this.at >= p.length) { this.parts.shift(); this.at = 0; } }
                else this.last = [this.last[0] * 0.99, this.last[1] * 0.99];
                l[i] = this.last[0]; r[i] = this.last[1];
            }
            this.port.postMessage(this.waiting);
            return true;
        } });";

    pub struct Speaker {
        context: web_sys::AudioContext,
        node: std::rc::Rc<std::cell::RefCell<Option<web_sys::AudioWorkletNode>>>,
        waiting: std::rc::Rc<std::cell::Cell<usize>>,
        resampler: Resampler,
    }

    impl Speaker {
        pub fn open() -> Result<Speaker, String> {
            let context = web_sys::AudioContext::new().map_err(|e| format!("{e:?}"))?;
            let speaker = Speaker {
                resampler: Resampler::new(context.sample_rate() as u32),
                node: Default::default(),
                waiting: Default::default(),
                context,
            };
            let (context, node, waiting) = (speaker.context.clone(), speaker.node.clone(), speaker.waiting.clone());
            wasm_bindgen_futures::spawn_local(async move {
                if let Err(e) = connect(context, node, waiting).await {
                    log::warn!("no sound: {e:?}");
                }
            });
            Ok(speaker)
        }
        pub fn feed(&mut self, chip: &[i16], volume: f32) {
            let node = self.node.borrow();
            let Some(node) = node.as_ref().filter(|_| self.context.state() == web_sys::AudioContextState::Running) else { return };
            let mut out = Vec::with_capacity(chip.len());
            self.resampler.take(chip, self.waiting.get(), volume, |s| out.extend(s));
            if let Ok(port) = node.port() {
                let _ = port.post_message(&js_sys::Float32Array::from(&out[..]));
            }
        }
        /// Browsers only play after a key or a click.
        pub fn wake(&self) {
            if self.context.state() == web_sys::AudioContextState::Suspended {
                let _ = self.context.resume();
            }
        }
    }

    async fn connect(
        context: web_sys::AudioContext,
        node: std::rc::Rc<std::cell::RefCell<Option<web_sys::AudioWorkletNode>>>,
        waiting: std::rc::Rc<std::cell::Cell<usize>>,
    ) -> Result<(), JsValue> {
        let kind = web_sys::BlobPropertyBag::new();
        kind.set_type("text/javascript");
        let blob = web_sys::Blob::new_with_str_sequence_and_options(&js_sys::Array::of1(&WORKLET.into()), &kind)?;
        let address = web_sys::Url::create_object_url_with_blob(&blob)?;
        JsFuture::from(context.audio_worklet()?.add_module(&address)?).await?;
        let options = web_sys::AudioWorkletNodeOptions::new();
        options.set_output_channel_count(&js_sys::Array::of1(&2.into()));
        let made = web_sys::AudioWorkletNode::new_with_options(&context, "care", &options)?;
        let hear = Closure::<dyn FnMut(js_sys::Object)>::new(move |e: js_sys::Object| {
            let data = js_sys::Reflect::get(&e, &"data".into()).ok().and_then(|d| d.as_f64());
            waiting.set(data.unwrap_or(0.0) as usize);
        });
        made.port()?.set_onmessage(Some(hear.as_ref().unchecked_ref()));
        hear.forget();
        made.connect_with_audio_node(&context.destination())?;
        *node.borrow_mut() = Some(made);
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A second of game sound comes out as a second at the device's rate.
    #[test]
    fn a_second_stays_a_second() {
        for rate in [44_100, 48_000, 96_000] {
            let chip = vec![1000i16; 2 * SOUND_RATE as usize];
            let mut out = vec![];
            Resampler::new(rate).take(&chip, (rate as f64 * WAITING) as usize, 1.0, |s| out.push(s));
            assert!((out.len() as i64 - rate as i64).abs() <= 2, "{} at {rate}", out.len());
            assert!(out.iter().all(|s| (s[0] - 1000.0 / 32768.0).abs() < 1e-6));
        }
    }

    /// More waiting than wanted makes fewer samples, less makes more.
    #[test]
    fn the_queue_is_kept_level() {
        let count = |waiting| {
            let mut n = 0;
            Resampler::new(48_000).take(&vec![0; 2 * SOUND_RATE as usize], waiting, 1.0, |_| n += 1);
            n
        };
        assert!(count(0) > count(1920) && count(1920) > count(4000));
        assert!(count(0) < 48_300);
    }
}
