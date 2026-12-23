//! The console's 16-bit word. Arithmetic wraps, comparisons are unsigned.
use std::ops::*;

#[derive(Clone, Copy, Default, PartialEq, Eq, PartialOrd, Ord, Hash, Debug)]
#[repr(transparent)]
pub struct W(pub u16);

impl W {
    /// As a signed word.
    pub const fn s(self) -> i16 {
        self.0 as i16
    }
    /// Shifted right, copying the sign.
    pub const fn asr(self, by: u32) -> W {
        W((self.0 as i16 >> by) as u16)
    }
}
impl From<u16> for W {
    fn from(v: u16) -> W {
        W(v)
    }
}
impl PartialEq<u16> for W {
    fn eq(&self, o: &u16) -> bool {
        self.0 == *o
    }
}
impl PartialOrd<u16> for W {
    fn partial_cmp(&self, o: &u16) -> Option<std::cmp::Ordering> {
        self.0.partial_cmp(o)
    }
}

macro_rules! op {
    ($($trait:ident $f:ident $assign:ident $g:ident $e:expr;)*) => { $(
        impl $trait for W { type Output = W; #[inline(always)] fn $f(self, o: W) -> W { let e: fn(u16, u16) -> u16 = $e; W(e(self.0, o.0)) } }
        impl $trait<u16> for W { type Output = W; #[inline(always)] fn $f(self, o: u16) -> W { self.$f(W(o)) } }
        impl $assign for W { #[inline(always)] fn $g(&mut self, o: W) { *self = self.$f(o) } }
        impl $assign<u16> for W { #[inline(always)] fn $g(&mut self, o: u16) { *self = self.$f(W(o)) } }
    )* };
}
op! {
    Add add AddAssign add_assign |a, b| a.wrapping_add(b);
    Sub sub SubAssign sub_assign |a, b| a.wrapping_sub(b);
    Mul mul MulAssign mul_assign |a, b| a.wrapping_mul(b);
    BitAnd bitand BitAndAssign bitand_assign |a, b| a & b;
    BitOr bitor BitOrAssign bitor_assign |a, b| a | b;
    BitXor bitxor BitXorAssign bitxor_assign |a, b| a ^ b;
}
impl Shl<u32> for W {
    type Output = W;
    fn shl(self, by: u32) -> W {
        W(self.0 << by)
    }
}
impl Shr<u32> for W {
    type Output = W;
    fn shr(self, by: u32) -> W {
        W(self.0 >> by)
    }
}
impl Neg for W {
    type Output = W;
    fn neg(self) -> W {
        W(self.0.wrapping_neg())
    }
}
impl Not for W {
    type Output = W;
    fn not(self) -> W {
        W(!self.0)
    }
}

/// A flag as a word.
pub fn bit(on: bool) -> W {
    W(on as u16)
}

fn sum(a: W, b: W, carry: bool) -> u32 {
    a.0 as u32 + b.0 as u32 + carry as u32
}
/// The CPU's S flag: carry differs from the sign of a ^ b.
fn less(sum: u32, a: W, b: W) -> bool {
    (sum >> 16 & 1) != ((a ^ b) >> 15).0 as u32
}
pub fn carry_add(a: W, b: W, carry: bool) -> bool {
    sum(a, b, carry) >> 16 != 0
}
pub fn carry_sub(a: W, b: W, carry: bool) -> bool {
    sum(a, !b, carry) >> 16 != 0
}
pub fn less_add(a: W, b: W, carry: bool) -> bool {
    less(sum(a, b, carry), a, b)
}
pub fn less_sub(a: W, b: W, carry: bool) -> bool {
    less(sum(a, !b, carry), a, !b)
}
/// High word of unsigned * signed.
pub fn mul_high_us(a: W, b: W) -> W {
    W((a.0 as i64 * b.s() as i64 >> 16) as u16)
}
/// High word of signed * signed.
pub fn mul_high_ss(a: W, b: W) -> W {
    W((a.s() as i64 * b.s() as i64 >> 16) as u16)
}
/// The data segment after a far read with `r++` or `r--`: it steps when the
/// 16-bit pointer wraps.
pub fn ds_step(ds: W, wrapped: bool, by: i16) -> W {
    (ds + if wrapped { by as u16 } else { 0 }) & 0x3F
}
