# USB Transfer

`QuasiPC-USB-Transfer.html` moves files between a computer and QuasiPC over
the USB cable, with no Wi-Fi. It is written by `tools/gzpages.py` from
`src/usb_html.h` at every build; QuasiPC also hands it out (NAS > Apps >
USB Transfer > Download the page).

- Open the file with **Chrome** or **Edge** (Windows, macOS, Linux): it uses
  Web Serial, which browsers allow only on pages opened from a file or from an
  https:// address (so it can also be published, e.g. on GitHub Pages). Not
  Firefox, Safari, phones.
- Close any serial monitor using the port first.
- Speed measured on the board: about 270 KB/s to it, 400 KB/s from it.
- Protocol: `src/usbxfer.h`. The ESP32-C6's USB is a fixed serial port, so
  QuasiPC can't appear as a USB drive.
