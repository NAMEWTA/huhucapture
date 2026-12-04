pub const OK: i32 = 0;
pub const INVALID_ARGUMENT: i32 = -1;
pub const IO: i32 = -3;
pub const CANCELLED: i32 = -4;
pub const LENGTH_MISMATCH: i32 = -8;
pub const INVALID_MEDIA: i32 = -9;
pub const PANIC: i32 = -12;
pub const LIMIT_EXCEEDED: i32 = -13;

#[derive(Debug)]
pub struct Error {
    pub status: i32,
}

pub type Result<T> = std::result::Result<T, Error>;

impl Error {
    pub fn new(status: i32) -> Self {
        Self { status }
    }
}

impl From<std::io::Error> for Error {
    fn from(_: std::io::Error) -> Self {
        Self::new(IO)
    }
}
