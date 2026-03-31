include $(TOPDIR)/rules.mk
#Based on adb package from AUR https://aur.archlinux.org/packages/adb/ , reused Makefile

PKG_NAME:=key_lib
PKG_VERSION:=1.0
PKG_RELEASE:=1


include $(INCLUDE_DIR)/package.mk


define Package/$(PKG_NAME)
  SECTION:=libs
  CATEGORY:=Libraries
  TITLE:=My Custom Key Management Library

endef

define Build/Compile

	$(INSTALL_DIR) $(STAGING_DIR)/usr/lib 
	$(INSTALL_BIN) $(CURDIR)/file/libpwlwkf.so $(STAGING_DIR)/usr/lib/
  
	$(INSTALL_DIR) $(STAGING_DIR)/usr/include 
	$(INSTALL_DATA) $(CURDIR)/file/pwlwkf.h $(STAGING_DIR)/usr/include/
endef

define Package/$(PKG_NAME)/install
	$(INSTALL_DIR) $(1)/usr/lib
	$(INSTALL_BIN) $(CURDIR)/file/libpwlwkf.so $(1)/usr/lib/

endef


$(eval $(call BuildPackage,$(PKG_NAME)))
