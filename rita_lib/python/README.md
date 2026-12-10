Rita Python bundle

Contents:
- `librita.so`: shared library built from the Rita C API.
- `rita.py`: ctypes wrapper for the C API.
- `rita_protocol.py`: typing protocol for host integrations.

Usage:
1) Copy this entire folder into your project (keep `librita.so`, `rita.py`, and
   `rita_protocol.py` together).
2) Add the folder to `PYTHONPATH` or `sys.path`, then `import rita`.

Notes:
- Build/update this folder with `make python` from the Rita repo.
- The shared library name may differ by platform (e.g., `librita.dylib` on macOS).
