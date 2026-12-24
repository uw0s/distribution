# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2024-present ROCKNIX (https://github.com/ROCKNIX)

PKG_NAME="lk2nd"
PKG_VERSION="1.0"
PKG_LICENSE="GPL"
PKG_SITE="https://github.com/msm8916-mainline/lk2nd"
PKG_URL=""
PKG_DEPENDS_TARGET="toolchain"
PKG_SECTION="virtual"
PKG_LONGDESC="Meta package for lk2nd/extlinux bootloader (bootloader lives on device)"

post_install() {
  # extlinux.conf is generated into the ext4 /flash partition by
  # devices/SDM429/bootloader/mkimage during image creation. Device update.sh
  # is installed by the rocknix package via find_file_path bootloader/update.sh.
  :
}
