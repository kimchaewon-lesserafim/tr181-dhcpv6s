include makefile.inc

NOW = $(shell date +"%Y-%m-%d(%H:%M:%S %z)")

# Extra destination directories
PKGDIR = ./output/$(MACHINE)/pkg/

define create_changelog
	@$(ECHO) "Update changelog"
	mv CHANGELOG.md CHANGELOG.md.bak
	head -n 9 CHANGELOG.md.bak > CHANGELOG.md
	$(ECHO) "" >> CHANGELOG.md
	$(ECHO) "## Release $(VERSION) - $(NOW)" >> CHANGELOG.md
	$(ECHO) "" >> CHANGELOG.md
	$(GIT) log --pretty=format:"- %s" $$($(GIT) describe --tags | grep -v "merge" | cut -d'-' -f1)..HEAD  >> CHANGELOG.md
	$(ECHO) "" >> CHANGELOG.md
	tail -n +10 CHANGELOG.md.bak >> CHANGELOG.md
	rm CHANGELOG.md.bak
endef

# targets
all:
	$(MAKE) -C src all
	$(MAKE) -C mod-dhcpv6s-uci/src all
	$(MAKE) -C mod-dhcpv6s-odhcpd/src all

clean:
	$(MAKE) -C src clean
	$(MAKE) -C mod-dhcpv6s-uci/src clean
	$(MAKE) -C mod-dhcpv6s-odhcpd/src clean
	$(MAKE) -C test clean

install: all
	$(INSTALL) -d -m 0755 $(DEST)//etc/amx/$(COMPONENT)
	$(foreach odl,$(wildcard odl/*.odl), $(INSTALL) -D -p -m 0644 $(odl) $(DEST)/etc/amx/$(COMPONENT)/;)
	$(INSTALL) -d -m 0755 $(DEST)//etc/amx/$(COMPONENT)/server
	$(foreach odl,$(wildcard odl/server/*.odl), $(INSTALL) -D -p -m 0644 $(odl) $(DEST)/etc/amx/$(COMPONENT)/server/;)
	$(INSTALL) -d -m 0755 $(DEST)//etc/amx/tr181-dhcpv6/defaults.d
	$(foreach odl,$(wildcard odl/defaults.d/*.odl), $(INSTALL) -D -p -m 0644 $(odl) $(DEST)/etc/amx/tr181-dhcpv6/defaults.d/;)
	$(INSTALL) -d -m 0755 $(DEST)$(BINDIR)
	ln -sfr $(DEST)/usr/bin/amxrt $(DEST)$(BINDIR)/$(COMPONENT)
	$(INSTALL) -D -p -m 0644 output/$(MACHINE)/$(COMPONENT).so $(DEST)/usr/lib/amx/$(COMPONENT)/$(COMPONENT).so
	$(INSTALL) -D -p -m 0644 output/$(MACHINE)/mod-dhcpv6s-uci.so $(DEST)/usr/lib/amx/$(COMPONENT)/modules/mod-dhcpv6s-uci.so
	$(INSTALL) -D -p -m 0644 output/$(MACHINE)/mod-dhcpv6s-odhcpd.so $(DEST)/usr/lib/amx/$(COMPONENT)/modules/mod-dhcpv6s-odhcpd.so
	$(INSTALL) -D -p -m 0755 scripts/$(COMPONENT).sh $(DEST)$(INITDIR)/$(COMPONENT)

package: all
	$(INSTALL) -d -m 0755 $(PKGDIR)//etc/amx/$(COMPONENT)
	$(INSTALL) -D -p -m 0644 odl/*.odl $(PKGDIR)/etc/amx/$(COMPONENT)/
	$(INSTALL) -d -m 0755 $(PKGDIR)//etc/amx/$(COMPONENT)/server
	$(INSTALL) -D -p -m 0644 odl/server/*.odl $(PKGDIR)/etc/amx/$(COMPONENT)/server/
	$(INSTALL) -d -m 0755 $(PKGDIR)//etc/amx/tr181-dhcpv6/defaults.d
	$(INSTALL) -D -p -m 0644 odl/defaults.d/*.odl $(PKGDIR)/etc/amx/tr181-dhcpv6/defaults.d/
	$(INSTALL) -d -m 0755 $(PKGDIR)$(BINDIR)
	ln -sfr $(PKGDIR)/usr/bin/amxrt $(PKGDIR)$(BINDIR)/$(COMPONENT)
	$(INSTALL) -D -p -m 0644 output/$(MACHINE)/$(COMPONENT).so $(PKGDIR)/usr/lib/amx/$(COMPONENT)/$(COMPONENT).so
	$(INSTALL) -D -p -m 0644 output/$(MACHINE)/mod-dhcpv6s-uci.so $(PKGDIR)/usr/lib/amx/$(COMPONENT)/modules/mod-dhcpv6s-uci.so
	$(INSTALL) -D -p -m 0644 output/$(MACHINE)/mod-dhcpv6s-odhcpd.so $(PKGDIR)/usr/lib/amx/$(COMPONENT)/modules/mod-dhcpv6s-odhcpd.so
	$(INSTALL) -D -p -m 0755 scripts/$(COMPONENT).sh $(PKGDIR)$(INITDIR)/$(COMPONENT)
	cd $(PKGDIR) && $(TAR) -czvf ../$(COMPONENT)-$(VERSION).tar.gz .
	cp $(PKGDIR)../$(COMPONENT)-$(VERSION).tar.gz .
	make -C packages

changelog:
	$(call create_changelog)

doc:
	$(MAKE) -C doc doc


test:
	$(MAKE) -C test run
	$(MAKE) -C mod-dhcpv6s-uci/test run
	$(MAKE) -C mod-dhcpv6s-odhcpd/test run
	$(MAKE) -C test coverage

.PHONY: all clean changelog install package doc test