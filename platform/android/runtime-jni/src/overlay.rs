//! Latch UI-thread touch events until the emulated frame samples them.
use pokemon3ds_runtime::platform::input::PcInputState;
use std::sync::{LazyLock, Mutex};

#[derive(Default)]
struct Overlay {
    held: u32,
    pressed: u32,
    x: f32,
    y: f32,
}
impl Overlay {
    fn update(&mut self, held: u32, x: f32, y: f32) {
        let held = held & 0x0fff;
        self.pressed |= held & !self.held;
        self.held = held;
        self.x = if x.is_finite() { x.clamp(-1., 1.) } else { 0. };
        self.y = if y.is_finite() { y.clamp(-1., 1.) } else { 0. };
    }
    fn sample(&mut self) -> PcInputState {
        // A complete tap between frames must still appear held for one sample
        // so HID and the direct game-side input wrappers agree.
        let input = PcInputState::new(self.held | self.pressed, self.x, self.y)
            .with_press_edges(self.pressed, 0);
        self.pressed = 0;
        input
    }
}
static OVERLAY: LazyLock<Mutex<Overlay>> = LazyLock::new(|| Mutex::new(Overlay::default()));
pub fn update(held: u32, x: f32, y: f32) {
    OVERLAY.lock().unwrap_or_else(|e| e.into_inner()).update(held, x, y);
}
pub fn sample() -> PcInputState {
    OVERLAY.lock().unwrap_or_else(|e| e.into_inner()).sample()
}
pub fn clear() { *OVERLAY.lock().unwrap_or_else(|e| e.into_inner()) = Overlay::default(); }

#[cfg(test)]
mod tests {
    use super::Overlay;
    #[test]
    fn short_taps_survive_until_the_next_frame() {
        let mut input = Overlay::default();
        input.update(1, 0., 0.);
        input.update(0, 0., 0.);
        let frame = input.sample();
        assert_eq!((frame.held, frame.pressed_buttons), (1, 1));
        let next = input.sample();
        assert_eq!((next.held, next.pressed_buttons), (0, 0));
    }
    #[test]
    fn holds_do_not_generate_repeated_press_edges() {
        let mut input = Overlay::default();
        input.update(0x81, 1., 0.);
        assert_eq!(input.sample().pressed_buttons, 0x81);
        let next = input.sample();
        assert_eq!((next.held, next.pressed_buttons), (0x81, 0));
        input.update(0, 0., 0.);
        assert_eq!(input.sample().held, 0);
    }
}
