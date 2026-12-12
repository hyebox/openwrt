# SPDX-License-Identifier: GPL-2.0-only

include $(TOPDIR)/rules.mk

PKG_NAME:=zx279131-bosa-calib
PKG_RELEASE:=1
PKG_LICENSE:=GPL-2.0-only

include $(INCLUDE_DIR)/package.mk

define Package/zx279131-bosa-calib
  SECTION:=utils
  CATEGORY:=Utilities
  TITLE:=ZX279131 OEM BOSA calibration partition reader
  DEPENDS:=@TARGET_zx279131
endef

define Package/zx279131-bosa-calib/description
  Read-only inventory of GN25L95_datas and related OEM JFFS2 calibration
  partitions. It does not program the optical frontend or write flash.
endef

define Build/Compile
endef

define Package/zx279131-bosa-calib/install
	$(INSTALL_DIR) $(1)/usr/sbin
	$(INSTALL_BIN) ./files/usr/sbin/zx279131-bosa-calib-scan $(1)/usr/sbin/
endef

$(eval $(call BuildPackage,zx279131-bosa-calib))
