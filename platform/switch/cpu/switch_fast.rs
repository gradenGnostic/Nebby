//! Switch-only execution batching: identical deadlines/instruction ownership.
use super::{aot::{AotMemory, Library, Stop}, arm::{Cpu, Exit}, pump::ExecutionResult};
use crate::execution::context::THREAD_EXIT_MAGIC;

pub fn advance(cpu: &mut Cpu, memory: &mut impl AotMemory, library: Option<&Library>, budget: u64) -> ExecutionResult {
    let deadline = cpu.cycles.saturating_add(budget.max(1));
    let mut fallback = 0;
    loop {
        // Recheck after EVERY instruction, including Thumb/state transitions.
        // Never interpret past a generated native entry or carry cached code
        // across a module placement change.
        if let Some(library) = library {
            if library.has_code(cpu.regs[15] | cpu.cpsr.thumb as u32) {
                let (ran, stop) = library.run(cpu, memory, deadline.saturating_sub(cpu.cycles).max(1));
                if ran != 0 || !matches!(stop, Stop::Left) {
                    let exit = match stop {
                        Stop::Svc(n) => Some(Exit::Supervisor(n)),
                        Stop::Exit(e) => Some(e), Stop::Left => None,
                    };
                    return ExecutionResult {exit, aot_instructions: ran, fallback_instructions: fallback};
                }
            }
        }
        fallback += 1;
        if let Some(exit) = cpu.step(memory) {
            return ExecutionResult {exit: Some(exit), aot_instructions: 0, fallback_instructions: fallback};
        }
        if cpu.cycles >= deadline || cpu.regs[15] == THREAD_EXIT_MAGIC {
            return ExecutionResult {exit: None, aot_instructions: 0, fallback_instructions: fallback};
        }
    }
}

#[cfg(test)] mod tests {
    use super::*;
    use crate::execution::arm::Bus;
    use recomp_abi::{Context, Entry, Linked, EXIT_SVC};
    struct Memory([u8; 512]);
    impl Bus for Memory {
        fn read8(&mut self,a:u32)->u8{self.0[a as usize]}
        fn read16(&mut self,a:u32)->u16{u16::from_le_bytes(self.0[a as usize..a as usize+2].try_into().unwrap())}
        fn read32(&mut self,a:u32)->u32{u32::from_le_bytes(self.0[a as usize..a as usize+4].try_into().unwrap())}
        fn write8(&mut self,a:u32,v:u8){self.0[a as usize]=v;}
        fn write16(&mut self,a:u32,v:u16){self.0[a as usize..a as usize+2].copy_from_slice(&v.to_le_bytes());}
        fn write32(&mut self,a:u32,v:u32){self.0[a as usize..a as usize+4].copy_from_slice(&v.to_le_bytes());}
    }
    impl AotMemory for Memory {fn page_tables(&self)->(*const *mut u8,*const *mut u8){(std::ptr::null(),std::ptr::null())}}
    unsafe extern "C" fn native(c:*mut Context){unsafe{(*c).r[0]=99;(*c).budget-=1;(*c).exit=EXIT_SVC;(*c).svc=8;}}
    #[test] fn fallback_stops_at_native_entry_without_interpreting_it() {
        static ENTRIES:[Entry;1]=[Entry{address:4,code:native}];
        let linked=unsafe{Linked::new(1,recomp_abi::ABI,ENTRIES.as_ptr().cast(),1,std::ptr::NonNull::<recomp_abi::Module>::dangling().as_ptr().cast(),0)};
        let lib=Library::linked(&linked).unwrap();let mut cpu=Cpu::new();let mut mem=Memory([0;512]);
        mem.write32(0,0xe3a00007); // mov r0,#7; native at next PC
        let result=advance(&mut cpu,&mut mem,Some(&lib),20);
        assert_eq!(result.fallback_instructions,1);assert_eq!(result.aot_instructions,1);
        assert!(matches!(result.exit,Some(Exit::Supervisor(8))));assert_eq!(cpu.regs[0],99);assert_eq!(cpu.cycles,2);
    }
    #[test] fn deadline_and_svc_match_single_step_reference() {
        for budget in 1..100 {
            let mut a=Cpu::new();let mut b=Cpu::new();let mut ma=Memory([0;512]);let mut mb=Memory([0;512]);
            for i in 0..100 {let op=if i==73{0xef000008}else{0xe2800001};ma.write32(i*4,op);mb.write32(i*4,op);}
            let result=advance(&mut a,&mut ma,None,budget);
            let mut reference=None;
            for _ in 0..budget {reference=b.step(&mut mb);if reference.is_some(){break;}}
            assert_eq!(a.regs,b.regs);assert_eq!(a.cycles,b.cycles);assert_eq!(ma.0,mb.0);
            assert_eq!(result.exit.is_some(),reference.is_some());
        }
    }
    #[test] fn arm_to_thumb_branch_hands_off_at_exact_thumb_entry() {
        static ENTRIES:[Entry;1]=[Entry{address:9,code:native}];
        let linked=unsafe{Linked::new(1,recomp_abi::ABI,ENTRIES.as_ptr().cast(),1,std::ptr::NonNull::<recomp_abi::Module>::dangling().as_ptr().cast(),0)};
        let lib=Library::linked(&linked).unwrap();let mut cpu=Cpu::new();let mut mem=Memory([0;512]);
        cpu.regs[1]=9;mem.write32(0,0xe12fff11); // bx r1 -> Thumb PC8
        let result=advance(&mut cpu,&mut mem,Some(&lib),20);
        assert_eq!(result.fallback_instructions,1);assert_eq!(result.aot_instructions,1);
        assert!(matches!(result.exit,Some(Exit::Supervisor(8))));assert!(cpu.cpsr.thumb);
        assert_eq!(cpu.regs[0],99);assert_eq!(cpu.cycles,2);
    }
    #[test] fn thumb_deadline_and_thread_exit_are_not_overrun() {
        let mut cpu=Cpu::new();cpu.cpsr.thumb=true;let mut mem=Memory([0;512]);
        for i in 0..10{mem.write16(i*2,0x3001);}
        let result=advance(&mut cpu,&mut mem,None,7);assert!(result.exit.is_none());
        assert_eq!(cpu.regs[0],7);assert_eq!(cpu.regs[15],14);assert_eq!(cpu.cycles,7);
        cpu.cpsr.thumb=false;cpu.regs[15]=0;cpu.regs[0]=THREAD_EXIT_MAGIC;
        mem.write32(0,0xe12fff10); // bx r0: return to thread-exit sentinel
        let result=advance(&mut cpu,&mut mem,None,100);
        assert_eq!(result.fallback_instructions,1);assert_eq!(cpu.regs[15],THREAD_EXIT_MAGIC);
    }
}
