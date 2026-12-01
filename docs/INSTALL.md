# Installing on the CardputerZero (v0.2.1)

1. Copy the arm64 .deb to the device and install it (it replaces 0.2.0):
   ```sh
   scp cardputer-crawler_0.2.1_arm64.deb pi@<device-ip>:/tmp/
   ssh pi@<device-ip> "sudo apt install /tmp/cardputer-crawler_0.2.1_arm64.deb"
   ```
2. A **Crawler** card with a stone-archway icon appears in the launcher within a few seconds. Select it and press Enter.
   If it doesn't show up, run `systemctl --user restart APPLaunch.service` on the device.
3. Keys: `;` forward, `.` back, `,` `/` turn, `l` `'` strafe, `F` fight, `o` `c` door, `s` wait, `h` log, `Tab` minimap, `M` map.
   `S` (Shift+s) quits back to the launcher. Holding Esc for about 3 seconds also closes it (that's the launcher's own exit).

## What changed since 0.2.0
- 0.2.0 only read keys from a terminal, and always drew to /dev/fb0. On the CardputerZero the keyboard is an evdev device and the LCD can be a different framebuffer, so the picture froze.
- 0.2.1 reads the built-in keyboard directly. It picks the LCD the same way the launcher does, and it adds the launcher entry and icon.

## If something is still wrong
Run it over SSH with logging on, then press a few keys on the device keyboard (`;` `.` `,` `/` `S`):
```sh
CRAWLER_DEBUG=1 cardputer-crawler 2> /tmp/crawler.log; cat /tmp/crawler.log
```
The log shows which framebuffer and keyboards it found and the code of every key. Please send it back.
Overrides: `CRAWLER_FB=/dev/fbN`, `CRAWLER_KBD=/dev/input/eventN`.

Frame-time check: `cardputer-crawler-headless --bench 50` (it gets about 65 ms per frame under emulation).

Remove with `sudo apt remove cardputer-crawler`.
