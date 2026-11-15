// SPDX-License-Identifier: MIT OR Apache-2.0
use std::{collections::HashMap, fs, sync::{Condvar, Mutex}, time::{Duration, Instant}};
unsafe extern "C" { fn nebby_probe_log(message: *const u8, length: usize); }
fn log(message: &str) { unsafe { nebby_probe_log(message.as_ptr(), message.len()); } }

#[unsafe(no_mangle)]
pub extern "C" fn nebby_rust_std_probe() -> i32 {
    log("NEBBY_RUST_STD_PROBE Rust entered\n");
    std::panic::set_hook(Box::new(|info| log(&format!("NEBBY_RUST_STD_PROBE PANIC: {info}\n"))));
    let result = (|| -> Result<(), Box<dyn std::error::Error>> {
        let start = Instant::now();
        let mut map = HashMap::new();
        map.insert("real allocation + randomized HashMap", 42);
        assert_eq!(map.values().sum::<i32>(), 42);
        log("NEBBY_RUST_STD_PROBE allocation/hash/TLS PASS\n");

        // Only this public probe's own file is created/read/deleted.
        let directory = "sdmc:/switch/nebby-rust-std-probe";
        fs::create_dir_all(directory)?;
        let path = "sdmc:/switch/nebby-rust-std-probe/roundtrip.tmp";
        let payload = b"Nebby isolated Rust std/libnx filesystem probe\n";
        fs::write(path, payload)?;
        assert_eq!(fs::metadata(path)?.len(), payload.len() as u64);
        assert_eq!(fs::read(path)?, payload);
        let found = fs::read_dir(directory)?.any(|entry| {
            entry.map(|e| e.file_name() == "roundtrip.tmp").unwrap_or(false)
        });
        assert!(found, "readdir did not return the probe file");
        fs::remove_file(path)?;
        fs::remove_dir(directory)?;
        log("NEBBY_RUST_STD_PROBE write/stat/read/readdir/unlink PASS\n");

        let mutex = Mutex::new(7u32);
        let cond = Condvar::new();
        let guard = mutex.lock().unwrap();
        assert!(mutex.try_lock().is_err(), "mutex did not exclude a second lock");
        let before_wait = Instant::now();
        let (mut guard, timeout) = cond.wait_timeout(guard, Duration::from_millis(25)).unwrap();
        assert!(timeout.timed_out(), "condition variable did not time out");
        assert!(before_wait.elapsed() >= Duration::from_millis(20), "condition wait returned early");
        *guard += 1;
        drop(guard);
        cond.notify_one();
        cond.notify_all();
        assert_eq!(*mutex.lock().unwrap(), 8);
        assert!(start.elapsed() >= Duration::from_millis(20));
        log("NEBBY_RUST_STD_PROBE Instant/Mutex/Condvar timed wait PASS\n");
        Ok(())
    })();
    match result {
        Ok(()) => { log("NEBBY_RUST_STD_PROBE ALL PASS\n"); 0 }
        Err(error) => { log(&format!("NEBBY_RUST_STD_PROBE FAIL: {error}\n")); 1 }
    }
}
