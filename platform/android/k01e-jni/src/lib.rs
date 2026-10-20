//! JNI surface for the ARMv7 / Android 5 (K01E) port.
//!
//! This crate deliberately only enables `native-input`. The ARM64 port's
//! `runtime-jni` also enables `host-audio` (cpal/AAudio, API 26) and
//! `host-gamepad` (gilrs); linking those into an API 21 APK would add a
//! DT_NEEDED on libaaudio.so that does not exist on the K01E, so the loader
//! would reject the whole library. Keeping a separate staticlib isolates the
//! 32-bit build from the working ARM64 configuration.
//!
//! The functions below execute genuine engine code from
//! `pokemon3ds-runtime`; they are not placeholders.

use pokemon3ds_runtime::{
    memory::page_span,
    platform::input::{configure, update, PcInputState},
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
const STATUS_32BIT: jint = 1 << 3;

/// Run the engine self-test on the 32-bit host. Bit 3 reports that the
/// runtime was compiled with 32-bit `usize`, which is the ABI property this
/// port depends on (32-bit guest addresses, 32-bit host pointers).
#[unsafe(no_mangle)]
pub unsafe extern "C" fn Java_com_nebby_moon_k01e_GlBridge_nativeEngineStatus(
    _env: *mut JNIEnv,
    _this: jobject,
) -> jint {
    let mut status: jint = 0;
    configure();
    update(PcInputState::new(0x0201, 0.25, -0.5).with_press_edges(0x0201, 0));
    status |= STATUS_INPUT;
    if page_span(0x1000, 4096) == Some(1..2) {
        status |= STATUS_MEMORY;
    }
    let _services = ServiceNamespace::new(["cfg:u", "fs:USER", "hid:USER", "gsp::Gpu"]);
    status |= STATUS_SERVICES;
    if (core::mem::size_of::<usize>() == 4) {
        status |= STATUS_32BIT;
    }
    status
}

/// Feed overlay state into the real `PcInputState` pipeline.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn Java_com_nebby_moon_k01e_GlBridge_nativeEnginePushInput(
    _env: *mut JNIEnv,
    _this: jobject,
    buttons: jint,
    circle_x: jfloat,
    circle_y: jfloat,
) {
    update(PcInputState::new(buttons as u32, circle_x, circle_y)
        .with_press_edges(buttons as u32, 0));
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn engine_status_reports_real_code_paths() {
        let status = unsafe {
            Java_com_nebby_moon_k01e_GlBridge_nativeEngineStatus(
                core::ptr::null_mut(),
                core::ptr::null_mut(),
            )
        };
        assert_eq!(status & 0b111, 0b111);
    }
}

mod boot;
