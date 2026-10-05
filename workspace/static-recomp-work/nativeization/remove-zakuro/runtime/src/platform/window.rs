//! Production SDL/PICA host window lifecycle; no emulator shell dependency.
use std::{ffi::{c_char,c_void,CString},path::Path};
#[link(name="dl")]
unsafe extern "C"{fn dlopen(path:*const c_char,flags:i32)->*mut c_void;fn dlsym(handle:*mut c_void,name:*const c_char)->*mut c_void;fn dlclose(handle:*mut c_void)->i32;}
pub struct HostWindow {
    library:*mut c_void,running:unsafe extern "C" fn()->u32,
    shutdown:unsafe extern "C" fn()->u32,closed:bool,
    input:unsafe extern "C" fn(*mut HostInput),
    edges:unsafe extern "C" fn()->u64,
}
#[repr(C)]
#[derive(Default,Clone,Copy)]
pub struct HostInput{pub buttons:u32,pub circle_x:f32,pub circle_y:f32,pub touch_x:i32,pub touch_y:i32,pub touch_down:u32,pub pressed_buttons:u32,pub pressed_circle:u32}
impl HostWindow {
    pub fn open(path:&Path)->Result<Self,String> {
        let path=CString::new(path.as_os_str().as_encoded_bytes()).map_err(|_|"invalid host renderer path")?;
        let library=unsafe{dlopen(path.as_ptr(),2)};
        if library.is_null(){return Err("native renderer library unavailable".into());}
        let running=unsafe{dlsym(library,c"pokemon3ds_host_window_running".as_ptr())};
        let shutdown=unsafe{dlsym(library,c"pokemon3ds_host_shutdown".as_ptr())};
        let input=unsafe{dlsym(library,c"moon_single_screen_input".as_ptr())};
        let edges=unsafe{dlsym(library,c"moon_single_screen_press_edges".as_ptr())};
        if running.is_null()||shutdown.is_null()||input.is_null()||edges.is_null(){unsafe{dlclose(library);}return Err("native window lifecycle ABI missing".into());}
        Ok(Self{library,running:unsafe{std::mem::transmute(running)},shutdown:unsafe{std::mem::transmute(shutdown)},input:unsafe{std::mem::transmute(input)},edges:unsafe{std::mem::transmute(edges)},closed:false})
    }
    pub fn running(&self)->bool{!self.closed&&unsafe{(self.running)()!=0}}
    pub fn input(&self)->HostInput{let mut value=HostInput::default();unsafe{(self.input)(&mut value);let edges=(self.edges)();value.pressed_buttons=edges as u32;value.pressed_circle=(edges>>32)as u32;}value}
    /// Call while guest resource callbacks and process memory are still alive.
    pub fn shutdown(&mut self)->Result<(),String> {
        if !self.closed {
            if unsafe{(self.shutdown)()==0}{return Err("native renderer teardown failed".into());}
            self.closed=true;
        }Ok(())
    }
}
impl Drop for HostWindow {
    fn drop(&mut self){if let Err(error)=self.shutdown(){log::error!("{error}");}unsafe{dlclose(self.library);}}
}
#[cfg(test)]mod tests {
    use super::*;
    #[test]fn missing_window_library(){assert!(HostWindow::open(Path::new("/missing/native-window.so")).is_err());}
}
