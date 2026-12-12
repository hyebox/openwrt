ZX279131_USB_PACKAGES := \
	block-mount usbutils \
	kmod-usb3 kmod-usb-dwc3 kmod-usb-dwc2 kmod-usb-ledtrig-usbport \
	kmod-usb-storage kmod-usb-storage-uas \
	kmod-fs-ext4 kmod-fs-vfat kmod-fs-exfat ntfs-3g

define Device/zte_f7610u
  $(call Device/FitImage)
  DEVICE_VENDOR := ZTE
  DEVICE_MODEL := F7610U / F4610U
  SOC := zx279131
  BLOCKSIZE := 128k
  PAGESIZE := 2048
  KERNEL_IN_UBI := 1
  IMAGES := sysupgrade.bin factory-ubi.bin
  IMAGE/sysupgrade.bin := sysupgrade-tar | append-metadata
  IMAGE/factory-ubi.bin := append-ubi
  DEVICE_PACKAGES += kmod-gpio-button-hotplug $(ZX279131_USB_PACKAGES) \
	kmod-nft-bridge kmod-nf-conntrack-bridge iperf3 \
	kmod-zx279131-xpon airoha-ponctl airoha-pond luci-app-pon \
	htop
endef
TARGET_DEVICES += zte_f7610u

define Device/zte_f7610m0
  $(call Device/FitImage)
  DEVICE_VENDOR := ZTE
  DEVICE_MODEL := F7610M0
  SOC := zx279131
  BLOCKSIZE := 128k
  PAGESIZE := 2048
  KERNEL_IN_UBI := 1
  IMAGES := sysupgrade.bin factory-ubi.bin
  IMAGE/sysupgrade.bin := sysupgrade-tar | append-metadata
  IMAGE/factory-ubi.bin := append-ubi
  DEVICE_PACKAGES += kmod-gpio-button-hotplug $(ZX279131_USB_PACKAGES) \
	kmod-nft-bridge kmod-nf-conntrack-bridge iperf3 \
	kmod-zx279131-xpon airoha-ponctl airoha-pond luci-app-pon \
	htop
endef
TARGET_DEVICES += zte_f7610m0

# HX3-4sPro: TFTP/RAM-boot initramfs test image.
# Keep all non-NAND platform drivers and packages from this target unchanged.
define Device/zte_hx3-4spro
  $(call Device/FitImage)
  DEVICE_VENDOR := ZTE
  DEVICE_MODEL := HX3-4sPro
  SOC := zx279131
  DEVICE_DTS := zx279131-hx3-4spro
  IMAGES :=
  DEVICE_PACKAGES += kmod-gpio-button-hotplug $(ZX279131_USB_PACKAGES) \
	kmod-nft-bridge kmod-nf-conntrack-bridge iperf3 \
	kmod-mt7915e kmod-mt7915-firmware kmod-mt7916-firmware \
	wpad-basic-mbedtls iw kmod-zx279131-xpon \
	airoha-ponctl airoha-pond luci-app-pon htop
  SUPPORTED_DEVICES := zte,hx3-4spro
endef
TARGET_DEVICES += zte_hx3-4spro
