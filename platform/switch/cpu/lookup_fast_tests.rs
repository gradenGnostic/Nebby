#[cfg(test)] mod switch_lookup_tests {
    use super::*;
    use recomp_abi::{Entry,Module};
    unsafe extern "C" fn code(_: *mut Context) {}
    #[test] fn exact_cache_keys_keep_thumb_and_collisions_separate() {
        static ENTRIES:[Entry;2]=[Entry{address:0x1000,code},Entry{address:0x1001,code}];
        let linked=unsafe{Linked::new(1,recomp_abi::ABI,ENTRIES.as_ptr().cast(),2,std::ptr::NonNull::<Module>::dangling().as_ptr().cast(),0)};
        let lib=Library::linked(&linked).unwrap();
        for _ in 0..3 {for address in [0x1000,0x1001,0x1002,0,0x2000,0x8000000] {
            assert_eq!(lib.lookup(address).map(|f|f as usize),lib.code.lookup(address).map(|f|f as usize));
        }}
    }
    #[test] fn placement_invalidates_cached_hits_and_misses() {
        // The ABI module's private layout is repr(C); create its documented
        // linked-table wire representation without accessing private fields.
        #[repr(C)] struct WireModule {name:*const std::ffi::c_char,base:*mut u32,size:u32,count:u32,entries:*const Entry}
        let entries=[Entry{address:4,code}];let mut base=0u32;
        let module=WireModule{name:c"test".as_ptr(),base:&mut base,size:256,count:1,entries:entries.as_ptr()};
        assert_eq!(std::mem::size_of::<WireModule>(),std::mem::size_of::<Module>());
        let linked=unsafe{Linked::new(1,recomp_abi::ABI,std::ptr::NonNull::<Entry>::dangling().as_ptr().cast(),0,(&module as *const WireModule).cast(),1)};
        let mut lib=Library::linked(&linked).unwrap();
        assert!(lib.lookup(0x1004).is_none());lib.place("test",0x1000);
        assert!(lib.lookup(0x1004).is_some());assert_eq!(base,0x1000);
        lib.place("test",0x2000);assert!(lib.lookup(0x1004).is_none());assert!(lib.lookup(0x2004).is_some());
        lib.place("test",0);assert!(lib.lookup(0x2004).is_none());
    }
}
