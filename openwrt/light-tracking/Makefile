#
# OpenWrt package for light-tracking.
#
# Use as a local feed (in the SDK or the OpenWrt build system), e.g. in
# feeds.conf:
#   src-link lighttracking /path/to/light-tracking/openwrt
# then:
#   ./scripts/feeds update lighttracking
#   ./scripts/feeds install light-tracking
#   make package/light-tracking/compile
#
# The sources are taken from this repository (../../), not downloaded.
#

include $(TOPDIR)/rules.mk

PKG_NAME:=light-tracking
PKG_VERSION:=0.1.0
PKG_RELEASE:=1

include $(INCLUDE_DIR)/package.mk

define Package/light-tracking
  SECTION:=utils
  CATEGORY:=Utilities
  TITLE:=BH1750 light sensor tamper alarm to syslog
  DEPENDS:=+kmod-i2c-core
endef

define Package/light-tracking/description
  Reads a BH1750 light sensor over /dev/i2c-N and logs to syslog when it
  sees light (e.g. an opened enclosure), and when the sensor stops
  responding. Configured in /etc/config/light-tracking.
endef

define Package/light-tracking/conffiles
/etc/config/light-tracking
endef

define Build/Prepare
	mkdir -p $(PKG_BUILD_DIR)
	$(CP) $(CURDIR)/../../Makefile $(CURDIR)/../../src $(PKG_BUILD_DIR)/
endef

define Package/light-tracking/install
	$(INSTALL_DIR) $(1)/usr/sbin $(1)/etc/init.d $(1)/etc/config
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/light-tracking $(1)/usr/sbin/
	$(INSTALL_BIN) ./files/light-tracking.init $(1)/etc/init.d/light-tracking
	$(INSTALL_CONF) ./files/light-tracking.config $(1)/etc/config/light-tracking
endef

$(eval $(call BuildPackage,light-tracking))
