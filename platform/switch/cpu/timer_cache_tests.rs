#[cfg(test)]mod switch_timer_cache_tests{
    use super::*;
    fn reference(s:&ObjectStore)->Option<u64>{s.iter().filter_map(|(_,o)|if let KObject::Timer(t)=o{t.fire_at}else{None}).min()}
    fn check(s:&ObjectStore){assert_eq!(s.next_timer_deadline(),reference(s));assert_eq!(s.next_timer_deadline(),reference(s));}
    #[test]fn empty_and_future_cache_invalidate_on_every_mutation_path(){
        let mut s=ObjectStore::default();let mut h=HandleTable::default();
        check(&s);assert_eq!(s.timer_cache_stats().1,1);
        let id=s.insert(KObject::Process);let handle=h.create(&mut s,id,"object");check(&s);
        // Type replacement is allowed by get_mut: even this must invalidate.
        *s.get_mut(id).unwrap()=KObject::Timer(Timer{name:"t".into(),reset_type:ResetType::Sticky,signaled:false,fire_at:Some(10),interval:0});check(&s);
        let duplicate=h.duplicate_object(&mut s,id,"duplicate");check(&s);
        assert!(h.close(&mut s,handle));check(&s);assert_eq!(s.next_timer_deadline(),Some(10));
        if let Some(KObject::Timer(t))=s.get_mut(id){t.fire_at=Some(3);}check(&s);
        assert!(h.close(&mut s,duplicate));check(&s);assert_eq!(s.next_timer_deadline(),None);
        let reused=s.insert(KObject::Event(Event::new(ResetType::Sticky,"replacement")));
        assert_eq!(reused,id);check(&s);assert_eq!(s.next_timer_deadline(),None);
    }
    #[test]fn randomized_slot_reuse_cancellation_and_enum_replacement_match_full_scan(){
        let mut s=ObjectStore::default();let mut h=HandleTable::default();let mut held=Vec::new();let mut rng=17u64;
        for step in 0..10000u64{
            rng=rng.wrapping_mul(6364136223846793005).wrapping_add(1);
            if held.is_empty()||rng%5==0{
                let object=if rng&1==0{KObject::Process}else{KObject::Timer(Timer{name:"t".into(),reset_type:ResetType::Pulse,signaled:false,fire_at:Some(step+1),interval:7})};
                let id=s.insert(object);let handle=h.create(&mut s,id,"fixture");held.push((id,handle));
            }else{
                let index=(rng as usize)%held.len();let(id,handle)=held[index];
                match rng%4{
                    0=>{assert!(h.close(&mut s,handle));held.swap_remove(index);},
                    1=>{*s.get_mut(id).unwrap()=KObject::Process;},
                    2=>{*s.get_mut(id).unwrap()=KObject::Timer(Timer{name:"retyped".into(),reset_type:ResetType::OneShot,signaled:false,fire_at:Some(step+19),interval:0});},
                    _=>{if let Some(KObject::Timer(t))=s.get_mut(id){t.fire_at=None;}},
                }
            }
            check(&s);
        }
    }
}
