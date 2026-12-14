dtb-$(CONFIG_ARCH_SDM670) += sdm710-realme-rmx1851.dtb

ifeq ($(CONFIG_BUILD_ARM64_DT_OVERLAY),y)
	dtbo-$(CONFIG_ARCH_SDM670) += \
		sdm710-realme-rmx1851-overlay.dtbo

sdm710-realme-rmx1851-overlay.dtbo-base := sdm710-realme-rmx1851.dtb
else
dtb-$(CONFIG_ARCH_SDM670) += sdm710-realme-rmx1851.dtb
endif

always		:= $(dtb-y)
subdir-y	:= $(dts-dirs)
clean-files	:= *.dtb
