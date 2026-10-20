//! UI events are accumulated here and consumed by the cooperative game thread.
use std::sync::{Mutex, atomic::{AtomicBool, AtomicU32, Ordering}};
#[derive(Default, Clone, Copy)]
pub struct Frame {
    pub dx: f32, pub dy: f32, pub recenter: bool,
    pub touch_x: f32, pub touch_y: f32, pub touch_down: bool,
}
#[derive(Default)]
struct Pending { frame: Frame, held_touch: bool }
impl Pending {
    fn camera(&mut self, dx: f32, dy: f32, recenter: bool) {
        if dx.is_finite() && dy.is_finite() {
            self.frame.dx = (self.frame.dx + dx).clamp(-4096.,4096.);
            self.frame.dy = (self.frame.dy + dy).clamp(-4096.,4096.);
        }
        self.frame.recenter |= recenter;
    }
    fn touch(&mut self, x: f32, y: f32, down: bool) {
        if x.is_finite() && y.is_finite() {
            self.frame.touch_x = x.clamp(0.,1.); self.frame.touch_y = y.clamp(0.,1.);
            self.held_touch = down; self.frame.touch_down |= down;
        } else { self.held_touch = false; }
    }
    fn sample(&mut self) -> Frame {
        let value = self.frame;
        self.frame.dx=0.; self.frame.dy=0.; self.frame.recenter=false;
        self.frame.touch_down=self.held_touch;
        value
    }
}
static INPUT: Mutex<Pending> = Mutex::new(Pending { frame: Frame { dx:0.,dy:0.,recenter:false,touch_x:0.,touch_y:0.,touch_down:false },held_touch:false });
pub static CAMERA_ACTIVE: AtomicBool = AtomicBool::new(false);
pub static LAYOUT: AtomicU32 = AtomicU32::new(0);
pub fn camera(dx:f32,dy:f32,recenter:bool) { INPUT.lock().unwrap_or_else(|e|e.into_inner()).camera(dx,dy,recenter); }
pub fn touch(x:f32,y:f32,down:bool) { INPUT.lock().unwrap_or_else(|e|e.into_inner()).touch(x,y,down); }
pub fn sample()->Frame { INPUT.lock().unwrap_or_else(|e|e.into_inner()).sample() }
pub fn reset() { *INPUT.lock().unwrap_or_else(|e|e.into_inner())=Pending::default(); }
pub fn active()->bool { CAMERA_ACTIVE.load(Ordering::Acquire) }
#[cfg(test)] mod tests {
    use super::*;
    #[test] fn camera_deltas_accumulate_and_recenter_is_consumed_once() {
        let mut p=Pending::default();p.camera(10.,4.,true);p.camera(-2.,3.,false);
        let f=p.sample();assert_eq!((f.dx,f.dy,f.recenter),(8.,7.,true));
        let f=p.sample();assert_eq!((f.dx,f.dy,f.recenter),(0.,0.,false));
        p.camera(f32::NAN,1.,false);assert_eq!(p.sample().dx,0.);
    }
    #[test] fn quick_touch_survives_one_frame_and_holds_persist() {
        let mut p=Pending::default();p.touch(0.4,0.6,true);p.touch(0.4,0.6,false);
        assert!(p.sample().touch_down);assert!(!p.sample().touch_down);
        p.touch(0.3,0.2,true);assert!(p.sample().touch_down);assert!(p.sample().touch_down);
    }
}
