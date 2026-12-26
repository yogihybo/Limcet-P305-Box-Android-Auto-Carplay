# ui-screenshot

Makes `docs/images/system-info.png`, the README's picture of the System Information page, on a PC:

```sh
make -C custom_ui screenshot VERSION=v1.0.1
```

It runs the interface's own compiled code in an ARM emulator (`qemu-user-static`) and draws to memory, so the layout is what
the box shows. The readings aren't live: `main.cpp` supplies values noted from the test car. The kernel and BlueZ
versions come from the build. Run it again when the page changes.
