# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2026-present ROCKNIX (https://github.com/ROCKNIX)

PKG_NAME="gtolte-touchmouse"
PKG_VERSION="1.0"
PKG_LICENSE="GPL-2.0"
PKG_SITE="https://rocknix.org"
PKG_URL=""
PKG_DEPENDS_TARGET="toolchain"
PKG_LONGDESC="SM-T295 ft5x06 touchscreen to absolute virtual mouse bridge for standalone ES/KMSDRM"
PKG_TOOLCHAIN="manual"

make_target() {
  ${CC} ${CFLAGS} ${PKG_DIR}/sources/gtolte-touchmouse.c ${LDFLAGS} -o ${PKG_BUILD}/gtolte-touchmouse
}

makeinstall_target() {
  mkdir -p ${INSTALL}/usr/bin
  cp ${PKG_BUILD}/gtolte-touchmouse ${INSTALL}/usr/bin/
}

post_install() {
  enable_service gtolte-touchmouse.service
}
