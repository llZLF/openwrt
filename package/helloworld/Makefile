include $(TOPDIR)/rules.mk
#Based on adb package from AUR https://aur.archlinux.org/packages/adb/ , reused Makefile

PKG_NAME:=helloworld
PKG_VERSION:=1.0
PKG_RELEASE:=1


include $(INCLUDE_DIR)/package.mk


define Package/$(PKG_NAME)
  SECTION:=utils
  CATEGORY:=HelloWorld
  TITLE:=Hello World Test Program

endef

define Package/$(PKG_NAME)/description
This is a very simple test program that simply prints "Hello, world!" to the console.
It demonstrates how to create an executable program in the OpenWrt environment.
endef

# 定义构建过程中的准备阶段
define Build/Prepare
    # 创建构建目录
	mkdir -p $(PKG_BUILD_DIR)
	mkdir -p $(PKG_BUILD_DIR)/lib
	mkdir -p $(PKG_BUILD_DIR)/include
    # 将 helloworld.c 从 src/ 目录复制到构建目录
    # 注意：下面这一行必须以 Tab 字符开头
	$(CP) ./src/helloworld.c $(PKG_BUILD_DIR)/

	# 复制现有的共享库文件到构建目录的lib子目录
	$(CP) ./lib/libpwlwkf.so $(PKG_BUILD_DIR)/lib/

	# 复制现有的头文件到构建目录的include子目录
	$(CP) ./include/pwlwkf.h $(PKG_BUILD_DIR)/include/
endef

define Build/Compile	
    # 使用交叉编译器编译 helloworld.c，生成名为 helloworld 的可执行文件
    # 注意：下面这一行必须以 Tab 字符开头
	$(TARGET_CC) $(TARGET_CFLAGS) $(TARGET_LDFLAGS) \
	-I$(PKG_BUILD_DIR)/include \
	-L$(PKG_BUILD_DIR)/lib \
	$(PKG_BUILD_DIR)/helloworld.c -lpwlwkf -o  $(PKG_BUILD_DIR)/helloworld
endef

define Package/$(PKG_NAME)/install
	# 1. 安装现有的共享库到目标设备的 /usr/lib 目录
	$(INSTALL_DIR) $(1)/usr/lib
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/lib/libpwlwkf.so $(1)/usr/lib/

	# 2. 安装主程序到目标设备的 /usr/bin 目录
	$(INSTALL_DIR) $(1)/usr/bin
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/helloworld $(1)/usr/bin/
endef

$(eval $(call BuildPackage,$(PKG_NAME)))
