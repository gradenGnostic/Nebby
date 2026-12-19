#[cfg(test)]mod switch_timer_scheduler_tests{
    use super::*;
    #[derive(Clone)]struct Context(u32);
    impl ExecutionContext for Context{type Machine=u32;
        fn new(entry:u32,_:u32,_:u32,_:u32)->Self{Self(entry)}
        fn save_from(&mut self,cpu:&u32){self.0=*cpu;}
        fn restore_to(&self,cpu:&mut u32){*cpu=self.0;}
    }
    fn make()->NativeScheduler<Context,()>{
        let mut s=NativeScheduler::new(1,(),0,ThreadProfile{tls_base:0x10000000,tls_stride:512,heap_base:0x8000000});
        for i in 0..5{s.create_thread("t",i,0x8000,0,i+10,0);}
        s
    }
    fn reference_advance(s:&mut NativeScheduler<Context,()>,tick:u64){
        let due:Vec<_>=s.objects.iter().filter_map(|(id,o)|if let KObject::Timer(t)=o{t.fire_at.filter(|&at|at<=tick).map(|_|id)}else{None}).collect();
        for id in due{if let Some(KObject::Timer(t))=s.objects.get_mut(id){
            t.signaled=true;t.fire_at=if t.interval==0{None}else{
                let at=t.fire_at.unwrap();let periods=(tick-at)/t.interval+1;
                periods.checked_mul(t.interval).and_then(|n|at.checked_add(n))
            };s.reschedule_pending=true;
        }}
    }
    #[test]fn timer_fire_cancel_overshoot_and_sleep_deadlines_equal_v44(){
        for interval in [0,1,7,100,u64::MAX]{
            let(mut a,mut b)=(make(),make());
            for s in [&mut a,&mut b]{
                s.objects.insert(KObject::Timer(Timer{name:"test".into(),reset_type:ResetType::Pulse,signaled:false,fire_at:Some(10),interval}));
                s.thread_mut(1).status=ThreadStatus::Sleeping;s.thread_mut(1).wakeup_at=Some(4);
                s.thread_mut(2).status=ThreadStatus::Ready;s.thread_mut(2).wakeup_at=Some(1); // stale runnable deadline ignored
            }
            for tick in [0,3,9,10,11,26,1000,u64::MAX-1]{
                a.reschedule_pending=false;b.reschedule_pending=false;
                a.advance_timers(tick);reference_advance(&mut b,tick);
                assert_eq!(a.reschedule_pending,b.reschedule_pending);
                let da:Vec<_>=a.objects.iter().map(|(id,o)|(id,format!("{o:?}"))).collect();
                let db:Vec<_>=b.objects.iter().map(|(id,o)|(id,format!("{o:?}"))).collect();assert_eq!(da,db);
                let expected=b.threads.iter().filter(|t|t.status.is_blocked()).filter_map(|t|t.wakeup_at)
                    .chain(b.objects.iter().filter_map(|(_,o)|if let KObject::Timer(t)=o{t.fire_at}else{None})).min();
                assert_eq!(a.next_wakeup(),expected);
            }
        }
    }
}
