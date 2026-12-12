# SPDX-License-Identifier: GPL-2.0-only

include $(TOPDIR)/rules.mk

PKG_NAME:=zx279131-wlan-caldata
PKG_RELEASE:=1
PKG_LICENSE:=GPL-2.0-only

include $(INCLUDE_DIR)/package.mk

define Package/zx279131-wlan-caldata
  SECTION:=utils
  CATEGORY:=Utilities
  TITLE:=ZX279131 read-only MT7916 WLAN calibration extractor
  DEPENDS:=@TARGET_zx279131 +zlib
endef

define Package/zx279131-wlan-caldata/description
  Extracts the factory MT7916 EEPROM from a raw or JFFS2 wlan MTD partition.
  MTD is opened read-only; the original EEPROM bytes are never modified.
endef

define Build/Prepare
	mkdir -p $(PKG_BUILD_DIR)
	$(CP) ./src/* $(PKG_BUILD_DIR)/
endef

define Build/Compile
	$(TARGET_CC) $(TARGET_CFLAGS) $(TARGET_CPPFLAGS) $(TARGET_LDFLAGS) \\
		-Wall -Wextra -O2 \\
		-o $(PKG_BUILD_DIR)/zx279131-wlan-caldata \\
		$(PKG_BUILD_DIR)/zx279131-wlan-caldata.c -lz
endef

define Package/zx279131-wlan-caldata/install
	$(INSTALL_DIR) $(1)/usr/sbin
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/zx279131-wlan-caldata $(1)/usr/sbin/
	$(INSTALL_DIR) $(1)/etc/hotplug.d/firmware
	$(INSTALL_BIN) ./files/11-mt7916-caldata $(1)/etc/hotplug.d/firmware/
endef

$(eval $(call BuildPackage,zx279131-wlan-caldata))
