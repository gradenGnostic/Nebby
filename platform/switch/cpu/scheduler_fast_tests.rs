#[cfg(test)] mod switch_wait_tests {
    use super::*;
    use crate::execution::{context::ThreadContext,arm::Cpu};
    fn setup(mask:u32, all:bool, timeout:bool, duplicate:bool)->NativeScheduler<ThreadContext,()> {
        let mut s=NativeScheduler::new(1,(),0,ThreadProfile{tls_base:0x10000000,tls_stride:512,heap_base:0x8000000});
        s.create_thread("main",0,8192,0,10,0);s.schedule(&mut Cpu::new(),0);
        let mut objects=Vec::new();
        for i in 0..4 {
            let (id,_)=s.create_event(if i%2==0{ResetType::OneShot}else{ResetType::Sticky},"event");
            if mask&(1<<i)!=0{s.signal_event(id);}
            objects.push(id);
        }
        if duplicate{objects.push(objects[1]);} // duplicate sticky acquisition is legal
        s.begin_wait(objects,all,timeout.then_some(5),0);s
    }
    #[test] fn allocation_free_wait_matches_reference() {
        for mask in 0..16 {for all in [false,true] {for timeout in [false,true] {for duplicate in [false,true] {
            let mut a=setup(mask,all,timeout,duplicate);let mut b=setup(mask,all,timeout,duplicate);
            for tick in [0,4,5,9] {
                assert_eq!(a.try_satisfy_wait(0,tick),b.try_satisfy_wait_reference(0,tick));
                assert_eq!(format!("{:?}",a.threads),format!("{:?}",b.threads));
                assert_eq!(format!("{:?}",a.objects),format!("{:?}",b.objects));
            }
        }}}}
    }
}
