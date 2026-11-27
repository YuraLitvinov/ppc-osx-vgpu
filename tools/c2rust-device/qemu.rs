//! Safe layer over QEMU's C API.  `unsafe` for the device's C calls lives
//! here, each use with its justification.
use super::dev_ns::{memory_region_get_ram_ptr, PPCMacGPUState};
use core::ffi::{c_char, CStr};

/// Handle to the card's VRAM (the RAM block behind `s.vram`).
///
/// The block is allocated in `realize` and lives as long as the device, so
/// the handle holds the host pointer and length rather than borrowing the
/// device state, which the draw and 2D code mutate at the same time.  Every
/// access is bounds-checked against `len`; accesses are unaligned-safe.
#[derive(Clone, Copy)]
pub struct Vram {
    ptr: *mut u8,
    len: usize,
}

impl Vram {
    pub fn of(s: &PPCMacGPUState) -> Vram {
        // SAFETY: `s.vram` is an initialised RAM MemoryRegion once realized;
        // the call only reads the region's host mapping.
        let ptr = unsafe { memory_region_get_ram_ptr(&s.vram) } as *mut u8;
        Vram { ptr, len: s.vram_size as usize }
    }

    pub fn len(&self) -> usize {
        self.len
    }

    /// Raw base pointer, for code not yet converted to the checked accessors.
    pub fn as_mut_ptr(&self) -> *mut u8 {
        self.ptr
    }

    fn span(&self, off: u64, n: usize) -> Option<usize> {
        let off = usize::try_from(off).ok()?;
        (off.checked_add(n)? <= self.len).then_some(off)
    }

    pub fn get8(&self, off: u64) -> Option<u8> {
        let o = self.span(off, 1)?;
        // SAFETY: o + 1 <= len and ptr..ptr+len is the live RAM block.
        Some(unsafe { self.ptr.add(o).read() })
    }

    pub fn get16(&self, off: u64) -> Option<u16> {
        let o = self.span(off, 2)?;
        // SAFETY: o + 2 <= len, see get8.
        Some(u16::from_le(unsafe { self.ptr.add(o).cast::<u16>().read_unaligned() }))
    }

    pub fn get32(&self, off: u64) -> Option<u32> {
        let o = self.span(off, 4)?;
        // SAFETY: o + 4 <= len, see get8.
        Some(u32::from_le(unsafe { self.ptr.add(o).cast::<u32>().read_unaligned() }))
    }

    pub fn put8(&self, off: u64, v: u8) -> bool {
        let Some(o) = self.span(off, 1) else { return false };
        // SAFETY: o + 1 <= len, see get8.
        unsafe { self.ptr.add(o).write(v) };
        true
    }

    pub fn put16(&self, off: u64, v: u16) -> bool {
        let Some(o) = self.span(off, 2) else { return false };
        // SAFETY: o + 2 <= len, see get8.
        unsafe { self.ptr.add(o).cast::<u16>().write_unaligned(v.to_le()) };
        true
    }

    pub fn put32(&self, off: u64, v: u32) -> bool {
        let Some(o) = self.span(off, 4) else { return false };
        // SAFETY: o + 4 <= len, see get8.
        unsafe { self.ptr.add(o).cast::<u32>().write_unaligned(v.to_le()) };
        true
    }

    /// Copy `out.len()` bytes starting at `off` into `out`.
    pub fn read_bytes(&self, off: u64, out: &mut [u8]) -> bool {
        let Some(o) = self.span(off, out.len()) else { return false };
        // SAFETY: o + out.len() <= len; `out` is a distinct Rust buffer.
        unsafe { core::ptr::copy_nonoverlapping(self.ptr.add(o), out.as_mut_ptr(), out.len()) };
        true
    }

    /// Copy `data` into VRAM at `off`.
    pub fn write_bytes(&self, off: u64, data: &[u8]) -> bool {
        let Some(o) = self.span(off, data.len()) else { return false };
        // SAFETY: o + data.len() <= len; `data` is a distinct Rust buffer.
        unsafe { core::ptr::copy_nonoverlapping(data.as_ptr(), self.ptr.add(o), data.len()) };
        true
    }

    /// memmove within VRAM (ranges may overlap).
    pub fn copy_within(&self, src: u64, dst: u64, n: usize) -> bool {
        let (Some(s), Some(d)) = (self.span(src, n), self.span(dst, n)) else { return false };
        // SAFETY: both ranges are inside the block; `copy` handles overlap.
        unsafe { core::ptr::copy(self.ptr.add(s), self.ptr.add(d), n) };
        true
    }
}

/// A C string argument of a log message, as text.  Callers pass either a
/// string literal or a pointer from the device's static name tables, both
/// NUL-terminated and alive for the call; a null pointer prints "(null)".
pub fn cstr(p: *const c_char) -> String {
    if p.is_null() {
        return "(null)".into();
    }
    // SAFETY: see above: NUL-terminated, valid for the duration of the call.
    unsafe { CStr::from_ptr(p) }.to_string_lossy().into_owned()
}

/// `getenv` with a checked name.  The result points into the process
/// environment and is only valid until the environment changes; callers read
/// it immediately (it is never stored).
pub fn getenv(name: &CStr) -> *const c_char {
    // SAFETY: `name` is a valid NUL-terminated string.
    unsafe { super::dev_ns::getenv(name.as_ptr()) }
}
