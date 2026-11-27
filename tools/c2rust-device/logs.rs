// Hand-written replacements for the three C variadic loggers (seq_log,
// blit_path_log, gpu_debug_log).  Stable Rust cannot define C-variadic
// functions, so the C side (ppc_mac_gpu_inline_shims.c) formats the message
// with vsnprintf and calls these *_msg functions.
#![allow(static_mut_refs)]
use super::dev_ns::*;
use ::core::ffi::{c_char, c_int};

unsafe extern "C" {
    fn getenv(name: *const c_char) -> *mut c_char;
    fn fopen(path: *const c_char, mode: *const c_char) -> *mut FILE;
    fn fputs(s: *const c_char, f: *mut FILE) -> c_int;
    fn fputc(c: c_int, f: *mut FILE) -> c_int;
    fn fflush(f: *mut FILE) -> c_int;
    fn setvbuf(f: *mut FILE, buf: *mut c_char, mode: c_int, size: usize) -> c_int;
    fn fprintf(f: *mut FILE, fmt: *const c_char, ...) -> c_int;
}

#[no_mangle]
pub unsafe extern "C" fn seq_log_msg(msg: *const c_char) {
    if g_seq_log_enabled.get() < 0 {
        let e = getenv(c"PPCGPU_SEQ_LOG".as_ptr());
        g_seq_log_enabled.set((!e.is_null() && *e != b'0' as c_char) as c_int);
    }
    if g_seq_log_enabled.get() == 0 {
        return;
    }
    if g_seq_log.is_null() {
        g_seq_log = fopen(c"/tmp/gpu_seq.log".as_ptr(), c"a".as_ptr());
        if g_seq_log.is_null() {
            return;
        }
        setvbuf(g_seq_log, ::core::ptr::null_mut(), 1, 0); // _IOLBF
    }
    g_seq.set(g_seq.get() + 1);
    fprintf(
        g_seq_log,
        c"%llu %s ".as_ptr(),
        g_seq.get(),
        if g_in_pm4.get() != 0 { c"RING".as_ptr() } else { c"CPU ".as_ptr() },
    );
    fputs(msg, g_seq_log);
    fputc(b'\n' as c_int, g_seq_log);
}

static mut BLIT_FILE: *mut FILE = ::core::ptr::null_mut();

#[no_mangle]
pub unsafe extern "C" fn blit_path_log_msg(path: *const c_char, msg: *const c_char) {
    if BLIT_FILE.is_null() {
        BLIT_FILE = fopen(c"/tmp/gpu_blit_paths.log".as_ptr(), c"w".as_ptr());
        if BLIT_FILE.is_null() {
            return;
        }
        fprintf(BLIT_FILE, c"=== Blit Path Instrumentation ===\n".as_ptr());
    }
    let f = BLIT_FILE;
    let s = &mut g_blit_stats;
    let total = s.sep_count + s.mmio_count + s.bbm_count + s.paint_count + s.hostdata_count;
    fprintf(f, c"[%s #%llu] ".as_ptr(), path, total);
    fputs(msg, f);
    fprintf(f, c"\n".as_ptr());
    if total - s.last_dump >= 500 {
        fprintf(
            f,
            c"--- COUNTS: SEP=%llu MMIO=%llu BBM=%llu PAINT=%llu HD=%llu ---\n".as_ptr(),
            s.sep_count,
            s.mmio_count,
            s.bbm_count,
            s.paint_count,
            s.hostdata_count,
        );
        s.last_dump = total;
        fflush(f);
    }
}

static mut DEBUG_ENABLED: c_int = -1;

#[no_mangle]
pub unsafe extern "C" fn gpu_debug_log_msg(msg: *const c_char) {
    if gpu_track_only() && !gpu_track_pass.get() {
        return;
    }
    if DEBUG_ENABLED < 0 {
        let e = getenv(c"PPCGPU_DEBUG_LOG".as_ptr());
        DEBUG_ENABLED = (!e.is_null() && *e == b'1' as c_char) as c_int;
    }
    if DEBUG_ENABLED == 0 {
        return;
    }
    if gpu_debug_fp.is_null() {
        gpu_debug_fp = fopen(c"/tmp/gpu_all_access.log".as_ptr(), c"w".as_ptr());
        if gpu_debug_fp.is_null() {
            return;
        }
    }
    fprintf(gpu_debug_fp, c"[%06llu] ".as_ptr(), gpu_debug_seq.get());
    gpu_debug_seq.set(gpu_debug_seq.get() + 1);
    fputs(msg, gpu_debug_fp);
    fputc(b'\n' as c_int, gpu_debug_fp);
    fflush(gpu_debug_fp);
}

// ---- Safe front-ends: format lazily, only when the channel is enabled. ----
use core::fmt::Arguments;
use std::ffi::CString;

fn cmsg(a: Arguments) -> CString {
    CString::new(a.to_string().replace('\0', "")).unwrap_or_default()
}

fn debug_on() -> bool {
    // SAFETY: device state is only touched under the BQL.
    unsafe {
        if gpu_track_only() && !gpu_track_pass.get() {
            return false;
        }
        if DEBUG_ENABLED < 0 {
            let e = getenv(c"PPCGPU_DEBUG_LOG".as_ptr());
            DEBUG_ENABLED = (!e.is_null() && *e == b'1' as c_char) as c_int;
        }
        DEBUG_ENABLED != 0
    }
}

pub fn debug(a: Arguments) {
    if debug_on() {
        // SAFETY: valid NUL-terminated string for the call.
        unsafe { gpu_debug_log_msg(cmsg(a).as_ptr()) }
    }
}

pub fn seq(a: Arguments) {
    // SAFETY: valid NUL-terminated string for the call.
    unsafe { seq_log_msg(cmsg(a).as_ptr()) }
}

pub fn blit_path(path: *const c_char, a: Arguments) {
    // SAFETY: `path` is a literal from the caller; message valid for the call.
    unsafe { blit_path_log_msg(path, cmsg(a).as_ptr()) }
}

pub fn qemu(a: Arguments) {
    // SAFETY: "%s" with a valid NUL-terminated string.
    unsafe { qemu_log(c"%s".as_ptr(), cmsg(a).as_ptr()) }
}

/// stderr like C's fprintf(stderr): a failed write is ignored, never a panic.
pub fn err(a: Arguments) {
    use std::io::Write;
    let _ = std::io::stderr().write_fmt(a);
}
