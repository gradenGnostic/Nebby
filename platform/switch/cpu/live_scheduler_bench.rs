//! Synthetic actual Rust scheduler costs, not a game/ARM64 FPS claim.
use pokemon3ds_runtime::{kernel::*,scheduler::*};
use std::{hint::black_box,time::Instant};
#[derive(Clone)]struct Context(u32);
impl ExecutionContext for Context{type Machine=u32;
    fn new(entry:u32,_:u32,_:u32,_:u32)->Self{Self(entry)}
    fn save_from(&mut self,cpu:&u32){self.0=*cpu;}
    fn restore_to(&self,cpu:&mut u32){*cpu=self.0;}
}
fn main(){
    let args:Vec<_>=std::env::args().collect();
    let historical:usize=args[1].parse().unwrap();let iterations:u64=args[2].parse().unwrap();
    let mutate=args[3]=="mutate";
    let mut s=NativeScheduler::<Context,()>::new(1,(),0,
        ThreadProfile{tls_base:0x10000000,tls_stride:512,heap_base:0x8000000});
    for i in 0..historical{
        let id=s.create_thread("history",i as u32,0x8000,0,10,0);
        s.thread_handle(id);s.thread_mut(id).status=ThreadStatus::Dead;
    }
    for i in 0..9{s.create_thread("live",i,0x8000,0,10+i,0);}
    let event=s.objects.insert(KObject::Event(Event::new(ResetType::Sticky,"mutated")));
    let mut cpu=0;s.schedule(&mut cpu,0);
    let start=Instant::now();
    for tick in 0..iterations{
        if mutate{if let Some(KObject::Event(e))=s.objects.get_mut(event){e.signaled=!e.signaled;}}
        s.schedule(black_box(&mut cpu),black_box(tick));
        if s.current_thread.is_none(){black_box(s.next_wakeup());}
    }
    println!("{}",start.elapsed().as_nanos());
}
