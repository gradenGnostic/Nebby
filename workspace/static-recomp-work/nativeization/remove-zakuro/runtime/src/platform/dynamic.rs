//! Native library ownership primitives shared by every runtime subsystem.
//! Paths crossing the C ABI use UTF-8 on Windows, native bytes on Unix.
use std::{ffi::{c_char,c_void,CString},path::Path};

pub(crate) fn library_path(path:&Path)->Result<CString,&'static str>{
    #[cfg(unix)]
    {use std::os::unix::ffi::OsStrExt;CString::new(path.as_os_str().as_bytes()).map_err(|_|"NUL in library path")}
    #[cfg(windows)]
    {CString::new(path.to_str().ok_or("Invalid Unicode library path")?).map_err(|_|"NUL in library path")}
}

#[cfg(unix)]
#[link(name="dl")]
unsafe extern "C"{
    pub(crate) fn dlopen(path:*const c_char,flags:i32)->*mut c_void;
    pub(crate) fn dlsym(handle:*mut c_void,name:*const c_char)->*mut c_void;
    pub(crate) fn dlclose(handle:*mut c_void)->i32;
}

#[cfg(windows)]
mod windows{
    use super::*;
    use std::{ffi::CStr,os::windows::ffi::OsStrExt};
    #[link(name="kernel32")]
    unsafe extern "system"{
        fn LoadLibraryExW(path:*const u16,file:*mut c_void,flags:u32)->*mut c_void;
        fn GetProcAddress(handle:*mut c_void,name:*const c_char)->*mut c_void;
        fn FreeLibrary(handle:*mut c_void)->i32;
        fn GetModuleHandleW(name:*const u16)->*mut c_void;
        fn GetModuleFileNameW(handle:*mut c_void,name:*mut u16,size:u32)->u32;
    }
    pub(crate) unsafe fn dlopen(path:*const c_char,_flags:i32)->*mut c_void{
        if path.is_null(){return std::ptr::null_mut();}
        let Ok(path)=unsafe{CStr::from_ptr(path)}.to_str() else{return std::ptr::null_mut();};
        let path=Path::new(path);
        // Absolute filenames load dependencies beside the DLL, not beside cwd.
        let absolute=std::fs::canonicalize(path).ok();
        let selected=absolute.as_deref().unwrap_or(path);
        let wide:Vec<u16>=selected.as_os_str().encode_wide().chain(Some(0)).collect();
        unsafe{LoadLibraryExW(wide.as_ptr(),std::ptr::null_mut(),if absolute.is_some(){8}else{0})}
    }
    pub(crate) unsafe fn dlsym(handle:*mut c_void,name:*const c_char)->*mut c_void{
        if handle.is_null()||name.is_null(){return std::ptr::null_mut();}
        let symbol=unsafe{GetProcAddress(handle,name)};
        if !symbol.is_null(){return symbol;}
        // Unix dlsym searches dependencies; Windows does not. SDL's host
        // callbacks live in the already-loaded SDL DLL in dynamic builds.
        if unsafe{CStr::from_ptr(name)}.to_bytes().starts_with(b"SDL_"){
            let dll_name:Vec<u16>="SDL2.dll".encode_utf16().chain(Some(0)).collect();
            let module=unsafe{GetModuleHandleW(dll_name.as_ptr())};
            if !module.is_null(){return unsafe{GetProcAddress(module,name)};}
        }
        std::ptr::null_mut()
    }
    pub(crate) unsafe fn dlclose(handle:*mut c_void)->i32{
        if handle.is_null(){return -1;}
        let trace=std::env::var_os("NEBBY_TRACE_DLL_LIFETIME").is_some();
        let name=if trace{let mut buffer=vec![0u16;32768];let length=unsafe{GetModuleFileNameW(handle,buffer.as_mut_ptr(),buffer.len()as u32)};String::from_utf16_lossy(&buffer[..length as usize])}else{String::new()};
        if trace{eprintln!("NATIVE_DLL_UNLOAD begin {name}");}
        let result=if unsafe{FreeLibrary(handle)}!=0{0}else{-1};
        if trace{eprintln!("NATIVE_DLL_UNLOAD end result={result} {name}");}
        result
    }
}
#[cfg(windows)]
pub(crate) use windows::{dlopen,dlsym,dlclose};

#[cfg(test)]mod tests{
    use super::*;
    #[test]fn unicode_library_paths_are_not_lossy(){
        let path=library_path(Path::new("Pokémon games/ネビー/renderer.dll")).unwrap();
        assert_eq!(path.to_str().unwrap(),"Pokémon games/ネビー/renderer.dll");
        assert!(library_path(Path::new("bad\0path")).is_err());
    }
    #[test]fn system_library_lifetime_and_symbols(){
        #[cfg(windows)]let (name,symbol)=(c"kernel32.dll",c"GetTickCount64");
        #[cfg(target_os="linux")]let (name,symbol)=(c"libc.so.6",c"strlen");
        #[cfg(target_os="macos")]let (name,symbol)=(c"/usr/lib/libSystem.B.dylib",c"strlen");
        #[cfg(any(windows,target_os="linux",target_os="macos"))]
        unsafe{
            let handle=dlopen(name.as_ptr(),2);assert!(!handle.is_null());
            assert!(!dlsym(handle,symbol.as_ptr()).is_null());
            assert!(dlsym(handle,c"nebby_missing_symbol_for_test".as_ptr()).is_null());
            assert_eq!(dlclose(handle),0);
        }
    }
}
