# Cache Ops Module

This is the kernel helper that proxies privileged cache maintenance instructions through `/dev/cache_ops`.

## Review focus

Primary files:
- `cache_ops.c`
- `cache_ops.h`
- `Makefile`

This subdirectory matters because later I-cache and D-cache experiments depend on it.
