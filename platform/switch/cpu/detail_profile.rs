//! Original Nebby low-frequency detail profiler; no foreign runtime dependencies.
//! Scopes are inclusive; timers/waits/selection are children of scheduler time.
use std::{cell::RefCell,time::Instant,sync::OnceLock};
#[derive(Clone,Copy)]pub enum Phase{Timers,Waits,Select,IdleWake,Aot,Interpreter,AotFallback}
pub const NAMES:[&str;7]=["timers","waits","select_context","idle_wakeup","aot_inclusive","interpreter_batch","aot_fallback_nested"];
#[derive(Clone,Copy,Default)]pub struct Total{pub calls:u64,pub ns:u64}
#[derive(Default)]struct Ledger{phases:[Total;7],ipc:[Total;16]}
thread_local!{static TOTALS:RefCell<Ledger>=RefCell::new(Ledger::default());}
pub fn enabled()->bool{
    static ENABLED:OnceLock<bool>=OnceLock::new();
    *ENABLED.get_or_init(||std::env::var("NEBBY_MOON_DETAIL").as_deref()==Ok("1"))
}
pub struct Scope{start:Option<Instant>,index:usize,ipc:bool}
impl Scope {
    pub fn phase(phase:Phase)->Self{Self{start:enabled().then(Instant::now),index:phase as usize,ipc:false}}
    pub fn ipc(index:usize)->Self{Self{start:enabled().then(Instant::now),index,ipc:true}}
}
impl Drop for Scope{fn drop(&mut self){if let Some(start)=self.start{
    let ns=start.elapsed().as_nanos().min(u64::MAX as u128)as u64;
    TOTALS.with(|cell|{let mut l=cell.borrow_mut();let total=if self.ipc{&mut l.ipc[self.index]}else{&mut l.phases[self.index]};total.calls+=1;total.ns+=ns;});
}}}
pub fn take()->([Total;7],[Total;16]){TOTALS.with(|cell|{let l=std::mem::take(&mut *cell.borrow_mut());(l.phases,l.ipc)})}
#[cfg(test)]mod tests{
    use super::*;
    #[test]fn reset_is_thread_local_and_exact(){
        TOTALS.with(|l|l.borrow_mut().phases[2]=Total{calls:3,ns:7});
        assert_eq!(take().0[2].ns,7);assert_eq!(take().0[2].calls,0);
        std::thread::spawn(||assert_eq!(take().0[2].ns,0)).join().unwrap();
    }
}
