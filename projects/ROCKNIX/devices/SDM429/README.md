# Samsung Galaxy Tab A 8.0 (2019) LTE — `SM-T295` / `gtolte` (SDM429)

Port scaffold for ROCKNIX on the **SM-T295** (`samsung,gtolte`, Qualcomm SDM429,
Adreno 504, 2 GB RAM, 800x1280 ILI9881C panel).

## Status

Port scaffold created; **not built or boot-tested yet**.

Verified earlier via RAM-booted mainline Linux 7.2.8:

- display + ft5x06 touch (ILI9881C) work
- Adreno 505/504 GPU works with vendor `a530_pm4.fw` / `a530_pfp.fw`
  (no zap shader; SECVID_TRUST_CNTL)
- WCNSS `wcn36xx` WiFi works with `wcnss.*` from `apnhlos` +
  `WCNSS_qcom_wlan_nv_l.bin` / dictionary from `persist` (scan tested)

## Kernel

- Source: `yarons/linux_msm89x7`, branch `gtowifi/android-7.2.8-r21`,
  commit `bfc65082a3642a2f1448e942e573fea4f51518d9`
- `linux/dts/qcom/sdm429-samsung-gtolte-*.dts` generated from the upstream
  `gtowifi` board DTS with the SM-T295 LTE / HI-846 / ILI9881C / JD9367 changes
- `patches/linux/`:
  - qcom Makefile entries for gtolte DTBs
  - JD9367 panel driver + Kconfig/Makefile hookup
  - gtolte PM QoS, HI-846, CAMSS and qcom_smbx battery fixes (from Cheip OS port)
- `linux/linux.aarch64.conf`: based on the tested 7.2.8 config, adapted for
  ROCKNIX (uncompressed modules, gzip embedded initramfs, zstd SquashFS,
  built-in `cfg80211`/`mac80211` so `regulatory.db` is embedded)

## Boot

- `BOOTLOADER="lk2nd"`: `scripts/mkimage` builds an **ext2** boot partition
  (`LABEL=ROCKNIX`, 128-byte inodes, no extents/64bit/csum because lk2nd's
  ext2 driver cannot read ext4) containing:
  - `/extlinux/extlinux.conf` (DEFAULT ROCKNIX, LINUX `/KERNEL`, FDT
    `/dtbs/sdm429-samsung-gtolte-ili9881c.dtb`)
  - `/KERNEL` (ROCKNIX kernel with embedded initramfs)
  - `/SYSTEM` (SquashFS)
  - `/dtbs/*.dtb`
- Storage partition: ext4 `LABEL=STORAGE`
- lk2nd scans ext2/3/4 partitions for `/extlinux/extlinux.conf` and ignores FAT;
  its ext2 driver only supports basic ext2 features, hence the ext2 boot
  partition. The ROCKNIX kernel has `CONFIG_EXT2_FS=y` so the initramfs can
  mount it.
- For internal-eMMC testing without touching Samsung's bootloader: the ext4
  boot partition can be written to `userdata` (label `ROCKNIX`) and the
  storage partition to e.g. `system` (label `STORAGE`); lk2nd will find
  `/extlinux/extlinux.conf` on `userdata`.

## Firmware

- Adreno GPU: `qcom/a530_pm4.fw` and `qcom/a530_pfp.fw` are taken from
  `kernel-firmware` (linux-firmware) and embedded into the kernel via
  `CONFIG_EXTRA_FIRMWARE` (no zap shader needed; SECVID_TRUST_CNTL).
- WCNSS/WLAN: no proprietary blobs are stored in this repository.
  `gtolte-firmware.service` runs before `systemd-udev-trigger` and copies
  `wcnss.*` from the `apnhlos` partition and `WCNSS_qcom_wlan_nv_l.bin` /
  `WCNSS_wlan_dictionary.dat` from `persist` into
  `/run/kernel-overlays/firmware`, then loads `qcom_wcnss_pil`, `wcnss_ctrl`,
  `wcn36xx` (WiFi) and `btqcomsmd` (Bluetooth, `qcom,wcnss-bt`).
- `regulatory.db` + `.p7s` are embedded automatically because
  `CONFIG_CFG80211=y`.

## Build

Kernel validation build completed successfully with GCC 16.2.0
(`Image` 29 MB, 4 DTBs, 562 modules) and RAM-boot tested on the tablet:
display/touch/GPU (revision 505) and WCNSS WiFi scan work.

Full image build is intended for GitHub Actions:
`.github/workflows/build-sdm429.yml` (manual `workflow_dispatch`) builds the
toolchain and base `ROCKNIX-base-image-SDM429-*` artifact using the upstream
`ghcr.io/rocknix/rocknix-build:latest` container.


## Charging-only mode (charger cold boot)

When the powered-off tablet is started by plugging in a charger, lk2nd detects
the charger cold boot (via the original Samsung bootloader cmdline or its own
`target_pause_for_battery_charge()` PMIC/PON check) and appends
`lk2nd.mode=charger systemd.unit=charge-mode.target` to the extlinux kernel
cmdline. Patches against lk2nd `b1a546b` are in `lk2nd/`:

- `0001-dts-msm8952-sdm429-samsung-gtowifi-Add-Samsung-Galax.patch`: adds the
  `gtolte`/SM-T295 device node so lk2nd matches `T295*` bootloaders.
- `0002-lk2nd-Pass-charger-boot-mode-to-non-Android-boots-as.patch`: appends
  the charger cmdline to non-Android (extlinux) boots.

The resulting boot image is packed as a 64 MiB Samsung boot image with the
`SignerVer02` block and AVB footer (`fix_bootable_image.py`). Because the
fixed image is 64 MiB, flash BOOT as a raw partition image (from Linux with
`dd`, or from Download Mode with `heimdall flash --BOOT ...`), **not** with
`fastboot flash lk2nd`/`fastboot flash boot` (lk2nd's virtual partitions are
smaller).

Userspace side is in `filesystem/`:

- `charge-mode.target`: minimal systemd target (basic system only; no GUI,
  audio, network or Samba/HTTP) with `Conflicts=rocknix.target graphical.target`.
- `gtolte-charger.service` + `/usr/bin/gtolte-charger`: directly draws a
  battery icon / percentage / status on `/dev/fb0` (native 800x1280, rotated
  90 degrees clockwise to landscape), controls
  `/sys/class/backlight/backlight`, and reads the `pm8941_pwrkey` evdev node.
  - screen stays lit 20 s, then backlight off;
  - short power press wakes the screen;
  - holding power 1.5 s runs `systemctl isolate rocknix.target` to start the
    full ROCKNIX GUI;
  - unplugging the charger for 3 s runs `systemctl poweroff`.

## Platform quirks

`projects/ROCKNIX/packages/hardware/quirks/platforms/SDM429/` provides the
platform profile: touchscreen flag, screen rotation, CPU/GPU frequency paths,
single A53 cluster affinity, touchscreen event setting, ES settings
(`ScreenRotate=1`, touchscreen enabled) and UI service selection
(KWin/essway when available, otherwise standalone `emustation.service`).
Device filesystem overlay adds an ft5x06 touchscreen udev tag, SDL touch→mouse
settings for ES, and a patch so ES recognizes `pmi632-battery` as the battery
supply.

## Remaining work

1. Run the SDM429 workflow in a public fork and download the base image artifact.
2. Boot test the ROCKNIX image via lk2nd extlinux; confirm display/touch/GPU/WiFi.
3. ROCKNIX userland device quirks: portrait panel rotation/UI, touch mapping,
   ALSA UCM/audio, battery/charging, suspend, no-gamepad default input config.
