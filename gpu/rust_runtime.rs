// The SDK's Mesa archives contain Rust crates but omit their standard
// library. Build a real matching runtime archive; no replacement stubs for
// Rust allocation, panics or shader compiler functionality.
#[unsafe(no_mangle)]
pub extern "C" fn ico_nx_rust_runtime_anchor() {}
