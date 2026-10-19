//! OS entropy used before CTR services/bootstrap exist. Never fall back to a
//! clock, deterministic PRNG or fabricated console identity on failure.
pub fn random_bytes(bytes:&mut[u8])->std::io::Result<()>{
    #[cfg(unix)]
    {use std::io::Read;std::fs::File::open("/dev/urandom")?.read_exact(bytes)}
    #[cfg(windows)]
    {
        #[link(name="bcrypt")]
        unsafe extern "system"{
            fn BCryptGenRandom(algorithm:*mut std::ffi::c_void,buffer:*mut u8,length:u32,flags:u32)->i32;
        }
        for chunk in bytes.chunks_mut(u32::MAX as usize){
            let status=unsafe{BCryptGenRandom(std::ptr::null_mut(),chunk.as_mut_ptr(),chunk.len()as u32,2)};
            if status<0{return Err(std::io::Error::other(format!("Windows entropy failed: {status:#010x}")));}
        }
        Ok(())
    }
}
#[cfg(test)]mod tests{
    #[test]fn native_os_entropy(){
        let mut bytes=[0;32];super::random_bytes(&mut bytes).unwrap();
        assert!(bytes.iter().any(|&v|v!=0));
        super::random_bytes(&mut[]).unwrap();
    }
}
