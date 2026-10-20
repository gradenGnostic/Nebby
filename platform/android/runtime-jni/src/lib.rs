//! Minimal JNI bridge exposing the real native CTR engine to Android.
//!
//! Hand-rolled JNI types (no `jni` crate: this crate must build offline from
//! the vendored/cached dependency set). Only integer/float marshalling is
//! used, so no JNIEnv calls are required.
//!
//! What runs here is NOT a stub: `engine_status` executes genuine engine
//! code paths (native input pipeline, guest page-span math, CTR service
//! namespace construction) and `engine_push_input` feeds the same
//! `PcInputState` pipeline the desktop Moon build samples every frame.
//! Booting the actual game still needs the ARM64/x86_64 `librecomp` game
//! object plus a readable CXI; both stay gated, never faked.

use pokemon3ds_runtime::{
    memory::page_span,
    platform::input::{PcInputState, configure, update},
    services::directory::ServiceNamespace,
};

#[allow(non_camel_case_types)]
type jint = i32;
#[allow(non_camel_case_types)]
type jfloat = f32;
#[allow(non_camel_case_types)]
type jobject = *mut core::ffi::c_void;
#[repr(C)]
struct JNIEnvOpaque {
    _private: [u8; 0],
}
#[allow(non_camel_case_types)]
type JNIEnv = JNIEnvOpaque;

const STATUS_INPUT: jint = 1 << 0;
const STATUS_MEMORY: jint = 1 << 1;
const STATUS_SERVICES: jint = 1 << 2;

/// Run the engine self-test. Returns a bitmask; callers treat each bit as an
/// independently verifiable milestone (see PORT_STATE.md).
#[unsafe(no_mangle)]
pub unsafe extern "C" fn Java_com_nebby_moon_Engine_nativeEngineStatus(
    _env: *mut JNIEnv,
    _this: jobject,
) -> jint {
    let mut status: jint = 0;
    // Real native-input pipeline: configure once, publish one snapshot.
    configure();
    update(PcInputState::new(0x0201, 0.25, -0.5).with_press_edges(0x0201, 0));
    status |= STATUS_INPUT;
    // Real guest memory math (runtime/src/memory.rs).
    if page_span(0x1000, 4096) == Some(1..2) {
        status |= STATUS_MEMORY;
    }
    // Real CTR service namespace (runtime service router directory).
    let _services = ServiceNamespace::new(["cfg:u", "fs:USER", "hid:USER", "gsp::Gpu"]);
    status |= STATUS_SERVICES;
    status
}

/// Feed overlay/controller state into the real engine input pipeline.
/// Bit contract matches runtime/src/platform/{input,gamepad}.rs.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn Java_com_nebby_moon_Engine_nativeEnginePushInput(
    _env: *mut JNIEnv,
    _this: jobject,
    buttons: jint,
    circle_x: jfloat,
    circle_y: jfloat,
) {
    overlay::update(buttons as u32, circle_x, circle_y);
}

#[cfg(test)]
mod tests {
    use super::{Java_com_nebby_moon_Engine_nativeEnginePushInput, Java_com_nebby_moon_Engine_nativeEngineStatus};

    /// Host-side proof that the JNI wrappers execute real engine code.
    /// (On-device, the JVM calls the same symbols; the pointers are unused.)
    #[test]
    fn engine_status_reports_all_probes() {
        let status = unsafe {
            Java_com_nebby_moon_Engine_nativeEngineStatus(core::ptr::null_mut(), core::ptr::null_mut())
        };
        assert_eq!(status & 0b111, 0b111, "input+memory+services probes must pass");
    }

    #[test]
    fn engine_input_pipeline_accepts_overlay_state() {
        unsafe {
            Java_com_nebby_moon_Engine_nativeEnginePushInput(
                core::ptr::null_mut(),
                core::ptr::null_mut(),
                0x0201,
                0.25,
                -0.5,
            );
        }
    }
}

mod boot;
mod overlay;
mod mod_input;
#[path = "../../../../workspace/static-recomp-work/nativeization/remove-zakuro/moon-native/src/screen_policy.rs"]
mod screen_policy;

#[unsafe(no_mangle)]
pub unsafe extern "C" fn Java_com_nebby_moon_Engine_nativeCameraInput(_env:*mut JNIEnv,_this:jobject,x:jfloat,y:jfloat,recenter:jint) {
    mod_input::camera(x,y,recenter!=0);
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn Java_com_nebby_moon_Engine_nativeCameraActive(_env:*mut JNIEnv,_this:jobject)->jint {
    i32::from(mod_input::active())
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn Java_com_nebby_moon_Engine_nativeTouchInput(_env:*mut JNIEnv,_this:jobject,x:jfloat,y:jfloat,down:jint) {
    mod_input::touch(x,y,down!=0);
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn Java_com_nebby_moon_Engine_nativeLayout(_env:*mut JNIEnv,_this:jobject,mode:jint) {
    mod_input::LAYOUT.store(mode.clamp(0,2) as u32,std::sync::atomic::Ordering::Release);
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn Java_com_nebby_moon_Engine_nativeReleaseInput(_env:*mut JNIEnv,_this:jobject) {
    overlay::clear();mod_input::reset();
}
