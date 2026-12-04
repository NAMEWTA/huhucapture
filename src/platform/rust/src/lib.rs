//! GIF encoding and strict validation in one Rust static library.
#![deny(unsafe_op_in_unsafe_fn)]

mod cancellation;
mod gif_validation;
mod media_file;
mod status;

pub use cancellation::HuhuCancellation;
pub use gif_validation::{HuhuGifInfo, HuhuGifLimits};
pub use gifski::c_api;

use status::{Error, Result};
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::ptr;
use std::slice;

// Force the exact upstream C API's crate into the aggregate archive. The Qt
// validation executable calls its original symbols directly, alongside the GIF validator.
#[used]
static GIFSKI_LINK: unsafe extern "C" fn(*const c_api::GifskiSettings) -> *const c_api::GifskiHandle
    = c_api::gifski_new;

fn boundary(action: impl FnOnce() -> Result<()>) -> i32 {
    match catch_unwind(AssertUnwindSafe(action)) {
        Ok(Ok(())) => status::OK,
        Ok(Err(error)) => error.status,
        Err(_) => status::PANIC,
    }
}

unsafe fn reference<'a, T>(pointer: *const T) -> Result<&'a T> {
    unsafe { pointer.as_ref() }.ok_or_else(|| Error::new(status::INVALID_ARGUMENT))
}

unsafe fn mutable<'a, T>(pointer: *mut T) -> Result<&'a mut T> {
    unsafe { pointer.as_mut() }.ok_or_else(|| Error::new(status::INVALID_ARGUMENT))
}

unsafe fn input<'a>(pointer: *const u8, length: usize, maximum: usize) -> Result<&'a [u8]> {
    if length > maximum || (length != 0 && pointer.is_null()) {
        return Err(Error::new(status::INVALID_ARGUMENT));
    }
    if length == 0 { Ok(&[]) } else { Ok(unsafe { slice::from_raw_parts(pointer, length) }) }
}

unsafe fn text<'a>(pointer: *const u8, length: usize, maximum: usize) -> Result<&'a str> {
    let bytes = unsafe { input(pointer, length, maximum) }?;
    let value = std::str::from_utf8(bytes).map_err(|_| Error::new(status::INVALID_ARGUMENT))?;
    if value.contains('\0') { return Err(Error::new(status::INVALID_ARGUMENT)); }
    Ok(value)
}

unsafe fn output<'a, T>(pointer: *mut *mut T) -> Result<&'a mut *mut T> {
    let output = unsafe { mutable(pointer) }?;
    *output = ptr::null_mut();
    Ok(output)
}

#[no_mangle]
pub extern "C" fn huhu_native_abi_version() -> u32 { 2 }

#[no_mangle]
pub unsafe extern "C" fn huhu_cancellation_create(result: *mut *mut HuhuCancellation) -> i32 {
    boundary(|| {
        let result = unsafe { output(result) }?;
        *result = Box::into_raw(Box::new(HuhuCancellation::default()));
        Ok(())
    })
}

#[no_mangle]
pub unsafe extern "C" fn huhu_cancellation_request(cancellation: *const HuhuCancellation) -> i32 {
    boundary(|| {
        unsafe { reference(cancellation) }?.request();
        Ok(())
    })
}

#[no_mangle]
pub unsafe extern "C" fn huhu_cancellation_free(cancellation: *mut HuhuCancellation) {
    if !cancellation.is_null() {
        let _ = catch_unwind(AssertUnwindSafe(|| drop(unsafe { Box::from_raw(cancellation) })));
    }
}

#[no_mangle]
pub unsafe extern "C" fn huhu_gif_validate_file(path: *const u8, length: usize,
    limits: *const HuhuGifLimits,
    cancellation: *const HuhuCancellation, result: *mut HuhuGifInfo) -> i32 {
    boundary(|| {
        let result = unsafe { mutable(result) }?;
        *result = HuhuGifInfo::default();
        let path = unsafe { text(path, length, 32768) }?;
        let limits = unsafe { reference(limits) }?;
        let cancellation = if cancellation.is_null() { None } else { Some(unsafe { reference(cancellation) }?) };
        *result = gif_validation::validate_file(path, limits, cancellation)?;
        Ok(())
    })
}
