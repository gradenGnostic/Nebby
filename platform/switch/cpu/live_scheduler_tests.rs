#[cfg(test)]mod live_v46_tests{
    use super::*;
    #[derive(Clone,Debug)]struct Context(u32);
    impl ExecutionContext for Context{type Machine=u32;
        fn new(entry:u32,_:u32,_:u32,_:u32)->Self{Self(entry)}
        fn save_from(&mut self,cpu:&u32){self.0=*cpu;}
        fn restore_to(&self,cpu:&mut u32){*cpu=self.0;}
    }
    fn make()->NativeScheduler<Context,()>{NativeScheduler::new(1,(),0,
        ThreadProfile{tls_base:0x10000000,tls_stride:512,heap_base:0x8000000})}
    #[test]fn randomized_lifecycle_matches_frozen_v45_scheduler(){
        let(mut a,mut b)=(make(),make());let(mut acpu,mut bcpu)=(0,0);let mut rng=17u64;
        let mut objects=Vec::new();
        for s in [&mut a,&mut b]{
            for _ in 0..3{s.objects.insert(KObject::Event(Event::new(ResetType::OneShot,"wait")));}
            for i in 0..12{s.create_thread("fixture",i,0x8000,0,i%4,0);}
        }
        for (id,_) in a.objects.iter(){objects.push(id);}
        for step in 0..12000u64{
            rng=rng.wrapping_mul(6364136223846793005).wrapping_add(1);
            let id=((rng>>16)as usize%a.threads.len())as u32;
            for s in [&mut a,&mut b]{
                match rng%11{
                    0=>{let t=s.thread_mut(id);t.status=ThreadStatus::Dead;t.clear_wait();},
                    1=>{let t=s.thread_mut(id);t.status=ThreadStatus::Ready;t.clear_wait();},
                    2=>{let t=s.thread_mut(id);t.status=ThreadStatus::Sleeping;t.wakeup_at=Some(step*100000+50000);},
                    3=>{s.thread_mut(id).priority=(rng>>32)as u32%8;},
                    4=>{s.create_thread("new",step as u32,0x8000,0,(rng>>32)as u32%8,0);},
                    5|6=>{let t=s.thread_mut(id);t.status=ThreadStatus::WaitSync;t.wait_objects=objects.clone();t.wait_all=rng%11==6;t.wakeup_at=Some(step*100000+200000);},
                    7=>{if let Some(KObject::Event(e))=s.objects.get_mut(objects[(rng>>32)as usize%3]){e.signaled=true;}},
                    8=>{s.current_thread=None;},
                    _=>{},
                }
            }
            let tick=step*100000;
            assert_eq!(a.schedule(&mut acpu,tick),b.reference_schedule(&mut bcpu,tick),"switch at {step}");
            assert_eq!((a.current_thread,a.all_blocked,acpu),(b.current_thread,b.all_blocked,bcpu),"state at {step}");
            assert_eq!(format!("{:?}",a.threads),format!("{:?}",b.threads),"threads at {step}");
            assert_eq!(a.next_wakeup(),b.next_wakeup());
            for &o in &objects{assert_eq!(format!("{:?}",a.objects.get(o)),format!("{:?}",b.objects.get(o)));}
        }
    }
    #[test]fn retained_dead_identity_not_recycled_or_traversed(){
        let mut s=make();let mut cpu=0;
        for i in 0..1000{let id=s.create_thread("dead",i,0x8000,0,10,0);s.thread_handle(id);s.thread_mut(id).status=ThreadStatus::Dead;}
        let last=s.create_thread("live",42,0x8000,0,10,0);s.schedule(&mut cpu,0);
        assert_eq!(s.active_ids,vec![last]);assert_eq!(s.threads.len(),1001);
        let object=s.thread_object(0);assert!(s.is_signaled(object,last));
        s.thread_mut(0).status=ThreadStatus::Ready;s.thread_mut(last).status=ThreadStatus::Sleeping;
        s.schedule(&mut cpu,1);assert_eq!(s.current_thread,Some(0));
    }
}
