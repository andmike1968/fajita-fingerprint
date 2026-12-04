# OnePlus 6T (fajita) in-display fingerprint on mainline Linux

Experimental support for the Goodix optical in-display fingerprint sensor (TA `gfp9508`)
of the OnePlus 6T on postmarketOS / Phosh with a mainline 7.1 kernel.

What works on our test device:

- enrollment of new fingers, guided by a green circle drawn above Phosh;
- recognition (20/20 in our tests), with the template "study" update after each match;
- fprintd integration (`fprintd-enroll`, `fprintd-verify`, identify across several fingers);
- Phosh lock screen unlock by fingerprint;
- add / remove fingers and create / change the fingerprint PIN from a small GTK app.

This is research code. It is not upstreamable as is and it has only been tested on one phone.

## Key findings

- **Light colour matters.** With a white circle, captures and enrollment succeed but
  authentication always fails with 1140 (`NOT_MATCH_NOT_LIVE_FINGER`): the anti-spoof check
  rejects the image. With pure green `0x00FF00` (as stock OxygenOS) it works. Enroll and verify
  must use the same colour.
- **No Android userspace any more.** Since 4 December the stock Android services are no longer
  used. Following [Henry Hiles](https://git.federated.nexus/Henry-Hiles)' work, his
  [`qseecom-supplicant`](https://git.federated.nexus/Henry-Hiles/qseecom-supplicant) serves the
  QSEE listeners (file system, GP file system, RPMB) instead of `qseecomd`, and our programs talk
  to Keymaster and Gatekeeper inside `keymaster64` directly (HMAC agreement with a single party,
  Gatekeeper API 4.0 flat protocol). The per-user fingerprint PIN is kept. Tested on our phone:
  PIN create/verify/change, enrollment, recognition 20/20, lock screen unlock, after a reboot.
- **Timing.** In our setup the capture is sent only after the circle is really on screen
  (`frame_ready` handshake in the panel driver, which also switches the panel to HBM).
- **HBM may not be needed.** In a later test the panel driver was not used at all: no FOD
  sequence, no HBM, only the normal backlight set to its maximum (1023) with the green circle
  already on screen. Recognition was 20/20 and a full new enrollment succeeded (24/24 captures,
  then 3/3 matches). This was indoors only; bright ambient light is still untested, so the
  panel patch is kept for now.
- **Template study.** Sending `(1000,12)` after every successful match raised our match rate
  from 13/20 to 20/20.
- **Memory.** The TEE session needs one contiguous 4 MB block; `bridge/sensor-memory.sh`
  compacts memory first when none is free.

## Layout

| Folder | What | License |
| --- | --- | --- |
| `kernel/` | Patch on top of the `qcom-qseecom-tee` driver series (capture call, panel FOD illumination, glink fix, DTS), plus the `gf_powered` power-window module | GPL-2.0 |
| `tee-client/` | Programs talking to the TA: verify, enroll, list/remove templates, Gatekeeper token | GPL-2.0 |
| `direct/` | Direct Keymaster/Gatekeeper client (boot HMAC agreement, PIN manager, enroll auth token) and the `qseecom-supplicant` unit. Protocol from Henry Hiles | GPL-2.0 |
| `legacy-android-chain/` | Old chain that ran the stock Gatekeeper/Keymaster/qseecomd from the phone's read-only partitions in a chroot. No longer used, kept for reference | GPL-2.0 |
| `bridge/` | Root socket service `gk-fp` used by libfprint, and the `fingerprint-manage` CLI | GPL-2.0 |
| `libfprint/` | `fajita` driver for libfprint 1.94.9 | LGPL-2.1-or-later |
| `overlay/` | Raw Wayland layer-shell client drawing the green circle | GPL-2.0 |
| `app/` | "Fingerprints" GTK4/libadwaita app + pkexec helper and polkit policy | GPL-2.0 |
| `phosh/` | Cancellable fingerprint unlock for the Phosh lock screen, derived from the pocketfed patches | GPL-3.0-or-later |

## Requirements

The kernel patch applies on top of
[wrobelda/linux `qcom-qseecom-tee`](https://github.com/wrobelda/linux/tree/qcom-qseecom-tee),
which provides the QSEECOM TEE driver, app loading and listener services. Many thanks to its
author: none of this would work without that driver.

**No proprietary files are included.** You need, from your own phone:

- the `gfp9508` trusted application (`.mdt` + `.b0x`);
- the algorithm parameter blob used by `(1001,0)`;
- `qseecom-supplicant` from [Henry Hiles](https://git.federated.nexus/Henry-Hiles/qseecom-supplicant) (GPL-2.0), built for the phone.

## Known limitations

- Sensor position and screen size are hard-coded for the OnePlus 6T.
- All templates live in one sensor group (73); separation per user is done by fprintd only.
- The fingerprint PIN is separate from the Linux password (by choice: one PIN per Linux user).
- Install paths (`/opt/gk-chain`, `/usr/local/...`) are those of our test setup.

Thanks to Henry Hiles for the direct Keymaster/Gatekeeper protocol and `qseecom-supplicant`.

Built with help from [Claude Code](https://claude.ai/claude-code) (Anthropic).
