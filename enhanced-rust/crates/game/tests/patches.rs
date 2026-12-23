//! Each change against the original function over random memory: the same
//! results, calls and memory, except in the case it is meant to change.
use care_cpu::{Args, Cpu, Entry, Regs, Run, W, regs};
use std::cell::RefCell;
use std::pin::pin;
use std::task::{Context, Poll, Waker};

thread_local! {
    static RANDOM: RefCell<u32> = const { RefCell::new(1) };
    static CALLS: RefCell<Vec<Vec<u16>>> = const { RefCell::new(vec![]) };
}
fn random() -> u16 {
    RANDOM.with_borrow_mut(|x| {
        *x ^= *x << 13;
        *x ^= *x >> 17;
        *x ^= *x << 5;
        (*x >> 8) as u16
    })
}

/// The functions around the changed ones: note the call, answer by its number.
fn note<const ADDRESS: u32>(_: &Cpu, a: Args, _: Regs) -> Regs {
    CALLS.with_borrow_mut(|calls| {
        let n = calls.len() as u16;
        calls.push([ADDRESS as u16].into_iter().chain((0..7).map(|i| a[i].0)).collect());
        let answer = match ADDRESS {
            0x01C578 => [0xFFFF, 0x0012, 0x0113, 0x0214][(a[0].0 & 3) as usize],
            0x01C709 => 0x0212,
            0x025B1F => a[0].0 & 1,
            0x02BB0B => a[0].0 % 50,
            0x0149BD => 0x1000,
            0x00EEE8 => 100 + n,
            _ => 0,
        };
        regs([W(answer), W(80 + n)])
    })
}
macro_rules! stubs {
    ($($a:literal)*) => { &[$(Entry { address: $a, run: Run::Now(note::<$a>) }),*] };
}
static STUBS: &[Entry] = stubs![0x01C578 0x01C709 0x025B1F 0x025B3F 0x02BB0B 0x0149BD 0x00EEE8 0x01C278 0x028411];

/// The machine pauses at every vertical blank.
fn finish(cpu: &Cpu, address: u32, r: Regs, args: [W; 4]) -> Regs {
    let mut call = pin!(cpu.call_with(r, address, args));
    loop {
        if let Poll::Ready(out) = call.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
            return out;
        }
    }
}

/// What the function gave, called and left in memory.
type Outcome = (u16, Vec<Vec<u16>>, Vec<u16>);
fn outcome(cpu: &Cpu, start: &[u16], address: u32, args: [W; 4], r1: W) -> Outcome {
    for (to, from) in cpu.memory().iter().zip(start) {
        to.set(*from);
    }
    CALLS.take();
    cpu.set_ds(W(0));
    let out = finish(cpu, address, regs([r1]), args);
    (out.r1.0, CALLS.take(), cpu.memory()[..0x2800].iter().map(|w| w.get()).collect())
}

/// Tries both on random states made by `state`. `check` says whether the bug
/// showed, having looked at what the change gives then. Gives how often it did.
fn compare(address: u32, answers: bool, mut state: impl FnMut(&mut [u16]) -> [W; 4], check: impl Fn(&[u16], &Outcome, &Outcome) -> bool) -> usize {
    let cartridge: Vec<u16> = (0..0x100000u32).map(|i| (i.wrapping_mul(0x9E37_79B1) >> 13) as u16).collect();
    let original = Cpu::new(&cartridge, &[care_lifted::FUNCTIONS, STUBS]);
    let changed = Cpu::new(&cartridge, &[care_lifted::FUNCTIONS, care_game::PATCHES, STUBS]);
    let mut shown = 0;
    for trial in 0..20_000 {
        let mut start = vec![0u16; 0x2800];
        start.fill_with(random);
        let args = state(&mut start);
        let r1 = W(random());
        let mut a = outcome(&original, &start, address, args, r1);
        let mut b = outcome(&changed, &start, address, args, r1);
        // A call takes time: keep both machines' clocks, and so their timers, alike.
        for _ in a.1.len()..b.1.len() {
            finish(&original, 0x01C278, Regs::default(), [W(0); 4]);
        }
        if !answers {
            (a.0, b.0) = (0, 0);
        }
        if check(&start, &a, &b) {
            shown += 1;
        } else {
            assert!(a == b, "0x{address:06X}, trial {trial}: {:X?} {:X?}\n{:X?} {:X?}", a.0, a.1, b.0, b.1);
        }
    }
    shown
}

#[test]
fn a_full_queue_keeps_its_events() {
    let shown = compare(
        0x02B224,
        false,
        |m| {
            (m[0x2176], m[0x2177]) = (random() % 50, random() % 50);
            [W(0); 4]
        },
        |start, _, new| {
            let full = (start[0x2177] + 1) % 50 == start[0x2176];
            if full {
                assert_eq!(new.2, start);
            }
            full
        },
    );
    assert!(shown > 100);
}

#[test]
fn a_sound_without_a_free_record_writes_none() {
    let shown = compare(
        0x0258EA,
        true,
        |m| {
            for slot in 0..4 {
                m[0x218D + slot] = random() % 2;
                m[0x2191 + slot] = random() % 8;
                m[0x2195 + slot] = [0xFFFF, random() % 4][random() as usize % 2];
                m[0x219E + 7 * slot] = [0xFFFF, 0x0212, 0x0333, 0x0333][random() as usize % 4];
            }
            [W(random()), W(random()), W(random() % 8), W(random() % 4 | random() & 0x8000)]
        },
        |start, old, new| {
            let taken = (0..4).all(|slot| ![0xFFFF, 0x0212].contains(&start[0x219E + 7 * slot]));
            let shows = taken && old.1.iter().any(|c| c[0] == 0xC709);
            if shows {
                assert_eq!((new.0, &new.1), (0xFFFF, &old.1));
                assert_eq!(new.2[0x2199..0x219C], start[0x2199..0x219C]);
                assert_eq!(new.2[0x218C], start[0x218C]);
            }
            shows
        },
    );
    assert!(shown > 100);
}

#[test]
fn a_jump_starts_where_the_character_is() {
    let shown = compare(
        0x01B390,
        true,
        |m| {
            (m[0x57], m[0x58]) = (2 + random() % 6, random() % 6);
            for i in 0..4 {
                m[0x1000 + i] = [20, 20, 300, 220][i] + random() % 30;
            }
            [W(0x0800), W(random() % 2), W(0), W(0)]
        },
        |start, old, new| {
            let shows = !old.1.iter().any(|c| c[0] == 0xEEE8);
            if shows {
                assert!(start[0x58] < start[0x57] - 2);
                assert_eq!((new.0, &new.2), (old.0, &old.2));
                let jump = new.1.last().unwrap();
                assert_eq!(jump[..4], [0x8411, 0x080B, 100 + 2, 80 + 2], "from where 0x00EEE8 found it");
            }
            shows
        },
    );
    assert!(shown > 100);
}
