//! Desktop PTM: no pedometer hardware and therefore no recorded steps.
//! Wire contract references: devkitPro/libctru services/ptmu.c;
//! Azahar core/hle/service/ptm/ptm.cpp (behavior reference, no copied code).
use super::router::ServiceMemory;
pub fn dispatch(words:&mut [u32;64],memory:&mut impl ServiceMemory)->Result<(),String>{
    match words[0] {
        0x000b00c2=>{
            let bytes=words[1].checked_mul(2).ok_or("PTM step size overflow")? as usize;
            let descriptor=words[4];let address=words[5];
            if descriptor&15!=12 || (descriptor>>4) as usize!=bytes || bytes>0x100000 || !memory.check_span(address,bytes,true) {
                return Err("PTM invalid step-history write descriptor".into());
            }
            if !memory.write_span(address,&vec![0;bytes]){return Err("PTM step-history write failed".into());}
            words[0]=0x000b0042;words[1]=0;words[2]=descriptor;words[3]=address;
            log::info!("NATIVE_PTM step_history bytes={bytes} source=no_pedometer");
            Ok(())
        }
        request=>Err(format!("native PTM command not implemented: {request:08x}")),
    }
}
#[cfg(test)] mod tests {
    use super::*;
    struct Memory([u8;48]);
    impl ServiceMemory for Memory {
        fn check_span(&self,a:u32,n:usize,_:bool)->bool{(a as usize).checked_add(n).is_some_and(|end|end<=48)}
        fn read_span(&mut self,a:u32,b:&mut[u8])->bool{if !self.check_span(a,b.len(),false){return false;}b.copy_from_slice(&self.0[a as usize..a as usize+b.len()]);true}
        fn write_span(&mut self,a:u32,b:&[u8])->bool{if !self.check_span(a,b.len(),true){return false;}self.0[a as usize..a as usize+b.len()].copy_from_slice(b);true}
    }
    #[test] fn empty_history_has_valid_returned_write_descriptor(){
        let mut memory=Memory([0xff;48]);let mut words=[0;64];
        words[0]=0x000b00c2;words[1]=24;words[4]=48<<4|12;
        dispatch(&mut words,&mut memory).unwrap();
        assert_eq!(&words[..4],&[0x000b0042,0,48<<4|12,0]);assert_eq!(memory.0,[0;48]);
    }
    #[test] fn malformed_span_cannot_write_memory(){
        let mut memory=Memory([0xff;48]);let mut words=[0;64];
        words[0]=0x000b00c2;words[1]=24;words[4]=48<<4|12;words[5]=1;
        assert!(dispatch(&mut words,&mut memory).is_err());assert_eq!(memory.0,[0xff;48]);
    }
}
