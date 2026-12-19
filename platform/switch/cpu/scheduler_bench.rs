//! Synthetic scheduler benchmark, NOT game FPS. Same fixture on both runtimes.
use pokemon3ds_runtime::{kernel::*,scheduler::*};
use std::{hint::black_box,time::Instant};
#[derive(Clone)]struct Context(u32);
impl ExecutionContext for Context {
    type Machine=u32;
    fn new(entry:u32,_:u32,_:u32,_:u32)->Self{Self(entry)}
    fn save_from(&mut self,cpu:&u32){self.0=*cpu;}
    fn restore_to(&self,cpu:&mut u32){*cpu=self.0;}
}
fn main(){
    let args:Vec<_>=std::env::args().collect();
    let objects:usize=args.get(1).unwrap().parse().unwrap();
    let iterations:u64=args.get(2).unwrap().parse().unwrap();
    let mutation:u64=args.get(3).unwrap().parse().unwrap();
    let timer= args.get(4).map(|s|s=="timer").unwrap_or(false);
    let blocked=args.get(5).map(|s|s=="blocked").unwrap_or(false);
    let mut s=NativeScheduler::<Context,()>::new(1,(),0x14000000,
        ThreadProfile{tls_base:0x10000000,tls_stride:512,heap_base:0x8000000});
    s.create_thread("running",1,0x8000,0,10,0);
    if blocked{s.thread_mut(0).status=ThreadStatus::Sleeping;s.thread_mut(0).wakeup_at=Some(iterations+2);}
    let mut ids=Vec::new();
    for _ in 0..objects{ids.push(s.objects.insert(KObject::Event(Event::new(ResetType::Sticky,"fixture"))));}
    if timer{s.objects.insert(KObject::Timer(Timer{name:"future".into(),reset_type:ResetType::OneShot,
        signaled:false,fire_at:Some(iterations+1),interval:0}));}
    let mut cpu=0;s.schedule(&mut cpu,0);
    let start=Instant::now();
    for i in 0..iterations {
        if mutation!=0 && i%mutation==0 && !ids.is_empty(){
            if let Some(KObject::Event(e))=s.objects.get_mut(ids[0]){e.signaled=!e.signaled;}
        }
        s.schedule(black_box(&mut cpu),black_box(i));
        // Match prepare(): next_wakeup is called ONLY with no runnable thread.
        if s.current_thread.is_none(){black_box(s.next_wakeup());}
    }
    println!("objects={objects} iterations={iterations} mutation_period={mutation} timer={timer} blocked={blocked} elapsed_ns={}",start.elapsed().as_nanos());
}
