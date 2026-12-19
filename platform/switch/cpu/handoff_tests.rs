#[cfg(test)]mod resolved_handoff_tests{
    use super::*;
    struct Memory([u8;16]);
    impl Bus for Memory{
        fn read8(&mut self,a:u32)->u8{self.0[a as usize]}
        fn read16(&mut self,a:u32)->u16{u16::from_le_bytes(self.0[a as usize..a as usize+2].try_into().unwrap())}
        fn read32(&mut self,a:u32)->u32{u32::from_le_bytes(self.0[a as usize..a as usize+4].try_into().unwrap())}
        fn write8(&mut self,a:u32,v:u8){self.0[a as usize]=v;}
        fn write16(&mut self,a:u32,v:u16){self.0[a as usize..a as usize+2].copy_from_slice(&v.to_le_bytes());}
        fn write32(&mut self,a:u32,v:u32){self.0[a as usize..a as usize+4].copy_from_slice(&v.to_le_bytes());}
    }
    impl AotMemory for Memory{fn page_tables(&self)->(*const *mut u8,*const *mut u8){(std::ptr::null(),std::ptr::null())}}
    unsafe extern "C" fn code(ctx:*mut Context){unsafe{
        let c=&mut*ctx;c.r[0]=c.r[0].wrapping_add(7);c.r[15]+=4;c.budget-=1;
        (c.host.as_ref().unwrap().write32)(ctx,4,c.r[0]);c.exit=EXIT_SVC;c.svc=8;
    }}
    #[test]fn resolved_first_entry_matches_reference_context_budget_flags_and_memory(){
        static ENTRIES:[recomp_abi::Entry;2]=[recomp_abi::Entry{address:0x1000,code},recomp_abi::Entry{address:0x1001,code}];
        let linked=unsafe{Linked::new(1,recomp_abi::ABI,ENTRIES.as_ptr().cast(),2,std::ptr::null(),0)};
        let lib=Library::linked(&linked).unwrap();
        for thumb in [false,true]{for budget in [0,1,2,8192]{
            let(mut a,mut b)=(Cpu::new(),Cpu::new());
            for c in [&mut a,&mut b]{c.regs[15]=0x1000;c.regs[0]=0xffff_fffe;c.cpsr.thumb=thumb;c.cpsr.n=true;c.cpsr.c=true;c.exclusive_addr=Some(4);c.cycles=123;}
            let(mut am,mut bm)=(Memory([0;16]),Memory([0;16]));
            let entry=lib.entry_code(0x1000|thumb as u32).unwrap();
            let(x,xstop)=lib.run(&mut a,&mut am,budget);let(y,ystop)=lib.run_resolved(entry,&mut b,&mut bm,budget);
            assert_eq!(x,y);assert_eq!(a.regs,b.regs);assert_eq!(a.cycles,b.cycles);
            assert_eq!(a.cpsr.thumb,b.cpsr.thumb);assert_eq!(a.cpsr.n,b.cpsr.n);assert_eq!(a.cpsr.c,b.cpsr.c);
            assert_eq!(a.exclusive_addr,b.exclusive_addr);assert_eq!(am.0,bm.0);
            assert_eq!(matches!(xstop,Stop::Svc(8)),matches!(ystop,Stop::Svc(8)));
        }}
        assert!(lib.entry_code(0x2000).is_none());
    }
}
