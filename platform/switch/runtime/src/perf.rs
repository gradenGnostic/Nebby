//! Low-frequency wall-time attribution, not CPU utilization or simulated FPS.
use std::time::{Duration, Instant};

#[derive(Clone, Copy)]
pub enum Stage { Execute, Ipc, Kernel, Vblank, Audio, Scheduler, Sleep }

pub struct Perf {
    enabled: bool,
    start: Instant,
    stages: [Duration; 7],
    slices: u64,
    previous_frames: u64,
    previous_cycles: u64,
}
impl Perf {
    pub fn new(enabled: bool) -> Self {
        Self { enabled, start: Instant::now(), stages: [Duration::ZERO; 7],
            slices: 0, previous_frames: 0, previous_cycles: 0 }
    }
    pub fn begin(&self) -> Option<Instant> { self.enabled.then(Instant::now) }
    pub fn end(&mut self, stage: Stage, start: Option<Instant>) {
        if let Some(start) = start {
            self.stages[stage as usize] += start.elapsed();
            if matches!(stage, Stage::Execute) { self.slices += 1; }
        }
    }
    pub fn due(&self) -> bool { self.enabled && self.start.elapsed() >= Duration::from_secs(2) }
    pub fn report(&mut self, frames: u64, cycles: u64, cpu_clock: u64) -> String {
        let elapsed = self.start.elapsed();
        let df = frames.saturating_sub(self.previous_frames);
        let dc = cycles.saturating_sub(self.previous_cycles);
        let ms = self.stages.map(|v| v.as_secs_f64() * 1000.0);
        let line = format!("SWITCH_MOON_CPU_TIMING window_ms={:.3} frontend_frames={df} frontend_fps={:.3} guest_realtime_ratio={:.4} execute_ms={:.3} ipc_wall_ms={:.3} kernel_ms={:.3} vblank_wall_ms={:.3} audio_ms={:.3} scheduler_ms={:.3} sleep_ms={:.3} slices={} cycles={cycles}",
            elapsed.as_secs_f64()*1000.0, rate(df,elapsed), rate(dc,elapsed)/cpu_clock as f64,
            ms[0],ms[1],ms[2],ms[3],ms[4],ms[5],ms[6],self.slices);
        self.previous_frames = frames;
        self.previous_cycles = cycles;
        self.stages.fill(Duration::ZERO);
        self.slices = 0;
        self.start = Instant::now();
        line
    }
}
fn rate(count: u64, elapsed: Duration) -> f64 {
    if elapsed.is_zero() { 0.0 } else { count as f64 / elapsed.as_secs_f64() }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test] fn rates_use_host_wall_time() {
        assert_eq!(rate(60,Duration::from_secs(2)),30.0);
        assert_eq!(rate(60,Duration::ZERO),0.0);
    }
    #[test] fn disabled_has_no_timer() {
        let p=Perf::new(false); assert!(p.begin().is_none()); assert!(!p.due());
    }
    #[test] fn report_uses_deltas_and_resets() {
        let mut p=Perf::new(true);
        p.stages[Stage::Execute as usize]=Duration::from_millis(7);
        p.slices=9;
        let first=p.report(60,1000,100);
        assert!(first.contains("frontend_frames=60"));
        assert!(first.contains("execute_ms=7.000"));
        assert!(first.contains("slices=9"));
        let second=p.report(65,1200,100);
        assert!(second.contains("frontend_frames=5"));
        assert!(second.contains("execute_ms=0.000"));
        assert!(second.contains("slices=0"));
    }
}
