//! Synthetic bridge/callback workload, not generated Moon code or game FPS.
use pokemon3ds_runtime::execution::{aot::{Library,AotMemory},arm::{Bus,Cpu},switch_fast};
use recomp_abi::{Context,Entry,Linked,EXIT_SVC};
use std::{hint::black_box,time::Instant};
struct Memory{pages:Vec<*mut u8>,_bytes:Box<[u8;4096]>}
impl Memory{
    fn new()->Self{let mut bytes=Box::new([0;4096]);let mut pages=vec![std::ptr::null_mut();5];pages[4]=bytes.as_mut_ptr();Self{pages,_bytes:bytes}}
    fn read<const N:usize>(&self,address:u32)->[u8;N]{
        #[cfg(fast_scalar_bench)]
        if let Some(value)=unsafe{pokemon3ds_runtime::fast_scalar::read::<N>(&self.pages,address)}{return value;}
        let first=(address>>12)as usize;let last=((address.checked_add(N as u32-1).unwrap())>>12)as usize;
        assert!((first..=last).all(|i|!self.pages[i].is_null()));
        let mut value=[0;N];let mut copied=0;
        while copied<N{let position=address+copied as u32;let offset=(position&4095)as usize;
            let count=(4096-offset).min(N-copied);
            unsafe{std::ptr::copy_nonoverlapping(self.pages[(position>>12)as usize].add(offset),value[copied..].as_mut_ptr(),count);}
            copied+=count;
        }value
    }
    fn write<const N:usize>(&mut self,address:u32,value:&[u8;N]){
        #[cfg(fast_scalar_bench)]
        if unsafe{pokemon3ds_runtime::fast_scalar::write::<N>(&self.pages,address,value)}{return;}
        let first=(address>>12)as usize;let last=((address.checked_add(N as u32-1).unwrap())>>12)as usize;
        assert!((first..=last).all(|i|!self.pages[i].is_null()));
        let mut copied=0;
        while copied<N{let position=address+copied as u32;let offset=(position&4095)as usize;let count=(4096-offset).min(N-copied);
            unsafe{std::ptr::copy_nonoverlapping(value[copied..].as_ptr(),self.pages[(position>>12)as usize].add(offset),count);}copied+=count;
        }
    }
}
impl Bus for Memory{
    fn read8(&mut self,a:u32)->u8{self.read::<1>(a)[0]}
    fn read16(&mut self,a:u32)->u16{u16::from_le_bytes(self.read(a))}
    fn read32(&mut self,a:u32)->u32{u32::from_le_bytes(self.read(a))}
    fn write8(&mut self,a:u32,v:u8){self.write(a,&[v]);}
    fn write16(&mut self,a:u32,v:u16){self.write(a,&v.to_le_bytes());}
    fn write32(&mut self,a:u32,v:u32){self.write(a,&v.to_le_bytes());}
}
impl AotMemory for Memory{fn page_tables(&self)->(*const *mut u8,*const *mut u8){(std::ptr::null(),std::ptr::null())}}
unsafe extern "C" fn native(ptr:*mut Context){unsafe{
    let c=&mut*ptr;let host=&*c.host;
    for i in 0..c.r[1]{let a=0x4000+((i*13)&2047);let value=(host.read32)(ptr,a);(host.write32)(ptr,a,value.wrapping_add(1));}
    c.r[0]=c.r[0].wrapping_add(1);c.budget-=1;c.exit=EXIT_SVC;c.svc=8;
}}
fn main(){
    static ENTRIES:[Entry;1]=[Entry{address:0x1000,code:native}];
    let linked=unsafe{Linked::new(1,recomp_abi::ABI,ENTRIES.as_ptr().cast(),1,std::ptr::null(),0)};
    let lib=Library::linked(&linked).unwrap();let mut cpu=Cpu::new();cpu.regs[15]=0x1000;
    if std::env::args().nth(1).as_deref()==Some("callbacks"){cpu.regs[1]=32;}
    let mut memory=Memory::new();let start=Instant::now();
    for _ in 0..200000{black_box(switch_fast::advance(black_box(&mut cpu),black_box(&mut memory),Some(&lib),8192));}
    println!("{} {}",start.elapsed().as_nanos(),cpu.cycles);
}
