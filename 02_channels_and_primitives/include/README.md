# Shared Headers

This directory owns the shared headers reused by multiple later stages.

## Files

- `timer_backend.h` - compatibility shim; canonical timing header is now `../../timer_backend.h`
- `cache_ops_abi.h` - ioctl ABI for `/dev/cache_ops`

当前 `02_channels_and_primitives/` 继续保留这里的 shim 以减少改动，但真正的简化版 timer backend 已上移到 `paper/` 根目录。
