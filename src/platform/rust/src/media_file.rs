use crate::status::{self, Error, Result};
use std::fs::{File, OpenOptions};
use std::path::Path;

pub(crate) fn open_regular_file(path: &Path) -> Result<(File, std::fs::Metadata)> {
    let mut options = OpenOptions::new();
    options.read(true);
    #[cfg(unix)] {
        use std::os::unix::fs::OpenOptionsExt;
        // NONBLOCK prevents a substituted FIFO from hanging before fstat.
        options.custom_flags(libc::O_NOFOLLOW | libc::O_NONBLOCK | libc::O_CLOEXEC);
    }
    #[cfg(windows)] {
        use std::os::windows::fs::OpenOptionsExt;
        // Inspect the object, never follow a junction/symlink. Allow path
        // movement but deny a concurrent writer while this handle is alive.
        options.custom_flags(0x0020_0000).share_mode(0x1 | 0x4);
    }
    let file = options.open(path)?;
    let metadata = file.metadata()?;
    #[cfg(windows)] {
        use std::os::windows::fs::MetadataExt;
        if metadata.file_attributes() & 0x400 != 0 {
            return Err(Error::new(status::INVALID_ARGUMENT));
        }
    }
    if !metadata.is_file() {
        return Err(Error::new(status::INVALID_ARGUMENT));
    }
    Ok((file, metadata))
}
