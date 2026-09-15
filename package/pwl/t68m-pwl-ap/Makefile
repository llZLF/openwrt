include $(TOPDIR)/rules.mk

PKG_NAME:=t68m-pwl-ap
PKG_RELEASE:=2

PKG_LICENSE:=GPL-2.0-only

include $(INCLUDE_DIR)/package.mk

define Package/$(PKG_NAME)
  SECTION:=net
  CATEGORY:=Network
  TITLE:=T68M PWL access point runtime
  DEPENDS:=@TARGET_rockchip_armv8 \
	+hostapd \
	+libgmssl \
	+libpwlwkf \
	+dnsmasq-full \
	+iw \
	+ip-full \
	+kmod-scsi-generic \
	+kmod-usb-storage \
	+kmod-rk3568-crypto-builtin
endef

define Package/$(PKG_NAME)/description
 Provisions a standalone PWL access point on the T68M, including the AP role,
 hostapd configuration, DHCP service, and the single boot entry point.
endef

define Build/Compile
endef

define Package/$(PKG_NAME)/conffiles
/etc/pwl/hostapd-pwl.conf
/etc/pwl/dnsmasq-pwl.conf
endef

define Package/$(PKG_NAME)/install
	$(INSTALL_DIR) $(1)/etc/init.d $(1)/etc/pwl $(1)/etc/uci-defaults
	$(INSTALL_DATA) ./files/pwl-role $(1)/etc/pwl-role
	$(INSTALL_BIN) ./files/t68m-pwl-ap.init $(1)/etc/init.d/t68m-pwl-ap
	$(INSTALL_CONF) ./files/hostapd_2g_nobridge.conf $(1)/etc/pwl/hostapd-pwl.conf
	$(INSTALL_CONF) ./files/pwl-dhcp.conf $(1)/etc/pwl/dnsmasq-pwl.conf
	$(INSTALL_BIN) ./files/99-t68m-pwl-ap $(1)/etc/uci-defaults/99-t68m-pwl-ap
endef

$(eval $(call BuildPackage,$(PKG_NAME)))
