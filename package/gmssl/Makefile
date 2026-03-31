include $(TOPDIR)/rules.mk

PKG_NAME:=gmssl
PKG_VERSION:=3.1
PKG_RELEASE:=1

include $(INCLUDE_DIR)/package.mk

define Package/$(PKG_NAME)
  SECTION:=libs
  CATEGORY:=Libraries
  TITLE:=GmSSL Cryptographic Library
  DEPENDS:=+librt
endef

define Build/Compile
	$(INSTALL_DIR) $(STAGING_DIR)/usr/lib 
	$(INSTALL_BIN) $(CURDIR)/file/libgmssl.so.3.1 $(STAGING_DIR)/usr/lib/
	ln -sf libgmssl.so.3.1 $(STAGING_DIR)/usr/lib/libgmssl.so.3
	ln -sf libgmssl.so.3 $(STAGING_DIR)/usr/lib/libgmssl.so
  
	$(INSTALL_DIR) $(STAGING_DIR)/usr/include/gmssl
	$(CP) $(CURDIR)/file/gmssl/*.h $(STAGING_DIR)/usr/include/gmssl/
endef

define Package/$(PKG_NAME)/install
	$(INSTALL_DIR) $(1)/usr/lib
	$(INSTALL_BIN) $(CURDIR)/file/libgmssl.so.3.1 $(1)/usr/lib/
	ln -sf libgmssl.so.3.1 $(1)/usr/lib/libgmssl.so.3
	ln -sf libgmssl.so.3 $(1)/usr/lib/libgmssl.so
endef

$(eval $(call BuildPackage,$(PKG_NAME)))