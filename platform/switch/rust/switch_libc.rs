// SPDX-License-Identifier: MIT OR Apache-2.0
// AArch64 Horizon/libnx overlay for libc 0.2.189. The original libc source and
// its MIT/Apache licenses are retained in the isolated staging copy.
// Layouts follow devkitA64 newlib sys/_pthreadtypes.h, sys/stat.h and libnx's
// BSD socket headers. This module is selected ONLY for 64-bit Horizon.
use crate::prelude::*;

s! {
    pub struct hostent {
        pub h_name: *mut c_char,
        pub h_aliases: *mut *mut c_char,
        pub h_addrtype: c_int,
        pub h_length: c_int,
        pub h_addr_list: *mut *mut c_char,
    }
    pub struct pollfd { pub fd: c_int, pub events: c_short, pub revents: c_short }
    pub struct sockaddr { pub sa_len: u8, pub sa_family: u8, pub sa_data: [c_char; 14] }
    pub struct sockaddr_storage {
        pub ss_len: u8, pub ss_family: u8,
        __ss_pad1: [c_char; 6], __ss_align: i64, __ss_pad2: [c_char; 112],
    }
    pub struct sockaddr_in {
        pub sin_len: u8, pub sin_family: u8, pub sin_port: crate::in_port_t,
        pub sin_addr: crate::in_addr, pub sin_zero: [c_char; 8],
    }
    pub struct sockaddr_in6 {
        pub sin6_family: u8, pub sin6_port: crate::in_port_t,
        pub sin6_flowinfo: u32, pub sin6_addr: crate::in6_addr, pub sin6_scope_id: u32,
    }
    pub struct msghdr {
        pub msg_name: *mut c_void, pub msg_namelen: crate::socklen_t,
        pub msg_iov: *mut crate::iovec, pub msg_iovlen: c_int,
        pub msg_control: *mut c_void, pub msg_controllen: crate::socklen_t,
        pub msg_flags: c_int,
    }
    pub struct pthread_attr_t {
        pub stackaddr: *mut c_void, pub stacksize: c_int,
        pub schedparam: crate::sched_param, pub detachstate: c_int,
    }
    // Union storage: either a u32 normal lock or { u32 lock, u32 counter }.
    pub struct pthread_mutex_t { pub type_: c_int, pub lock: [u32; 2] }
    pub struct pthread_mutexattr_t { pub type_: c_int }
    pub struct pthread_cond_t { pub clock_id: crate::clockid_t, pub cond: u32 }
    pub struct pthread_condattr_t { pub clock_id: crate::clockid_t }
    pub struct pthread_rwlock_t {
        pub lock: u32, pub cond_r: u32, pub cond_w: u32, pub counters: u32,
    }
    pub struct pthread_rwlockattr_t { __empty: [u8; 0] }
}

pub const PTHREAD_MUTEX_INITIALIZER: pthread_mutex_t = pthread_mutex_t { type_: 0, lock: [0; 2] };
pub const PTHREAD_COND_INITIALIZER: pthread_cond_t = pthread_cond_t { clock_id: 1, cond: 0 };
pub const PTHREAD_RWLOCK_INITIALIZER: pthread_rwlock_t = pthread_rwlock_t {
    lock: 0, cond_r: 0, cond_w: 0, counters: 0,
};
