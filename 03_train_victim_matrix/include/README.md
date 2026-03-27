# Train/Victim Includes

This stage intentionally keeps no local C headers that duplicate shared utilities.

## Shared ownership

Headers are reused from `../../02_channels_and_primitives/include/`:
- `timer_backend.h`
- `cache_ops_abi.h`
